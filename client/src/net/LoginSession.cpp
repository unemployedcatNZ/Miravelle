#include "net/LoginSession.h"

#include "miravelle/shared/Log.h"

namespace mv {

namespace {
constexpr double kAnswerSeconds = 12.0;
}

void LoginSession::LogIn(const std::string& host, std::uint16_t port, KnownServers* known, bool createAccount, const std::string& email,
    const std::string& password)
{
    m_known = known;
    if (!m_client.IsConnected() || host != m_host || port != m_port) {
        m_client.Disconnect();
        m_host = host;
        m_port = port;
        const auto expected = known ? known->Find(host, port) : std::nullopt;
        if (!m_client.Connect(host, port, expected)) {
            MV_WARN("Couldn't start connecting to the login server {}:{}", host, port);
        }
    }
    Send(net::Encode(net::AccountRequest{net::kProtocolVersion, createAccount, email, password}));
}

void LoginSession::CreateCharacter(const std::string& name, std::uint8_t appearance)
{
    Send(net::Encode(net::CreateCharacterRequest{name, appearance}));
}

void LoginSession::DeleteCharacter(std::int64_t id) { Send(net::Encode(net::DeleteCharacterRequest{id})); }

void LoginSession::Play(std::int64_t id) { Send(net::Encode(net::PlayRequest{id})); }

void LoginSession::ListCharacters() { Send(net::Encode(net::ListCharactersRequest{})); }

void LoginSession::Close()
{
    m_client.Disconnect();
    m_waiting = false;
    m_queued.clear();
}

void LoginSession::Send(const std::vector<std::uint8_t>& message)
{
    m_waiting = true;
    m_deadline = -1.0; // set on the next Poll
    if (m_client.IsConnected()) {
        m_client.Send(net::Channel::Reliable, message);
        m_client.Flush();
    } else {
        m_queued = message;
    }
}

LoginSession::Events LoginSession::Poll(double localTime)
{
    Events events;
    if (m_waiting && m_deadline < 0.0) m_deadline = localTime + kAnswerSeconds;
    m_events.clear();
    m_client.Poll(m_events);
    for (const net::NetEvent& e : m_events) {
        switch (e.type) {
        case net::NetEvent::Type::Connected:
            if (m_known && m_client.ServerKey()) m_known->Remember(m_host, m_port, *m_client.ServerKey());
            if (!m_queued.empty()) {
                m_client.Send(net::Channel::Reliable, m_queued);
                m_client.Flush();
                m_queued.clear();
            }
            break;
        case net::NetEvent::Type::Disconnected:
            if (m_waiting) {
                events.failure = m_client.KeyMismatch()
                                     ? "This login server isn't the one you used before (its key has changed), so the game won't trust it."
                                     : "Can't reach the login server. Please try again in a moment.";
            }
            m_waiting = false;
            m_queued.clear();
            break;
        case net::NetEvent::Type::Received: {
            const auto type = net::PeekType(e.data);
            if (type == net::MessageType::CharacterList) {
                net::CharacterList list;
                if (net::Decode(e.data, list)) {
                    events.list = std::move(list);
                    m_waiting = false;
                }
            } else if (type == net::MessageType::PlayTicket) {
                net::PlayTicket ticket;
                if (net::Decode(e.data, ticket)) {
                    events.ticket = std::move(ticket);
                    m_waiting = false;
                }
            }
            break;
        }
        }
    }
    if (m_waiting && localTime > m_deadline && m_deadline >= 0.0) {
        m_waiting = false;
        m_queued.clear();
        m_client.Disconnect();
        events.failure = "The login server didn't answer. Please try again.";
    }
    return events;
}

} // namespace mv
