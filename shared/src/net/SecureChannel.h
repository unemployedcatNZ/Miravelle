#pragma once

// The encryption under every connection: the handshake, and sealing and opening packets.

#include "miravelle/shared/Log.h"
#include "miravelle/shared/net/Transport.h"

#include <enet/enet.h>
#include <sodium.h>

#include <cstring>
#include <mutex>

namespace mv::net {

// ENet and libsodium need starting once per process.
inline void EnsureStarted()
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
inline constexpr std::uint8_t kHandshake = 0xA5;

inline constexpr std::uint8_t kClientHello = 1;
inline constexpr std::uint8_t kServerHello = 2;
inline constexpr std::size_t kHandshakeSize = 2 + 32;
inline constexpr std::size_t kHeaderSize = 1 + 8;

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

inline void MakeNonce(std::uint8_t channel, std::uint64_t counter, std::uint8_t (&nonce)[crypto_secretbox_NONCEBYTES])
{
    std::memset(nonce, 0, sizeof(nonce));
    std::memcpy(nonce, &counter, 8);
    nonce[8] = channel;
}

inline ENetPacket* Seal(Secure& s, Channel channel, std::span<const std::uint8_t> data)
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
inline bool Open(Secure& s, const ENetPacket* packet, std::vector<std::uint8_t>& out)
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

inline ENetPacket* HandshakePacket(std::uint8_t kind, const PublicKey& key)
{
    std::uint8_t data[kHandshakeSize] = {kHandshake, kind};
    std::memcpy(data + 2, key.data(), 32);
    return enet_packet_create(data, sizeof(data), ENET_PACKET_FLAG_RELIABLE);
}

inline bool ReadHandshake(const ENetPacket* packet, std::uint8_t kind, PublicKey& key)
{
    if (packet->dataLength != kHandshakeSize || packet->data[0] != kHandshake || packet->data[1] != kind) return false;
    std::memcpy(key.data(), packet->data + 2, 32);
    return true;
}

inline void ConfigurePeer(ENetPeer* peer) { enet_peer_timeout(peer, 0, kTimeoutMs / 2, kTimeoutMs); }

} // namespace mv::net
