#include "miravelle/shared/net/protocol/Movement.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mv::net {

namespace {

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

// Other characters, sent many times a second to everyone nearby, so packed small: the yaw in two bytes, speed in one,
// and grounded and the current action sharing a byte of flags (bit 0 grounded, the rest the action).
void PutEntity(ByteWriter& w, const EntityState& e)
{
    w.Put(e.id);
    w.PutVec3(e.position);
    w.Put(PackYaw(e.yaw));
    w.Put(static_cast<std::uint8_t>(std::clamp(std::lround(e.speed * 20.0f), 0L, 255L)));
    w.Put(static_cast<std::uint8_t>((e.grounded ? 1 : 0) | (static_cast<std::uint8_t>(e.action) << 1)));
    w.Put(e.gear);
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
    e.gear = r.Get<game::PackedGear>();
    return Finite(e.position);
}

} // namespace

std::vector<std::uint8_t> Encode(const Input& m)
{
    ByteWriter w = Begin(MessageType::Input);
    // The sender keeps to the same limit the receiver enforces, so an honest message is never refused for its size.
    const auto count = PutCount<std::uint8_t, kMaxCommandsPerInput>(w, m.commands.size());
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
    const auto count = PutCount<std::uint8_t, kMaxEntitiesPerSnapshot>(w, m.entities.size());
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
    w.Put(static_cast<std::uint8_t>(m.role));
    PutEntity(w, m.state);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, EntityEnter& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::EntityEnter, r)) return false;
    m.name = r.GetString(kMaxNameBytes);
    m.appearance = r.Get<std::uint8_t>();
    const bool validRole = GetRole(r, m.role);
    return validRole && GetEntity(r, m.state) && Finish(r);
}

std::vector<std::uint8_t> Encode(const EntityLeave& m)
{
    return EncodeScalar(MessageType::EntityLeave, m.id);
}

bool Decode(std::span<const std::uint8_t> data, EntityLeave& m)
{
    return DecodeScalar(data, MessageType::EntityLeave, m.id);
}

} // namespace mv::net
