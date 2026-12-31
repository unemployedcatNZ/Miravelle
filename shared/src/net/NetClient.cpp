#include "miravelle/shared/net/Transport.h"

#include "SecureChannel.h"

#include "miravelle/shared/Log.h"

#include <enet/enet.h>
#include <sodium.h>

#include <chrono>
#include <mutex>
#include <thread>

// The client's end of the connection.
namespace mv::net {

struct NetClient::Impl {
    ENetHost* host = nullptr;
    ENetPeer* peer = nullptr;
    bool connected = false; // ENet connection up
    std::unique_ptr<Secure> secure;
    PublicKey ourPublic{};
    std::array<std::uint8_t, 32> ourSecret{};
    std::optional<PublicKey> expected;
    std::optional<PublicKey> serverKey;
    bool mismatch = false;

    // One owner thread handles all game events and session state. While it renders, the pump
    // services only ENet. Never wait for socket readiness or join while holding the host lock.
    mutable std::mutex hostMutex;
    std::jthread pump;

    void StartPump()
    {
        pump = std::jthread([this, socket = host->socket](std::stop_token stop) {
            bool failed = false;
            while (!stop.stop_requested()) {
                // Incoming datagrams wake us immediately. The timeout services ENet timers when idle.
                enet_uint32 condition = ENET_SOCKET_WAIT_RECEIVE;
                int result = enet_socket_wait(socket, &condition, 20);
                if (result >= 0) {
                    std::lock_guard lock(hostMutex);
                    // A null event leaves game messages queued until the owner calls Poll.
                    result = enet_host_service(host, nullptr, 0);
                }
                if (result < 0) {
                    if (!failed) MV_WARN("Client network service failed, retrying");
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
                failed = result < 0;
            }
        });
    }

    void StopPump()
    {
        if (pump.joinable()) {
            pump.request_stop();
            pump.join();
        }
    }

    void Destroy()
    {
        StopPump();
        if (host) enet_host_destroy(host);
        host = nullptr;
        peer = nullptr;
        connected = false;
        secure.reset();
        sodium_memzero(ourSecret.data(), ourSecret.size());
    }
};

NetClient::NetClient() : m_impl(std::make_unique<Impl>()) { EnsureStarted(); }

NetClient::~NetClient()
{
    Disconnect();
}

bool NetClient::Connect(const std::string& host, std::uint16_t port, std::optional<PublicKey> expectedKey)
{
    m_impl->Destroy();
    m_impl->expected = expectedKey;
    m_impl->serverKey.reset();
    m_impl->mismatch = false;
    m_impl->host = enet_host_create(nullptr, 1, kChannelCount, 0, 0);
    if (!m_impl->host) return false;
    ENetAddress address{};
    if (enet_address_set_host(&address, host.c_str()) != 0) {
        MV_WARN("Couldn't find server '{}'", host);
        m_impl->Destroy();
        return false;
    }
    address.port = port;
    m_impl->peer = enet_host_connect(m_impl->host, &address, kChannelCount, 0);
    if (!m_impl->peer) {
        m_impl->Destroy();
        return false;
    }
    ConfigurePeer(m_impl->peer);
    // Measure even the initial round trip independently of the next rendered frame.
    enet_host_flush(m_impl->host);
    m_impl->StartPump();
    return true;
}

void NetClient::Poll(std::vector<NetEvent>& out)
{
    std::unique_lock lock(m_impl->hostMutex);
    ENetEvent event;
    std::vector<std::uint8_t> plain;
    while (m_impl->host && enet_host_service(m_impl->host, &event, 0) > 0) {
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            // A fresh key pair for every connection; then wait for the server's.
            m_impl->connected = true;
            m_impl->secure = std::make_unique<Secure>();
            crypto_kx_keypair(m_impl->ourPublic.data(), m_impl->ourSecret.data());
            enet_peer_send(m_impl->peer, static_cast<enet_uint8>(Channel::Reliable), HandshakePacket(kClientHello, m_impl->ourPublic));
            break;
        case ENET_EVENT_TYPE_RECEIVE: {
            Secure* s = m_impl->secure.get();
            if (s && !s->ready) {
                PublicKey serverKey;
                bool ok = ReadHandshake(event.packet, kServerHello, serverKey);
                if (ok && m_impl->expected && *m_impl->expected != serverKey) {
                    MV_ERROR("The server's identity key has changed: refusing to connect (someone may be pretending to be it)");
                    m_impl->mismatch = true;
                    ok = false;
                }
                ok = ok && crypto_kx_client_session_keys(s->rx, s->tx, m_impl->ourPublic.data(), m_impl->ourSecret.data(), serverKey.data()) == 0;
                enet_packet_destroy(event.packet);
                if (!ok) {
                    enet_peer_disconnect_now(m_impl->peer, 0);
                    lock.unlock();
                    m_impl->Destroy();
                    out.push_back({NetEvent::Type::Disconnected, 0, {}});
                    return;
                }
                s->ready = true;
                m_impl->serverKey = serverKey;
                sodium_memzero(m_impl->ourSecret.data(), m_impl->ourSecret.size());
                out.push_back({NetEvent::Type::Connected, 0, {}});
                break;
            }
            if (s && Open(*s, event.packet, plain)) {
                out.push_back({NetEvent::Type::Received, 0, plain});
            }
            enet_packet_destroy(event.packet);
            break;
        }
        case ENET_EVENT_TYPE_DISCONNECT:
            out.push_back({NetEvent::Type::Disconnected, 0, {}});
            lock.unlock();
            m_impl->Destroy();
            return;
        case ENET_EVENT_TYPE_NONE:
            break;
        }
    }
}

void NetClient::Send(Channel channel, std::span<const std::uint8_t> data)
{
    std::lock_guard lock(m_impl->hostMutex);
    if (m_impl->peer && IsConnected()) {
        enet_peer_send(m_impl->peer, static_cast<enet_uint8>(channel), Seal(*m_impl->secure, channel, data));
    }
}

void NetClient::Disconnect()
{
    if (!m_impl->host) return;
    m_impl->StopPump();
    if (m_impl->peer && m_impl->connected) {
        enet_peer_disconnect(m_impl->peer, 0);
        // Give the server a moment to hear us go, so it doesn't wait for a timeout.
        ENetEvent event;
        while (enet_host_service(m_impl->host, &event, 200) > 0) {
            if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                enet_packet_destroy(event.packet);
            } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
                break;
            }
        }
    }
    m_impl->Destroy();
}

void NetClient::Flush()
{
    std::lock_guard lock(m_impl->hostMutex);
    if (m_impl->host) enet_host_flush(m_impl->host);
}

bool NetClient::IsConnected() const { return m_impl->connected && m_impl->secure && m_impl->secure->ready; }

std::uint32_t NetClient::RoundTripMs() const
{
    std::lock_guard lock(m_impl->hostMutex);
    return m_impl->peer ? m_impl->peer->roundTripTime : 0;
}

std::optional<PublicKey> NetClient::ServerKey() const { return m_impl->serverKey; }

bool NetClient::KeyMismatch() const { return m_impl->mismatch; }

} // namespace mv::net
