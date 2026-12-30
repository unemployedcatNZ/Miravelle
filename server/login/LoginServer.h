#pragma once

// The login server: accounts, characters, and tickets into the world. Players come here first; it checks who
// they are against the database and hands them a one-time ticket for the world server. It never runs the world.

#include "Database.h"

#include "miravelle/shared/net/Transport.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>

namespace mv {

struct LoginConfig {
    std::uint16_t port = net::kDefaultLoginPort;
    std::size_t maxClients = 256;
    std::string worldHost = "127.0.0.1"; // given to players with their ticket
    std::uint16_t worldPort = net::kDefaultPort;
    bool loopbackOnly = false;
};

class LoginServer {
public:
    LoginServer(LoginConfig config, std::string databaseConnection, std::optional<net::ServerIdentity> identity = std::nullopt);
    ~LoginServer();

    bool Start();
    // One round of work: network, then finished database jobs.
    void Tick();
    void Run(); // until Stop()
    void Stop() { m_stop.store(true); }

    const net::PublicKey& Key() const { return m_net.Key(); }

private:
    struct Session {
        std::int64_t accountId = 0; // 0: not logged in yet
        bool busy = false;          // a database job is out for this player; one at a time
        double requests = 30.0;     // how many more requests they may make just now; refills with time
        std::chrono::steady_clock::time_point refilledAt = std::chrono::steady_clock::now();
    };
    struct Attempts {
        int failures = 0;
        std::chrono::steady_clock::time_point lockedUntil{};
    };

    // Failed logins and new accounts, by address, so guessing across many emails is slow too.
    struct AddressTries {
        int count = 0;
        std::chrono::steady_clock::time_point since{};
    };

    AddressTries& TriesFrom(std::uint32_t peer);
    void ForgetOldTries();
    bool TooFast(Session& session);
    void Handle(std::uint32_t peer, const std::vector<std::uint8_t>& data);
    void SendList(std::uint32_t peer, std::int64_t accountId, bool ok, std::string message);
    void Refuse(std::uint32_t peer, std::string message);
    template <typename Message> void Send(std::uint32_t peer, const Message& m);

    LoginConfig m_config;
    std::optional<net::ServerIdentity> m_identity;
    net::NetServer m_net;
    DatabaseWorker m_db;
    std::unordered_map<std::uint32_t, Session> m_sessions;
    std::map<std::string, Attempts> m_attempts; // by email, so guessing one account's password is slow
    std::map<std::string, AddressTries> m_addressTries;
    std::atomic<bool> m_stop{false};
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true); // replies check this before touching us
};

} // namespace mv
