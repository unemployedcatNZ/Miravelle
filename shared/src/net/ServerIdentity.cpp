#include "miravelle/shared/net/Transport.h"

#include "SecureChannel.h"

#include <enet/enet.h>
#include <sodium.h>

// The server's key pair, by which players know it's really their server.
namespace mv::net {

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

} // namespace mv::net
