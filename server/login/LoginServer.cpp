#include "LoginServer.h"

#include "Store.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <cctype>
#include <thread>

namespace mv {

namespace {

// Slowing down password guessing: after this many wrong passwords for one email, logins for it are refused for a while.
constexpr int kFailuresBeforeLock = 5;
constexpr auto kLockTime = std::chrono::seconds(30);
// The same for one address, whatever the emails: failed logins and new accounts together. Generous, since a household
// or a whole campus can share an address.
constexpr int kTriesPerAddress = 30;
constexpr auto kAddressWindow = std::chrono::minutes(10);
constexpr std::size_t kConnectionsPerAddress = 16;
// Requests one connection may make: a burst, then a steady rate. The game's screens never come near it.
constexpr double kRequestBurst = 30.0, kRequestsPerSecond = 5.0;

// Emails are compared without regard to case, so Foo@x.com and foo@x.com share one count of failed tries.
std::string EmailKey(std::string email)
{
    std::transform(email.begin(), email.end(), email.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return email;
}

} // namespace

LoginServer::LoginServer(LoginConfig config, std::string databaseConnection, std::optional<net::ServerIdentity> identity)
    : m_config(std::move(config)), m_identity(identity), m_db(std::move(databaseConnection))
{
}

// Database work runs on its own thread and hands its result back as a callback to run here. Each callback holds a
// copy of m_alive and checks it first, so one that arrives after the server has gone does nothing instead of touching
// freed memory.
LoginServer::~LoginServer()
{
    *m_alive = false;
    m_db.Drain(5.0);
}

bool LoginServer::Start()
{
    if (!m_net.Listen(m_config.port, m_config.maxClients, m_identity, m_config.loopbackOnly)) {
        MV_ERROR("Couldn't listen on port {}", m_config.port);
        return false;
    }
    m_net.LimitPerAddress(kConnectionsPerAddress);
    MV_INFO("Login server listening on port {}, key {}", m_config.port, net::ToHex(m_net.Key()));
    return true;
}

template <typename Message> void LoginServer::Send(std::uint32_t peer, const Message& m)
{
    m_net.Send(peer, net::Channel::Reliable, net::Encode(m));
}

void LoginServer::Refuse(std::uint32_t peer, std::string message)
{
    net::CharacterList list;
    list.ok = false;
    list.message = std::move(message);
    Send(peer, list);
}

// The tries made from this connection's address lately (without the port, which differs for every connection).
LoginServer::AddressTries& LoginServer::TriesFrom(std::uint32_t peer)
{
    const std::string address = m_net.Address(peer);
    AddressTries& tries = m_addressTries[address.substr(0, address.rfind(':'))];
    const auto now = std::chrono::steady_clock::now();
    if (now - tries.since > kAddressWindow) tries = {0, now};
    return tries;
}

// Made-up emails and passing addresses would otherwise be remembered for as long as the server runs.
void LoginServer::ForgetOldTries()
{
    constexpr std::size_t kMany = 10000;
    const auto now = std::chrono::steady_clock::now();
    if (m_attempts.size() > kMany) std::erase_if(m_attempts, [&](const auto& a) { return a.second.lockedUntil <= now; });
    if (m_addressTries.size() > kMany) std::erase_if(m_addressTries, [&](const auto& a) { return now - a.second.since > kAddressWindow; });
}

bool LoginServer::TooFast(Session& session)
{
    const auto now = std::chrono::steady_clock::now();
    const double passed = std::chrono::duration<double>(now - session.refilledAt).count();
    session.requests = std::min(kRequestBurst, session.requests + passed * kRequestsPerSecond) - 1.0;
    session.refilledAt = now;
    return session.requests < 0.0;
}

// One step: handle what has arrived, run the database's finished replies, and send what they produced.
void LoginServer::Tick()
{
    std::vector<net::NetEvent> events;
    m_net.Poll(events);
    for (const net::NetEvent& e : events) {
        switch (e.type) {
        case net::NetEvent::Type::Connected:
            m_sessions[e.peer] = {};
            break;
        case net::NetEvent::Type::Disconnected:
            m_sessions.erase(e.peer);
            break;
        case net::NetEvent::Type::Received:
            Handle(e.peer, e.data);
            break;
        }
    }
    m_db.Poll();
    m_net.Flush();
}

void LoginServer::Run()
{
    while (!m_stop.load()) {
        Tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    MV_INFO("Login server stopping");
    m_db.Drain(5.0);
    m_net.Flush();
}

// Replies to the player with their characters, as `accountId` (on the database thread, then back here).
void LoginServer::SendList(std::uint32_t peer, std::int64_t accountId, bool ok, std::string message)
{
    auto alive = m_alive;
    m_db.Post([this, alive, peer, accountId, ok, message](Database& db) -> DatabaseWorker::Reply {
        auto characters = store::ListCharacters(db, accountId);
        return [this, alive, peer, ok, message, characters = std::move(characters)] {
            if (!*alive) return;
            auto it = m_sessions.find(peer);
            if (it == m_sessions.end()) return;
            it->second.busy = false;
            net::CharacterList list;
            list.ok = ok;
            list.message = message;
            if (!characters) {
                list.refreshFailed = true;
                Send(peer, list);
                return;
            }
            for (const store::CharacterSummary& c : *characters) {
                list.characters.push_back({c.id, c.name, c.appearance.Pack(), static_cast<std::uint16_t>(c.level), c.gear});
            }
            Send(peer, list);
        };
    });
}

// One request from a player. The rules every request follows:
//  - one at a time per connection (`busy`): a second request while the first is with the database is turned away, so
//    nobody can flood the database or race two requests against each other;
//  - everything but logging in needs a logged-in session, and works only on that session's own account (the account
//    id comes from the session, never from the message), so nobody can touch another player's characters;
//  - by the time a reply comes back the player may have gone, so each one checks the session is still there.
void LoginServer::Handle(std::uint32_t peer, const std::vector<std::uint8_t>& data)
{
    auto it = m_sessions.find(peer);
    if (it == m_sessions.end()) return;
    Session& session = it->second;
    if (TooFast(session)) {
        MV_WARN("Connection {} from {} is flooding the login server; closing it", peer, m_net.Address(peer));
        m_sessions.erase(it);
        m_net.Disconnect(peer);
        return;
    }
    const auto type = net::PeekType(data);
    if (!type) return;
    if (session.busy) {
        Refuse(peer, "Please wait a moment.");
        return;
    }
    auto alive = m_alive;

    switch (*type) {
    case net::MessageType::AccountRequest: {
        net::AccountRequest m;
        if (!net::Decode(data, m)) return;
        if (m.protocolVersion != net::kProtocolVersion) {
            Refuse(peer, "Your game is out of date. Please update it.");
            return;
        }
        if (session.accountId != 0) return; // already logged in on this connection
        const std::string key = EmailKey(m.email);
        const auto now = std::chrono::steady_clock::now();
        ForgetOldTries();
        AddressTries& tries = TriesFrom(peer);
        if (tries.count >= kTriesPerAddress) {
            Refuse(peer, "Too many tries from your connection. Please wait a few minutes and try again.");
            return;
        }
        if (m.createAccount) ++tries.count;
        Attempts& attempts = m_attempts[key];
        if (attempts.lockedUntil > now) {
            Refuse(peer, "Too many tries. Please wait a little and try again.");
            return;
        }
        session.busy = true;
        const bool create = m.createAccount;
        m_db.Post([this, alive, peer, create, key, email = m.email, password = m.password](Database& db) -> DatabaseWorker::Reply {
            const store::AccountResult result = create ? store::CreateAccount(db, email, password) : store::Login(db, email, password);
            return [this, alive, peer, create, key, result] {
                if (!*alive) return;
                auto it = m_sessions.find(peer);
                if (it == m_sessions.end()) return;
                if (result.accountId == 0) {
                    it->second.busy = false;
                    // Only failed logins count towards the lock; a refused new account (email taken) isn't guessing, and
                    // a suspended account's password was right.
                    if (!create && !result.suspended) {
                        ++TriesFrom(peer).count;
                        Attempts& a = m_attempts[key];
                        if (++a.failures >= kFailuresBeforeLock) {
                            a.failures = 0;
                            a.lockedUntil = std::chrono::steady_clock::now() + kLockTime;
                        }
                    }
                    Refuse(peer, result.error);
                    return;
                }
                m_attempts.erase(key);
                it->second.accountId = result.accountId;
                MV_INFO("Account {} {} from {}", result.accountId, create ? "created" : "logged in", m_net.Address(peer));
                SendList(peer, result.accountId, true, create ? "Welcome to Miravelle." : "");
            };
        });
        break;
    }
    case net::MessageType::CreateCharacter: {
        net::CreateCharacterRequest m;
        if (!net::Decode(data, m) || session.accountId == 0) return;
        session.busy = true;
        const std::int64_t account = session.accountId;
        m_db.Post([this, alive, peer, account, m](Database& db) -> DatabaseWorker::Reply {
            const store::CreateResult result = store::CreateCharacter(db, account, m.name, game::Appearance::Unpack(m.appearance));
            return [this, alive, peer, account, result] {
                if (!*alive || !m_sessions.contains(peer)) return;
                SendList(peer, account, result.characterId != 0, result.characterId ? "Character created." : result.error);
            };
        });
        break;
    }
    case net::MessageType::DeleteCharacter: {
        net::DeleteCharacterRequest m;
        if (!net::Decode(data, m) || session.accountId == 0) return;
        session.busy = true;
        const std::int64_t account = session.accountId;
        m_db.Post([this, alive, peer, account, m](Database& db) -> DatabaseWorker::Reply {
            const auto result = store::DeleteCharacter(db, account, m.id);
            return [this, alive, peer, account, result] {
                if (!*alive || !m_sessions.contains(peer)) return;
                const bool deleted = result == store::DeleteResult::Deleted;
                SendList(peer, account, deleted, result == store::DeleteResult::InUse
                    ? "That character is online, reconnecting or still saving. Log out and wait a moment before deleting."
                    : deleted ? "Character deleted." : "Couldn't delete that character.");
            };
        });
        break;
    }
    case net::MessageType::ListCharacters: {
        // Back from the world: the same login, so no password again.
        net::ListCharactersRequest m;
        if (!net::Decode(data, m) || session.accountId == 0) return;
        session.busy = true;
        SendList(peer, session.accountId, true, "");
        break;
    }
    case net::MessageType::PlayRequest: {
        net::PlayRequest m;
        if (!net::Decode(data, m) || session.accountId == 0) return;
        session.busy = true;
        const std::int64_t account = session.accountId;
        m_db.Post([this, alive, peer, account, m](Database& db) -> DatabaseWorker::Reply {
            // A one-time ticket for this character, which the world server will check against the database. It's
            // refused (empty) if the character isn't this account's.
            const std::string ticket = store::IssueTicket(db, account, m.id);
            // Suspended since logging in? Then say so.
            const std::string refusal = ticket.empty() ? store::Suspended(db, account).value_or("") : "";
            return [this, alive, peer, ticket, refusal] {
                if (!*alive) return;
                auto it = m_sessions.find(peer);
                if (it == m_sessions.end()) return;
                it->second.busy = false;
                if (ticket.empty()) {
                    Refuse(peer, refusal.empty() ? "Couldn't enter the world with that character." : refusal);
                    return;
                }
                Send(peer, net::PlayTicket{ticket, m_config.worldHost, m_config.worldPort});
            };
        });
        break;
    }
    default:
        break;
    }
}

} // namespace mv
