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
    Publish(pending, false);
}

void CharacterPersistence::Poll(DatabaseWorker& worker, double now)
{
    m_now = now;
    m_writer.Poll();
    worker.Poll();
}

void CharacterPersistence::Publish(PendingSave& entry, bool retry)
{
    entry.durable = false;
    entry.publishing = true;
    const auto snapshot = entry.latest;
    const auto start = Clock::now();
    auto attempt = m_profile ? std::make_shared<JournalAttempt>(JournalAttempt{entry.leaving, retry, {}, m_profile->tick}) : nullptr;
    m_writer.Post([this, snapshot, start, attempt] {
        const bool ok = m_journal.Write(*snapshot, attempt ? &attempt->timing : nullptr);
        if (attempt) attempt->latencyMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        return ok;
    }, [this, snapshot, attempt](bool ok) {
        if (attempt) m_profile->journal.push_back(*attempt);
        const auto it = m_saves.find(snapshot->id);
        // Pointer identity includes session and sequence. An older generation
        // cannot authorize a replacement, even when the DB is still retrying.
        if (it == m_saves.end() || it->second.latest != snapshot) return;
        auto& current = it->second;
        current.publishing = false;
        current.durable = ok;
        if (!ok) Retry(current);
    });
}

// A removal must be recoverable before the kick. Keep this rare barrier
// separate from normal logouts and never merge events by account or character.
bool CharacterPersistence::PublishRemoval(const store::Removal& event)
{
    bool durable = false;
    m_writer.Post([this, event] { return m_journal.WriteRemoval(event); }, [&](bool ok) { durable = ok; });
    FlushJournal();
    return durable;
}

bool CharacterPersistence::ConfirmRemoval(const std::string& id)
{
    bool confirmed = false;
    m_writer.Post([this, id] { return m_journal.ConfirmRemoval(id); }, [&](bool ok) { confirmed = ok; });
    FlushJournal();
    return confirmed;
}

void CharacterPersistence::Submit(DatabaseWorker& worker)
{
    for (auto& [id, pending] : m_saves) {
        if (pending.writing || pending.retryAt > m_now) continue;
        if (pending.latest && !pending.durable) {
            if (!pending.publishing) Publish(pending, true);
            continue;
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
        // Enqueue before erasing. A later generation can only publish after
        // this removal, and an outdated DB reply never queues a removal.
        if (snapshot) m_writer.Post([this, id] { return m_journal.Confirm(id); });
        m_saves.erase(id);
        return;
    }
    entry.writing = false;
    if (ok) {
        // A newer snapshot is pending. Keep it until its own reply.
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
    // Finish outstanding publications before starting the DB retry budget.
    FlushJournal();
    for (auto& [id, entry] : m_saves) {
        entry.retryAt = stoppedAt;
        if (entry.latest && !entry.durable) Publish(entry, true);
    }
    FlushJournal();
    const auto drainStart = Clock::now();
    const auto deadline = drainStart + budget;
    auto nextReport = drainStart;
    ShutdownResult result;
    for (;;) {
        const auto now = Clock::now();
        m_now = stoppedAt + std::chrono::duration<double>(now - drainStart).count();
        m_writer.Poll();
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

    FlushJournal(); // includes removals queued by the last database replies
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
