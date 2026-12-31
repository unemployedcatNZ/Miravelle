#include "miravelle/shared/net/Transport.h"

#include "SecureChannel.h"

#include "miravelle/shared/Log.h"

#include <enet/enet.h>
#include <sodium.h>

#include <chrono>
#include <string_view>
#include <unordered_map>

// ENet needs the Winsock headers before header-only logging pulls in windows.h.

// The server's end of the connection.
namespace mv::net {

namespace {

// The most one incoming message (or one connection's undelivered messages) may take up on a server. Far above anything
// the game sends; ENet's own limit of 32 MB per connection would let a few of them fill the server's memory.
constexpr std::size_t kMaxServerBacklog = 1024 * 1024;
// A connection that hasn't swapped keys in this time is closed: it isn't the game.
constexpr auto kHandshakeTime = std::chrono::seconds(5);

std::string PeerAddress(const ENetPeer* peer)
{
    char host[64] = {};
    enet_address_get_host_ip(&peer->address, host, sizeof(host));
    return std::string(host) + ":" + std::to_string(peer->address.port);
}

} // namespace

struct NetServer::Impl {
    ENetHost* host = nullptr;
    ServerIdentity identity;
    std::uint32_t nextId = 1;
    struct Peer {
        ENetPeer* peer;
        Secure secure;
        std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
    };
    std::size_t maxPerAddress = 0;
    bool countLoopback = false;
    std::chrono::steady_clock::time_point lastSweep{};
    std::unordered_map<std::uint32_t, std::unique_ptr<Peer>> peers;

    static std::uint32_t IdOf(const ENetPeer* peer) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(peer->data)); }
    Peer* Find(std::uint32_t id) const
    {
        const auto it = peers.find(id);
        return it == peers.end() ? nullptr : it->second.get();
    }
    void Drop(std::uint32_t id)
    {
        if (Peer* p = Find(id)) {
            enet_peer_disconnect_now(p->peer, 0);
            p->peer->data = nullptr;
            peers.erase(id);
        }
    }
    bool TooManyFrom(const ENetAddress& address) const
    {
        if (!maxPerAddress) return false;
        char text[64] = {};
        enet_address_get_host_ip(&address, text, sizeof(text));
        if (!countLoopback && std::string_view(text).starts_with("127.")) return false;
        std::size_t count = 0;
        for (const auto& [id, p] : peers) count += p->peer->address.host == address.host;
        return count >= maxPerAddress;
    }
    // Closes connections that never swapped keys. Nobody has been told about them, so there's nobody to tell.
    void CloseSilent()
    {
        const auto now = std::chrono::steady_clock::now();
        if (now - lastSweep < std::chrono::seconds(1)) return;
        lastSweep = now;
        std::vector<std::uint32_t> silent;
        for (const auto& [id, p] : peers) {
            if (!p->secure.ready && now - p->since > kHandshakeTime) silent.push_back(id);
        }
        for (const std::uint32_t id : silent) Drop(id);
    }
};

NetServer::NetServer() : m_impl(std::make_unique<Impl>()) { EnsureStarted(); }

NetServer::~NetServer()
{
    if (m_impl->host) {
        for (const auto& [id, peer] : m_impl->peers) {
            enet_peer_disconnect_now(peer->peer, 0);
        }
        enet_host_destroy(m_impl->host);
    }
}

bool NetServer::Listen(std::uint16_t port, std::size_t maxClients, std::optional<ServerIdentity> identity, bool loopbackOnly)
{
    m_impl->identity = identity ? *identity : ServerIdentity::Generate();
    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    if (loopbackOnly && enet_address_set_host_ip(&address, "127.0.0.1") != 0) return false;
    address.port = port;
    m_impl->host = enet_host_create(&address, maxClients, kChannelCount, 0, 0);
    if (!m_impl->host) return false;
    m_impl->host->maximumPacketSize = kMaxServerBacklog;
    m_impl->host->maximumWaitingData = kMaxServerBacklog;
    return true;
}

void NetServer::LimitPerAddress(std::size_t most, bool countLoopback)
{
    m_impl->maxPerAddress = most;
    m_impl->countLoopback = countLoopback;
}

std::uint32_t NetServer::BytesSent() const { return m_impl->host ? m_impl->host->totalSentData : 0; }
std::uint32_t NetServer::BytesReceived() const { return m_impl->host ? m_impl->host->totalReceivedData : 0; }

const PublicKey& NetServer::Key() const { return m_impl->identity.publicKey; }

void NetServer::Poll(std::vector<NetEvent>& out, std::uint32_t waitMs)
{
    if (!m_impl->host) return;
    m_impl->CloseSilent();
    ENetEvent event;
    std::vector<std::uint8_t> plain;
    int result;
    while ((result = enet_host_service(m_impl->host, &event, waitMs)) > 0) {
        waitMs = 0;
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT: {
            if (m_impl->TooManyFrom(event.peer->address)) {
                MV_WARN("Too many connections from {}; closing the newest", PeerAddress(event.peer));
                event.peer->data = nullptr;
                enet_peer_disconnect_now(event.peer, 0);
                break;
            }
            const std::uint32_t id = m_impl->nextId++;
            event.peer->data = reinterpret_cast<void*>(static_cast<std::uintptr_t>(id));
            ConfigurePeer(event.peer);
            m_impl->peers[id] = std::make_unique<Impl::Peer>(Impl::Peer{event.peer, {}});
            break; // "Connected" once the keys are swapped
        }
        case ENET_EVENT_TYPE_RECEIVE: {
            const std::uint32_t id = Impl::IdOf(event.peer);
            Impl::Peer* p = m_impl->Find(id);
            if (p && !p->secure.ready) {
                PublicKey clientKey;
                const PublicKey& pk = m_impl->identity.publicKey;
                if (ReadHandshake(event.packet, kClientHello, clientKey) &&
                    crypto_kx_server_session_keys(p->secure.rx, p->secure.tx, pk.data(), m_impl->identity.secretKey.data(), clientKey.data()) == 0) {
                    p->secure.ready = true;
                    enet_peer_send(event.peer, static_cast<enet_uint8>(Channel::Reliable), HandshakePacket(kServerHello, pk));
                    out.push_back({NetEvent::Type::Connected, id, {}});
                } else {
                    m_impl->Drop(id); // not one of ours
                }
            } else if (p) {
                if (Open(p->secure, event.packet, plain)) {
                    out.push_back({NetEvent::Type::Received, id, plain});
                }
                // Anything that doesn't open is forged, damaged or replayed: ignore it.
            }
            enet_packet_destroy(event.packet);
            break;
        }
        case ENET_EVENT_TYPE_DISCONNECT: {
            const std::uint32_t id = Impl::IdOf(event.peer);
            if (Impl::Peer* p = m_impl->Find(id)) {
                const bool wasReady = p->secure.ready;
                m_impl->peers.erase(id);
                if (wasReady) out.push_back({NetEvent::Type::Disconnected, id, {}});
            }
            event.peer->data = nullptr;
            break;
        }
        case ENET_EVENT_TYPE_NONE:
            break;
        }
    }
    if (result < 0) MV_WARN("Server network service failed");
}

void NetServer::Send(std::uint32_t peer, Channel channel, std::span<const std::uint8_t> data)
{
    if (Impl::Peer* p = m_impl->Find(peer); p && p->secure.ready) {
        enet_peer_send(p->peer, static_cast<enet_uint8>(channel), Seal(p->secure, channel, data));
    }
}

void NetServer::Disconnect(std::uint32_t peer)
{
    if (Impl::Peer* p = m_impl->Find(peer)) {
        enet_peer_disconnect_later(p->peer, 0);
        p->peer->data = nullptr; // we've forgotten them; don't report the disconnect
        m_impl->peers.erase(peer);
    }
}

void NetServer::Flush()
{
    if (m_impl->host) enet_host_flush(m_impl->host);
}

std::uint32_t NetServer::RoundTripMs(std::uint32_t peer) const
{
    const Impl::Peer* p = m_impl->Find(peer);
    return p ? p->peer->roundTripTime : 0;
}

std::string NetServer::Address(std::uint32_t peer) const
{
    const Impl::Peer* p = m_impl->Find(peer);
    return p ? PeerAddress(p->peer) : std::string("?");
}

} // namespace mv::net
