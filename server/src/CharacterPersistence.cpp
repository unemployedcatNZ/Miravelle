#include "CharacterPersistence.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <thread>

namespace mv {

bool CharacterPersistence::BeginWorld(DatabaseWorker& worker, const std::filesystem::path& journalRoot)
{
    auto ready = std::make_shared<bool>(false);
    worker.Post([this, ready, journalRoot](Database& db) -> DatabaseWorker::Reply {
        const bool ok = m_journal.BeginWorld(db, journalRoot);
        return [ready, ok] { *ready = ok; };
    });
    worker.Drain(120);
    return *ready;
}

bool CharacterPersistence::CanAdmit(std::int64_t id, store::Admission admission) const
{
    return admission == store::Admission::Claimed && !m_saves.contains(id);
}

void CharacterPersistence::AbandonClaim(std::int64_t id)
{
    // A late ticket must never overwrite an existing save or its retry deadline.
    m_saves.try_emplace(id);
}

CharacterPersistence::Session CharacterPersistence::StartSession(const store::SavedCharacter& saved, std::uint64_t tick)
{
    Session session;
    session.id = saved.id;
    session.token = saved.session;
    session.next = m_schedule.Reserve(tick);
    return session;
}

bool CharacterPersistence::Due(const Session& session, std::uint64_t tick) const
{
    return session.id && tick >= session.next;
}

void CharacterPersistence::Save(Session& session, store::SavedCharacter snapshot, bool leaving)
{
    if (!session.id) return;
    snapshot.id = session.id;
    snapshot.session = session.token;
    snapshot.sequence = ++session.sequence;
    auto& pending = m_saves[session.id];
    pending.leaving = leaving;
    if (!session.history) session.history = std::make_shared<store::SaveHistory>();
    pending.history = session.history;
    if (leaving) {
        m_schedule.Release(session.next);
        session = {};
    } else {
        session.next += m_schedule.Period();
    }

    // A successful in-flight write only covers changes up to its own snapshot.
    if (pending.writing && pending.replacementSince == Clock::time_point{}) pending.replacementSince = Clock::now();
    pending.latest = std::make_shared<const store::SavedCharacter>(std::move(snapshot));
    // Publish replacements immediately, even during an older write or retry backoff.
    pending.durable = Publish(*pending.latest, leaving, false);
}

void CharacterPersistence::Poll(DatabaseWorker& worker, double now)
{
    m_now = now;
    worker.Poll();
}

bool CharacterPersistence::Publish(const store::SavedCharacter& snapshot, bool leaving, bool retry)
{
    if (!m_profile) return m_journal.Write(snapshot);
    auto& attempt = m_profile->journal.emplace_back(JournalAttempt{leaving, retry, {}});
    return m_journal.Write(snapshot, &attempt.timing);
}

void CharacterPersistence::Submit(DatabaseWorker& worker)
{
    for (auto& [id, pending] : m_saves) {
        if (pending.writing || pending.retryAt > m_now) continue;
        if (pending.latest && !pending.durable) {
            pending.durable = Publish(*pending.latest, pending.leaving, true);
            if (!pending.durable) {
                Retry(pending);
                continue;
            }
        }
        if (pending.retryAt > 0) ++m_metrics.retries;
        pending.replacementSince = {};
        pending.writing = true;
        // Time only character writes. Session releases without snapshots still contribute to queue depth.
        auto timing = m_profile && pending.latest ? std::make_shared<DatabaseWorker::Timing>() : nullptr;
        worker.Post([this, id, snapshot = pending.latest, history = pending.history, leaving = pending.leaving, timing](Database& db) -> DatabaseWorker::Reply {
            const bool ok = snapshot ? history->Write(db, snapshot, leaving) : store::ReleaseCharacter(db, id);
            return [this, id, snapshot, ok, leaving, timing] {
                if (timing) m_profile->saves.push_back({leaving, ok, *timing, leaving && ok ? snapshot : nullptr});
                Complete(id, snapshot, ok);
            };
        }, timing);
    }
}

void CharacterPersistence::Complete(std::int64_t id, const Snapshot& snapshot, bool ok)
{
    auto& entry = m_saves.at(id);
    if (ok && entry.latest == snapshot) {
        if (snapshot) m_journal.Confirm(id);
        m_saves.erase(id);
        return;
    }
    entry.writing = false;
    if (ok) {
        // The journal already contains a newer snapshot. Keep it until its own reply.
        entry.since = entry.replacementSince;
        entry.retryAt = 0;
        entry.delay = 1;
    } else {
        MV_ERROR("Save failed for character {}, retry in {}s ({} pending)", id, entry.delay, m_saves.size());
        Retry(entry);
    }
}

void CharacterPersistence::Retry(PendingSave& entry)
{
    ++m_metrics.failed;
    ++m_saveFailures;
    entry.retryAt = m_now + entry.delay;
    entry.delay = std::min(30.0, entry.delay * 2);
}

double CharacterPersistence::OldestSeconds(Clock::time_point now) const
{
    double oldest = 0;
    for (const auto& [id, save] : m_saves) {
        oldest = std::max(oldest, std::chrono::duration<double>(now - save.since).count());
    }
    return oldest;
}

CharacterPersistence::ShutdownResult CharacterPersistence::Drain(DatabaseWorker& worker, double stoppedAt,
    const std::function<void()>& service, std::chrono::milliseconds budget)
{
    for (auto& [id, entry] : m_saves) entry.retryAt = stoppedAt;
    const auto drainStart = Clock::now();
    const auto deadline = drainStart + budget;
    auto nextReport = drainStart;
    ShutdownResult result;
    for (;;) {
        const auto now = Clock::now();
        m_now = stoppedAt + std::chrono::duration<double>(now - drainStart).count();
        Submit(worker);
        if (now >= nextReport) {
            MV_INFO("world_shutdown state=draining pending_saves={} db_jobs={}", Pending(), worker.Pending());
            nextReport = now + std::chrono::seconds(1);
        }

        if (service) service();
        worker.Drain(0.05);
        result.jobs = worker.Pending();
        // A job can finish between Drain's reply poll and Pending. Once idle
        // the worker cannot create another reply until this thread posts work.
        if (!result.jobs) worker.Poll();
        result.pending = Pending();
        if (result.Clean() || Clock::now() >= deadline) break;
        if (!result.jobs) std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    for (const auto& [id, entry] : m_saves) {
        if (!entry.latest) {
            MV_ERROR("Unconfirmed session release for character {}", id);
            continue;
        }
        ++result.unconfirmed;
        if (entry.durable) ++result.journaled;
        MV_ERROR("Unconfirmed save for character {} sequence={} journaled={}", id, entry.latest->sequence, entry.durable);
    }
    return result;
}

} // namespace mv
