#pragma once

// What the account and database tests share.

#include "Database.h"
#include "TestFramework.h"

#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/net/Transport.h"

#include <barrier>
#include <chrono>
#include <functional>
#include <stdexcept>
#include <thread>

namespace account_tests {

using namespace mv;

inline std::unique_ptr<CollisionWorld> Flat()
{
    return std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
}

inline net::WorldRules Rules()
{
    net::WorldRules rules;
    rules.spawn = {0.0f, 0.0f, 0.0f};
    rules.killHeight = -50.0f;
    return rules;
}

template <typename T> std::optional<T> Last(const std::vector<net::NetEvent>& events, net::MessageType type)
{
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
        T m;
        if (it->type == net::NetEvent::Type::Received && net::PeekType(it->data) == type && net::Decode(it->data, m)) return m;
    }
    return std::nullopt;
}

inline bool Pump(const std::function<void()>& tick, net::NetClient& client, std::vector<net::NetEvent>& received, const std::function<bool()>& done)
{
    for (int i = 0; i < 1000; ++i) {
        tick();
        client.Poll(received);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

// Driven by test-database.ps1. The runner owns pg_ctl and acknowledges each transition
// in its private working directory. No process control or fault injection in the servers.

inline void RequireOutage(bool ok, const std::string& what)
{
    if (!ok) throw std::runtime_error(what);
}

inline void Block(Database& db, const std::string& table)
{
    RequireOutage(db.Exec("BEGIN").Ok() && db.Exec("LOCK TABLE " + table + " IN ACCESS EXCLUSIVE MODE").Ok(),
        "Cannot lock " + table);
}

// Wait for a real reader/writer on our locked relation. A fixed sleep could miss the query.
inline bool Blocked(Database& db, const std::string& mode)
{
    const auto r = db.Exec("SELECT 1 FROM pg_locks w JOIN pg_locks holder USING (database, relation) "
                           "WHERE holder.pid = pg_backend_pid() AND holder.mode = 'AccessExclusiveLock' "
                           "AND NOT w.granted AND w.mode = $1", {mode});
    RequireOutage(r.Ok(), "Cannot inspect lock waiters");
    return r.Rows() > 0;
}

} // namespace account_tests
