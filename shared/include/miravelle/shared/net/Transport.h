#pragma once

// Connections between the game client and the servers, over UDP (using the ENet library).
// ENet gives us connections, timeouts, and both reliable (arrives once, in order) and unreliable delivery.
//
// Every connection is encrypted (using libsodium). On connecting, the client and server swap keys; from then
// on each packet is sealed so nobody watching can read it (passwords, login tickets) or alter it unnoticed.
// The server proves who it is with a long-term key; the client remembers that key the first time and refuses
// a server whose key has changed, which would mean someone is pretending to be it.
//
// Nothing outside NetServer.cpp, NetClient.cpp and what they share sees ENet or libsodium.

#include "miravelle/shared/net/Protocol.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

struct NetEvent {
    enum class Type { Connected, Disconnected, Received };
    Type type = Type::Received;
    std::uint32_t peer = 0; // server: which client; client: always 0
    std::vector<std::uint8_t> data;
};

// How long a silent connection lasts before it counts as dropped.
inline constexpr std::uint32_t kTimeoutMs = 8000;

using PublicKey = std::array<std::uint8_t, 32>;

// A server's long-term identity. Keep the secret half secret; give clients the public half.
struct ServerIdentity {
    PublicKey publicKey{};
    std::array<std::uint8_t, 32> secretKey{};

    static ServerIdentity Generate();
    // The secret key as 64 hex digits, for a config file; the public key follows from it.
    std::string SecretHex() const;
    static std::optional<ServerIdentity> FromSecretHex(const std::string& hex);
};

std::string ToHex(std::span<const std::uint8_t> bytes);
std::optional<PublicKey> PublicKeyFromHex(const std::string& hex);

// The server end: listens for clients.
class NetServer {
public:
    NetServer();
    ~NetServer();
    NetServer(const NetServer&) = delete;
    NetServer& operator=(const NetServer&) = delete;

    // Listens on all network interfaces by default. Returns false if the port is taken.
    // Without an identity, a new one is made up (fine for tests; clients will see a different key each run).
    bool Listen(std::uint16_t port, std::size_t maxClients, std::optional<ServerIdentity> identity = std::nullopt,
        bool loopbackOnly = false);
    // At most this many connections at once from one address (0: any number), so one computer can't take every place.
    // Connections from this computer itself aren't counted unless asked (tests and load drivers open many).
    void LimitPerAddress(std::size_t most, bool countLoopback = false);
    // Cumulative UDP payload bytes, including ENet overhead. Counters wrap at 2^32.
    std::uint32_t BytesSent() const;
    std::uint32_t BytesReceived() const;

    // Collects what happened since the last call. A client counts as Connected once the keys are swapped.
    // Optionally wait up to waitMs for the first event, then drain immediately available events.
    void Poll(std::vector<NetEvent>& out, std::uint32_t waitMs = 0);
    void Send(std::uint32_t peer, Channel channel, std::span<const std::uint8_t> data);
    // Sends anything queued, then ends the connection. No Disconnected event follows for this peer.
    void Disconnect(std::uint32_t peer);
    void Flush();

    std::uint32_t RoundTripMs(std::uint32_t peer) const;
    std::string Address(std::uint32_t peer) const;
    const PublicKey& Key() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

// The client end: one connection to a server.
class NetClient {
public:
    NetClient();
    ~NetClient();
    NetClient(const NetClient&) = delete;
    NetClient& operator=(const NetClient&) = delete;

    // Starts connecting; Poll reports Connected (once the connection is secure), or Disconnected.
    // `expectedKey`: the server's key from last time, if we've been here before. A different key is refused.
    bool Connect(const std::string& host, std::uint16_t port, std::optional<PublicKey> expectedKey = std::nullopt);
    void Poll(std::vector<NetEvent>& out);
    void Send(Channel channel, std::span<const std::uint8_t> data);
    // Sends anything queued and closes the connection, waiting briefly for the server to hear it.
    void Disconnect();
    void Flush();

    bool IsConnected() const;
    std::uint32_t RoundTripMs() const;
    // The server's key, once connected (remember it for next time).
    std::optional<PublicKey> ServerKey() const;
    // The last attempt was refused because the server's key wasn't the one we expected.
    bool KeyMismatch() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace mv::net
