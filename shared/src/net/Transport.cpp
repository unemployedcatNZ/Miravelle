// ENet needs the Winsock headers before header-only logging pulls in windows.h.
#include <enet/enet.h>

#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/Log.h"

#include <sodium.h>

#include <chrono>
#include <cstring>
#include <mutex>
#include <string_view>
#include <thread>
#include <unordered_map>

namespace mv::net {

namespace {

// ENet and libsodium need starting once per process.
void EnsureStarted()
{
    static std::once_flag once;
    std::call_once(once, [] {
        if (enet_initialize() != 0) {
            MV_ERROR("Couldn't start networking (ENet)");
        } else {
            std::atexit(enet_deinitialize);
        }
        if (sodium_init() < 0) {
            MV_ERROR("Couldn't start encryption (libsodium)");
        }
    });
}

// Packet layouts.
//   Handshake (unencrypted, reliable): kHandshake, kind, 32-byte public key.
//   Data: channel, 8-byte counter, then the sealed message (16-byte tag + message).
// The counter and channel make each packet's nonce; a counter that doesn't go up is a replay and is dropped.
constexpr std::uint8_t kHandshake = 0xA5;
constexpr std::uint8_t kClientHello = 1;
constexpr std::uint8_t kServerHello = 2;
constexpr std::size_t kHandshakeSize = 2 + 32;
constexpr std::size_t kHeaderSize = 1 + 8;

struct Secure {
    bool ready = false;
    std::uint8_t rx[crypto_kx_SESSIONKEYBYTES] = {};
    std::uint8_t tx[crypto_kx_SESSIONKEYBYTES] = {};
    std::uint64_t sent[kChannelCount] = {};
    std::uint64_t received[kChannelCount] = {}; // highest counter seen so far, per channel

    ~Secure()
    {
        sodium_memzero(rx, sizeof(rx));
        sodium_memzero(tx, sizeof(tx));
    }
};

void MakeNonce(std::uint8_t channel, std::uint64_t counter, std::uint8_t (&nonce)[crypto_secretbox_NONCEBYTES])
{
    std::memset(nonce, 0, sizeof(nonce));
    std::memcpy(nonce, &counter, 8);
    nonce[8] = channel;
}

ENetPacket* Seal(Secure& s, Channel channel, std::span<const std::uint8_t> data)
{
    const auto c = static_cast<std::uint8_t>(channel);
    const std::uint64_t counter = ++s.sent[c];
    std::vector<std::uint8_t> packet(kHeaderSize + crypto_secretbox_MACBYTES + data.size());
    packet[0] = c;
    std::memcpy(packet.data() + 1, &counter, 8);
    std::uint8_t nonce[crypto_secretbox_NONCEBYTES];
    MakeNonce(c, counter, nonce);
    crypto_secretbox_easy(packet.data() + kHeaderSize, data.data(), data.size(), nonce, s.tx);
    // Unreliable packets are still sequenced: a late one is dropped rather than delivered out of order.
    const enet_uint32 flags = channel == Channel::Reliable ? ENET_PACKET_FLAG_RELIABLE : 0;
    return enet_packet_create(packet.data(), packet.size(), flags);
}

// Opens a sealed packet. Returns false for anything forged, damaged or replayed.
bool Open(Secure& s, const ENetPacket* packet, std::vector<std::uint8_t>& out)
{
    if (!s.ready || packet->dataLength < kHeaderSize + crypto_secretbox_MACBYTES) return false;
    const std::uint8_t c = packet->data[0];
    if (c >= kChannelCount) return false;
    std::uint64_t counter = 0;
    std::memcpy(&counter, packet->data + 1, 8);
    if (counter <= s.received[c]) return false;
    std::uint8_t nonce[crypto_secretbox_NONCEBYTES];
    MakeNonce(c, counter, nonce);
    out.resize(packet->dataLength - kHeaderSize - crypto_secretbox_MACBYTES);
    if (crypto_secretbox_open_easy(out.data(), packet->data + kHeaderSize, packet->dataLength - kHeaderSize, nonce, s.rx) != 0) return false;
    s.received[c] = counter;
    return true;
}

ENetPacket* HandshakePacket(std::uint8_t kind, const PublicKey& key)
{
    std::uint8_t data[kHandshakeSize] = {kHandshake, kind};
    std::memcpy(data + 2, key.data(), 32);
    return enet_packet_create(data, sizeof(data), ENET_PACKET_FLAG_RELIABLE);
}

bool ReadHandshake(const ENetPacket* packet, std::uint8_t kind, PublicKey& key)
{
    if (packet->dataLength != kHandshakeSize || packet->data[0] != kHandshake || packet->data[1] != kind) return false;
    std::memcpy(key.data(), packet->data + 2, 32);
    return true;
}

// The most one incoming message (or one connection's undelivered messages) may take up on a server. Far above anything
// the game sends; ENet's own limit of 32 MB per connection would let a few of them fill the server's memory.
constexpr std::size_t kMaxServerBacklog = 1024 * 1024;
// A connection that hasn't swapped keys in this time is closed: it isn't the game.
constexpr auto kHandshakeTime = std::chrono::seconds(5);

void ConfigurePeer(ENetPeer* peer) { enet_peer_timeout(peer, 0, kTimeoutMs / 2, kTimeoutMs); }

std::string PeerAddress(const ENetPeer* peer)
{
    char host[64] = {};
    enet_address_get_host_ip(&peer->address, host, sizeof(host));
    return std::string(host) + ":" + std::to_string(peer->address.port);
}

} // namespace

// ---- Keys ----

ServerIdentity ServerIdentity::Generate()
{
    EnsureStarted();
    ServerIdentity id;
    crypto_kx_keypair(id.publicKey.data(), id.secretKey.data());
    return id;
}

std::string ToHex(std::span<const std::uint8_t> bytes)
{
    std::string hex(bytes.size() * 2 + 1, '\0');
    sodium_bin2hex(hex.data(), hex.size(), bytes.data(), bytes.size());
    hex.pop_back();
    return hex;
}

std::string ServerIdentity::SecretHex() const { return ToHex(secretKey); }

namespace {
template <std::size_t N>
bool FromHex(const std::string& hex, std::array<std::uint8_t, N>& out)
{
    std::size_t length = 0;
    return hex.size() == N * 2 && sodium_hex2bin(out.data(), N, hex.c_str(), hex.size(), nullptr, &length, nullptr) == 0 && length == N;
}
} // namespace

std::optional<ServerIdentity> ServerIdentity::FromSecretHex(const std::string& hex)
{
    EnsureStarted();
    ServerIdentity id;
    if (!FromHex(hex, id.secretKey)) return std::nullopt;
    crypto_scalarmult_base(id.publicKey.data(), id.secretKey.data());
    return id;
}

std::optional<PublicKey> PublicKeyFromHex(const std::string& hex)
{
    PublicKey key;
    if (!FromHex(hex, key)) return std::nullopt;
    return key;
}

// ---- Server ----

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

// ---- Client ----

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
