#include "miravelle/shared/net/Protocol.h"

#include <cmath>
#include <numbers>

namespace mv::net {

namespace {

constexpr std::size_t kMaxVersionLength = 32;
constexpr std::size_t kMaxReasonLength = 512;

ByteWriter Begin(MessageType type)
{
    ByteWriter w;
    w.Put(type);
    return w;
}

// Checks the type byte and returns a reader positioned after it.
bool Open(std::span<const std::uint8_t> data, MessageType type, ByteReader& r)
{
    r = ByteReader(data);
    return r.Get<MessageType>() == type && r.Ok();
}

bool Finish(const ByteReader& r) { return r.Ok() && r.AtEnd(); }

bool Finite(const glm::vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

void PutCharacter(ByteWriter& w, const CharacterState& s)
{
    w.PutVec3(s.position);
    w.PutVec3(s.velocity);
    w.PutBool(s.grounded);
}

bool GetCharacter(ByteReader& r, CharacterState& s)
{
    s.position = r.GetVec3();
    s.velocity = r.GetVec3();
    s.grounded = r.GetBool();
    return Finite(s.position) && Finite(s.velocity);
}

// Yaw as 16 bits (about 0.005 degrees), speed in twentieths of a m/s.
std::uint16_t PackYaw(float yaw)
{
    constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;
    float turns = std::fmod(yaw, kTwoPi) / kTwoPi;
    if (!std::isfinite(turns)) turns = 0.0f;
    if (turns < 0.0f) turns += 1.0f;
    return static_cast<std::uint16_t>(std::lround(turns * 65536.0f) & 0xFFFF);
}

float UnpackYaw(std::uint16_t packed) { return static_cast<float>(packed) / 65536.0f * 2.0f * std::numbers::pi_v<float>; }

void PutEntity(ByteWriter& w, const EntityState& e)
{
    w.Put(e.id);
    w.PutVec3(e.position);
    w.Put(PackYaw(e.yaw));
    w.Put(static_cast<std::uint8_t>(std::clamp(std::lround(e.speed * 20.0f), 0L, 255L)));
    w.Put(static_cast<std::uint8_t>((e.grounded ? 1 : 0) | (static_cast<std::uint8_t>(e.action) << 1)));
}

bool GetEntity(ByteReader& r, EntityState& e)
{
    e.id = r.Get<std::uint32_t>();
    e.position = r.GetVec3();
    e.yaw = UnpackYaw(r.Get<std::uint16_t>());
    e.speed = static_cast<float>(r.Get<std::uint8_t>()) / 20.0f;
    const auto flags = r.Get<std::uint8_t>();
    e.grounded = (flags & 1) != 0;
    e.action = static_cast<Action>(flags >> 1);
    return Finite(e.position);
}

} // namespace

std::optional<MessageType> PeekType(std::span<const std::uint8_t> data)
{
    if (data.empty() || data[0] < static_cast<std::uint8_t>(MessageType::Hello) || data[0] > static_cast<std::uint8_t>(MessageType::Goodbye)) {
        return std::nullopt;
    }
    return static_cast<MessageType>(data[0]);
}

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
    m.name = r.GetString(kMaxNameLength * 4); // UTF-8; trimmed to kMaxNameLength characters by the server
    m.resumeToken = r.Get<std::uint64_t>();
    const bool hasSpawn = r.GetBool();
    const glm::vec2 spawn = r.GetVec2();
    m.spawn = hasSpawn && std::isfinite(spawn.x) && std::isfinite(spawn.y) ? std::optional(spawn) : std::nullopt;
    m.appearance = r.Get<std::uint8_t>();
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
    m.name = r.GetString(kMaxNameLength * 4);
    const bool finite = GetCharacter(r, m.state);
    m.yaw = r.Get<float>();
    return finite && Finish(r);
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

std::vector<std::uint8_t> Encode(const Input& m)
{
    ByteWriter w = Begin(MessageType::Input);
    const std::size_t count = std::min(m.commands.size(), kMaxCommandsPerInput);
    w.Put(static_cast<std::uint8_t>(count));
    for (std::size_t i = m.commands.size() - count; i < m.commands.size(); ++i) {
        const MoveCommand& c = m.commands[i];
        w.Put(c.sequence);
        w.Put(c.deltaSeconds);
        w.PutVec2(c.direction);
        w.Put(c.speed);
        w.PutBool(c.jump);
        w.Put(PackYaw(c.yaw));
        w.Put(c.action);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Input& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Input, r)) return false;
    const auto count = r.Get<std::uint8_t>();
    if (count > kMaxCommandsPerInput) return false;
    m.commands.resize(count);
    for (MoveCommand& c : m.commands) {
        c.sequence = r.Get<std::uint32_t>();
        c.deltaSeconds = r.Get<float>();
        c.direction = r.GetVec2();
        c.speed = r.Get<float>();
        c.jump = r.GetBool();
        c.yaw = UnpackYaw(r.Get<std::uint16_t>());
        c.action = r.Get<Action>();
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const PlayerState& m)
{
    ByteWriter w = Begin(MessageType::PlayerState);
    w.Put(m.serverTick);
    w.Put(m.lastSequence);
    PutCharacter(w, m.state);
    w.PutBool(m.respawned);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, PlayerState& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::PlayerState, r)) return false;
    m.serverTick = r.Get<std::uint32_t>();
    m.lastSequence = r.Get<std::uint32_t>();
    const bool finite = GetCharacter(r, m.state);
    m.respawned = r.GetBool();
    return finite && Finish(r);
}

std::vector<std::uint8_t> Encode(const Snapshot& m)
{
    ByteWriter w = Begin(MessageType::Snapshot);
    w.Put(m.serverTick);
    const std::size_t count = std::min(m.entities.size(), kMaxEntitiesPerSnapshot);
    w.Put(static_cast<std::uint8_t>(count));
    for (std::size_t i = 0; i < count; ++i) {
        PutEntity(w, m.entities[i]);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Snapshot& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Snapshot, r)) return false;
    m.serverTick = r.Get<std::uint32_t>();
    const auto count = r.Get<std::uint8_t>();
    if (count > kMaxEntitiesPerSnapshot) return false;
    m.entities.resize(count);
    for (EntityState& e : m.entities) {
        if (!GetEntity(r, e)) return false;
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const EntityEnter& m)
{
    ByteWriter w = Begin(MessageType::EntityEnter);
    w.PutString(m.name);
    w.Put(m.appearance);
    PutEntity(w, m.state);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, EntityEnter& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::EntityEnter, r)) return false;
    m.name = r.GetString(kMaxNameLength * 4);
    m.appearance = r.Get<std::uint8_t>();
    return GetEntity(r, m.state) && Finish(r);
}

std::vector<std::uint8_t> Encode(const EntityLeave& m)
{
    ByteWriter w = Begin(MessageType::EntityLeave);
    w.Put(m.id);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, EntityLeave& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::EntityLeave, r)) return false;
    m.id = r.Get<std::uint32_t>();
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
