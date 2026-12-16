#pragma once

#include "net/KnownServers.h"

#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"

#include <optional>
#include <string>
#include <vector>

namespace mv {

// The client's conversation with the login server: logging in, choosing or making a character, and getting
// the ticket that lets us into the world. One request at a time; each gets one answer.
class LoginSession {
public:
    struct Events {
        std::optional<net::CharacterList> list; // an answer: our characters, or why not
        std::optional<net::PlayTicket> ticket;  // in we go
        std::string failure;                    // couldn't talk to the server at all
    };

    // Connects (if needed) and sends the request once the connection is secure.
    void LogIn(const std::string& host, std::uint16_t port, KnownServers* known, bool createAccount, const std::string& email,
        const std::string& password);
    void CreateCharacter(const std::string& name, std::uint8_t appearance);
    void DeleteCharacter(std::int64_t id);
    void Play(std::int64_t id);
    // Our characters again, on the login we still have (after leaving the world).
    void ListCharacters();
    // Still logged in: connected, with nothing failed since.
    bool Connected() const { return m_client.IsConnected(); }
    void Close();

    Events Poll(double localTime);
    bool Waiting() const { return m_waiting; }

private:
    void Send(const std::vector<std::uint8_t>& message);

    net::NetClient m_client;
    KnownServers* m_known = nullptr;
    std::string m_host;
    std::uint16_t m_port = 0;
    std::vector<std::uint8_t> m_queued; // waiting for the connection
    bool m_waiting = false;
    double m_deadline = -1.0;
    std::vector<net::NetEvent> m_events;
};

} // namespace mv
