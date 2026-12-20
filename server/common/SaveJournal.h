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
    bool Write(const store::SavedCharacter& snapshot);
    bool Confirm(std::int64_t id);

private:
    bool Open(Database& db, const std::filesystem::path& directory);
    bool Recover(Database& db);
    std::filesystem::path m_directory;
    void* m_lock = nullptr;
};

} // namespace mv
