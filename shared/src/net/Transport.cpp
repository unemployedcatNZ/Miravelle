#include "miravelle/shared/net/Transport.h"

#include "miravelle/shared/Log.h"

#include <enet/enet.h>

#include <mutex>
#include <unordered_map>

namespace mv::net {

namespace {

// ENet needs starting once per process.
void EnsureEnet()
{
    static std::once_flag once;
    std::call_once(once, [] {
        if (enet_initialize() != 0) {
            MV_ERROR("Couldn't start networking (ENet)");
            return;
        }
        std::atexit(enet_deinitialize);
    });
}

ENetPacket* MakePacket(Channel channel, std::span<const std::uint8_t> data)
{
    // Unreliable packets are still sequenced: a late one is dropped rather than delivered out of order.
    const enet_uint32 flags = channel == Channel::Reliable ? ENET_PACKET_FLAG_RELIABLE : 0;
    return enet_packet_create(data.data(), data.size(), flags);
}

void ConfigurePeer(ENetPeer* peer) { enet_peer_timeout(peer, 0, kTimeoutMs / 2, kTimeoutMs); }

std::string PeerAddress(const ENetPeer* peer)
{
    char host[64] = {};
    enet_address_get_host_ip(&peer->address, host, sizeof(host));
    return std::string(host) + ":" + std::to_string(peer->address.port);
}

} // namespace

// ---- Server ----

struct NetServer::Impl {
    ENetHost* host = nullptr;
    std::uint32_t nextId = 1;
    std::unordered_map<std::uint32_t, ENetPeer*> peers;

    static std::uint32_t IdOf(const ENetPeer* peer) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(peer->data)); }
    ENetPeer* Find(std::uint32_t id) const
    {
        const auto it = peers.find(id);
        return it == peers.end() ? nullptr : it->second;
    }
};

NetServer::NetServer() : m_impl(std::make_unique<Impl>()) { EnsureEnet(); }

NetServer::~NetServer()
{
    if (m_impl->host) {
        for (const auto& [id, peer] : m_impl->peers) {
            enet_peer_disconnect_now(peer, 0);
        }
        enet_host_destroy(m_impl->host);
    }
}

bool NetServer::Listen(std::uint16_t port, std::size_t maxClients)
{
    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = port;
    m_impl->host = enet_host_create(&address, maxClients, kChannelCount, 0, 0);
    return m_impl->host != nullptr;
}

void NetServer::Poll(std::vector<NetEvent>& out)
{
    if (!m_impl->host) return;
    ENetEvent event;
    while (enet_host_service(m_impl->host, &event, 0) > 0) {
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT: {
            const std::uint32_t id = m_impl->nextId++;
            event.peer->data = reinterpret_cast<void*>(static_cast<std::uintptr_t>(id));
            ConfigurePeer(event.peer);
            m_impl->peers[id] = event.peer;
            out.push_back({NetEvent::Type::Connected, id, {}});
            break;
        }
        case ENET_EVENT_TYPE_RECEIVE: {
            const std::uint32_t id = Impl::IdOf(event.peer);
            if (id != 0) {
                out.push_back({NetEvent::Type::Received, id, {event.packet->data, event.packet->data + event.packet->dataLength}});
            }
            enet_packet_destroy(event.packet);
            break;
        }
        case ENET_EVENT_TYPE_DISCONNECT: {
            const std::uint32_t id = Impl::IdOf(event.peer);
            if (id != 0 && m_impl->peers.erase(id) > 0) {
                out.push_back({NetEvent::Type::Disconnected, id, {}});
            }
            event.peer->data = nullptr;
            break;
        }
        case ENET_EVENT_TYPE_NONE:
            break;
        }
    }
}

void NetServer::Send(std::uint32_t peer, Channel channel, std::span<const std::uint8_t> data)
{
    if (ENetPeer* p = m_impl->Find(peer)) {
        enet_peer_send(p, static_cast<enet_uint8>(channel), MakePacket(channel, data));
    }
}

void NetServer::Disconnect(std::uint32_t peer)
{
    if (ENetPeer* p = m_impl->Find(peer)) {
        enet_peer_disconnect_later(p, 0);
        p->data = nullptr; // we've forgotten them; don't report the disconnect
        m_impl->peers.erase(peer);
    }
}

void NetServer::Flush()
{
    if (m_impl->host) enet_host_flush(m_impl->host);
}

std::uint32_t NetServer::RoundTripMs(std::uint32_t peer) const
{
    const ENetPeer* p = m_impl->Find(peer);
    return p ? p->roundTripTime : 0;
}

std::string NetServer::Address(std::uint32_t peer) const
{
    const ENetPeer* p = m_impl->Find(peer);
    return p ? PeerAddress(p) : std::string("?");
}

// ---- Client ----

struct NetClient::Impl {
    ENetHost* host = nullptr;
    ENetPeer* peer = nullptr;
    bool connected = false;

    void Destroy()
    {
        if (host) enet_host_destroy(host);
        host = nullptr;
        peer = nullptr;
        connected = false;
    }
};

NetClient::NetClient() : m_impl(std::make_unique<Impl>()) { EnsureEnet(); }

NetClient::~NetClient()
{
    Disconnect();
}

bool NetClient::Connect(const std::string& host, std::uint16_t port)
{
    m_impl->Destroy();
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
    return true;
}

void NetClient::Poll(std::vector<NetEvent>& out)
{
    if (!m_impl->host) return;
    ENetEvent event;
    while (m_impl->host && enet_host_service(m_impl->host, &event, 0) > 0) {
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            m_impl->connected = true;
            out.push_back({NetEvent::Type::Connected, 0, {}});
            break;
        case ENET_EVENT_TYPE_RECEIVE:
            out.push_back({NetEvent::Type::Received, 0, {event.packet->data, event.packet->data + event.packet->dataLength}});
            enet_packet_destroy(event.packet);
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            out.push_back({NetEvent::Type::Disconnected, 0, {}});
            m_impl->Destroy();
            break;
        case ENET_EVENT_TYPE_NONE:
            break;
        }
    }
}

void NetClient::Send(Channel channel, std::span<const std::uint8_t> data)
{
    if (m_impl->peer && m_impl->connected) {
        enet_peer_send(m_impl->peer, static_cast<enet_uint8>(channel), MakePacket(channel, data));
    }
}

void NetClient::Disconnect()
{
    if (!m_impl->host) return;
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
    if (m_impl->host) enet_host_flush(m_impl->host);
}

bool NetClient::IsConnected() const { return m_impl->connected; }

std::uint32_t NetClient::RoundTripMs() const { return m_impl->peer ? m_impl->peer->roundTripTime : 0; }

} // namespace mv::net
