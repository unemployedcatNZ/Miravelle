#pragma once

#include "ServerSettings.h"
#include "Store.h"

#include <cstdio>
#include <cstdlib>

namespace mv::test {

// The disposable cluster takes precedence over the local server.ini test database.
inline std::optional<std::string> TestDatabase()
{
    static const std::optional<std::string> connection = [] {
        char* overrideConnection = nullptr;
        std::size_t length = 0;
        _dupenv_s(&overrideConnection, &length, "MIRAVELLE_TEST_DATABASE");
        if (overrideConnection) {
            std::optional<std::string> value(overrideConnection);
            std::free(overrideConnection);
            return value;
        }
        auto c = ServerSettings().Get("test_database");
        if (!c) std::printf("  (no test_database in server.ini: skipping database tests)\n");
        return c;
    }();
    return connection;
}

// A clean, up-to-date test database.
inline bool ResetDatabase(Database& db)
{
    return db.EnsureConnected() && store::Migrate(db) &&
           db.Exec("TRUNCATE login_tickets, character_equipment, character_quests, character_skills, character_items, characters, accounts RESTART IDENTITY CASCADE").Ok();
}

} // namespace mv::test
