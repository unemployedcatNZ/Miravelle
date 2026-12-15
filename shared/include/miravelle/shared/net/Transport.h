#pragma once

// Connections between the game client and the world server, over UDP (using the ENet library).
// ENet gives us connections, timeouts, and both reliable (arrives once, in order) and unreliable delivery.
// Nothing outside Transport.cpp sees ENet itself.

#include "miravelle/shared/net/Protocol.h"

#include <cstdint>
#include <memory>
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

// The server end: listens for clients.
class NetServer {
public:
    NetServer();
    ~NetServer();
    NetServer(const NetServer&) = delete;
    NetServer& operator=(const NetServer&) = delete;

    // Listens on all network interfaces. Returns false if the port is taken.
    bool Listen(std::uint16_t port, std::size_t maxClients);

    // Collects what happened since the last call (connections, messages, drops).
    void Poll(std::vector<NetEvent>& out);
    void Send(std::uint32_t peer, Channel channel, std::span<const std::uint8_t> data);
    // Sends anything queued, then ends the connection. No Disconnected event follows for this peer.
    void Disconnect(std::uint32_t peer);
    void Flush();

    std::uint32_t RoundTripMs(std::uint32_t peer) const;
    std::string Address(std::uint32_t peer) const;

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

    // Starts connecting; Poll reports Connected, or Disconnected if the server can't be reached.
    bool Connect(const std::string& host, std::uint16_t port);
    void Poll(std::vector<NetEvent>& out);
    void Send(Channel channel, std::span<const std::uint8_t> data);
    // Sends anything queued and closes the connection, waiting briefly for the server to hear it.
    void Disconnect();
    void Flush();

    bool IsConnected() const;
    std::uint32_t RoundTripMs() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace mv::net
