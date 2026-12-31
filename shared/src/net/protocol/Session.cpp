#include "miravelle/shared/net/protocol/Session.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

#include <cmath>

namespace mv::net {

namespace {

constexpr std::size_t kMaxVersionLength = 32;

} // namespace

std::vector<std::uint8_t> Encode(const Hello& m)
{
    ByteWriter w = Begin(MessageType::Hello);
    w.Put(m.protocolVersion);
    w.PutString(m.gameVersion);
    w.PutString(m.name);
    w.Put(m.resumeToken);
    w.PutBool(m.spawn.has_value());
    w.PutVec2(m.spawn.value_or(glm::vec2(0.0f)));
    w.Put(m.appearance);
    w.PutString(m.ticket);
    w.Put(m.compatibility);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Hello& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Hello, r)) return false;
    // The version comes first, so a server can always read it, even from a client whose Hello has changed shape.
    m.protocolVersion = r.Get<std::uint32_t>();
    if (m.protocolVersion != kProtocolVersion) return r.Ok();
    m.gameVersion = r.GetString(kMaxVersionLength);
    m.name = r.GetString(kMaxNameBytes); // UTF-8; trimmed to kMaxNameLength characters by the server
    m.resumeToken = r.Get<std::uint64_t>();
    const bool hasSpawn = r.GetBool();
    const glm::vec2 spawn = r.GetVec2();
    m.spawn = hasSpawn && std::isfinite(spawn.x) && std::isfinite(spawn.y) ? std::optional(spawn) : std::nullopt;
    m.appearance = r.Get<std::uint8_t>();
    m.ticket = r.GetString(128);
    m.compatibility = r.Get<std::uint64_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Welcome& m)
{
    ByteWriter w = Begin(MessageType::Welcome);
    w.Put(m.playerId);
    w.Put(m.resumeToken);
    w.Put(m.tickRate);
    w.Put(m.worldHash);
    w.PutBool(m.resumed);
    w.Put(m.lastSequence);
    w.PutString(m.name);
    PutCharacter(w, m.state);
    w.Put(m.yaw);
    w.Put(static_cast<std::uint8_t>(m.role));
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Welcome& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Welcome, r)) return false;
    m.playerId = r.Get<std::uint32_t>();
    m.resumeToken = r.Get<std::uint64_t>();
    m.tickRate = r.Get<std::uint16_t>();
    m.worldHash = r.Get<std::uint64_t>();
    m.resumed = r.GetBool();
    m.lastSequence = r.Get<std::uint32_t>();
    m.name = r.GetString(kMaxNameBytes);
    const bool finite = GetCharacter(r, m.state);
    m.yaw = r.Get<float>();
    const bool validRole = GetRole(r, m.role);
    return finite && validRole && Finish(r);
}

std::vector<std::uint8_t> Encode(const Reject& m)
{
    ByteWriter w = Begin(MessageType::Reject);
    w.Put(m.reason);
    w.PutString(m.message);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Reject& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Reject, r)) return false;
    m.reason = r.Get<RejectReason>();
    m.message = r.GetString(kMaxReasonLength);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Goodbye& m)
{
    ByteWriter w = Begin(MessageType::Goodbye);
    w.PutString(m.reason);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Goodbye& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Goodbye, r)) return false;
    m.reason = r.GetString(kMaxReasonLength);
    return Finish(r);
}

} // namespace mv::net
