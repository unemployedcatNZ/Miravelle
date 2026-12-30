#pragma once

#include "Store.h"

#include <filesystem>

namespace mv {

// One writer per database. Startup runs on the DB worker, then the simulation
// owns the journal and removes only the latest acknowledged snapshot.
class SaveJournal {
public:
    SaveJournal() = default;
    ~SaveJournal();
    SaveJournal(const SaveJournal&) = delete;
    SaveJournal& operator=(const SaveJournal&) = delete;

    bool BeginWorld(Database& db, const std::filesystem::path& root);
    // Elapsed milliseconds per publication attempt. Negative stages were never reached.
    struct Timing {
        double serialize = -1, write = -1, flush = -1, close = -1, replace = -1, total = 0;
        std::size_t bytes = 0;
        const char* failed = "none";
    };
    bool Write(const store::SavedCharacter& snapshot, Timing* timing = nullptr);
    bool Confirm(std::int64_t id);
    bool WriteRemoval(const store::Removal& event);
    bool ConfirmRemoval(const std::string& id);
    std::vector<store::Removal> TakePendingReports() { return std::move(m_pendingReports); }

private:
    bool Open(Database& db, const std::filesystem::path& directory);
    bool Recover(Database& db);
    bool RecoverRemovals(Database& db);
    std::vector<store::Removal> m_pendingReports;
    std::filesystem::path m_directory;
    void* m_lock = nullptr;
};

} // namespace mv
