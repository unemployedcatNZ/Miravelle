#pragma once

#include "AutosaveSchedule.h"
#include "Database.h"
#include "SaveJournal.h"
#include "JournalWriter.h"
#include "WorldMetrics.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace mv {

// World-thread owner of save ordering. The same serial worker handles tickets and
// writes. It must be joined before destroying this object, including on timeout.
class CharacterPersistence {
public:
    using Clock = std::chrono::steady_clock;
    struct JournalAttempt {
        bool leaving, retry;
        SaveJournal::Timing timing;
        std::uint64_t tick;
        double latencyMs = 0;
    };
    struct SaveAttempt {
        bool leaving, success;
        DatabaseWorker::Timing timing;
        std::shared_ptr<const store::SavedCharacter> finalSnapshot; // profiling only, for post-shutdown verification
    };
    struct Profile {
        std::uint64_t tick = 0;
        std::vector<SaveAttempt> saves; // replies delivered this tick
        std::vector<JournalAttempt> journal;
    };
    struct ShutdownResult {
        std::size_t pending = 0, jobs = 0, unconfirmed = 0, journaled = 0;
        std::size_t pendingRemovals = 0;
        bool Clean() const { return pending == 0 && jobs == 0 && pendingRemovals == 0; }
    };

    // A default session is a guest. Reconnecting keeps the original session.
    class Session {
    public:
        std::int64_t Id() const { return id; }
    private:
        friend class CharacterPersistence;
        std::int64_t id = 0, sequence = 0;
        std::string token;
        std::uint64_t next = 0;
        std::shared_ptr<store::SaveHistory> history;
    };

    CharacterPersistence(double seconds, int tickRate, WorldMetrics& metrics, Profile* profile = nullptr)
        : m_schedule(seconds, tickRate), m_metrics(metrics), m_profile(profile) {}
    bool BeginWorld(DatabaseWorker& worker, const std::filesystem::path& journalRoot);

    std::vector<store::Removal> TakePendingReports() { return m_journal.TakePendingReports(); }
    bool PublishRemoval(const store::Removal& event);
    bool ConfirmRemoval(const std::string& id);
    void FlushJournal() { m_writer.Drain(); }
    const JournalWriter& Writer() const { return m_writer; }

    // Only for loading a fresh copy. An already-live player resumes in memory.
    bool CanAdmit(std::int64_t id, store::Admission admission) const;
    void AbandonClaim(std::int64_t id);
    Session StartSession(const store::SavedCharacter& saved, std::uint64_t tick);
    bool Due(const Session& session, std::uint64_t tick) const;
    // Queue an immutable generation. A final save retires the session and releases its
    // database claim in the same transaction as the latest snapshot.
    void Save(Session& session, store::SavedCharacter snapshot, bool leaving);

    // Poll before collecting autosaves, then submit the newest work per character.
    void Poll(DatabaseWorker& worker, double now);
    void Submit(DatabaseWorker& worker);
    ShutdownResult Drain(DatabaseWorker& worker, double now, const std::function<void()>& service,
                         std::chrono::milliseconds budget = std::chrono::seconds(10));

    std::size_t Pending() const { return m_saves.size(); }
    std::size_t Failures() const { return m_saveFailures; }
    double OldestSeconds(Clock::time_point now) const;

private:
    using Snapshot = std::shared_ptr<const store::SavedCharacter>;
    struct PendingSave {
        Clock::time_point since = Clock::now();
        Clock::time_point replacementSince{};
        Snapshot latest; // null means release an unused claim without writing data
        std::shared_ptr<store::SaveHistory> history; // outlives the player during logout
        bool publishing = false;
        bool durable = false;
        bool leaving = false;
        bool writing = false;
        double retryAt = 0;
        double delay = 1;
    };

    void Publish(PendingSave& entry, bool retry);
    void Complete(std::int64_t id, const Snapshot& snapshot, bool ok);
    void Retry(PendingSave& entry);

    AutosaveSchedule m_schedule;
    WorldMetrics& m_metrics;
    Profile* m_profile;
    SaveJournal m_journal;
    double m_now = 0;
    std::size_t m_saveFailures = 0;
    std::map<std::int64_t, PendingSave> m_saves;
    JournalWriter m_writer; // joins before the journal and pending state are destroyed
};

} // namespace mv
