#include "miravelle/shared/net/Protocol.h"

#include <algorithm>
#include <cmath>
#include <numbers>

// The wire format of every message between the game, the login server and the world server.
//
// A message is its MessageType in one byte, then its fields in a fixed order, little-endian (ByteWriter/ByteReader).
// Strings and lists carry their length first. Each message has an Encode and a Decode; they must write and read the
// same fields in the same order, and any change to that order means a new kProtocolVersion, so old games are told
// to update instead of misreading.
//
// Decode is written for input from someone who may be lying: a modified client, or anyone who can reach the server.
// So every string has a length limit, every list a count limit checked *before* anything is allocated (a message
// claiming a billion entries is refused, not obeyed), floats must be finite, and a message must be read exactly to
// its end (Finish): too short or with bytes left over, it's rejected whole. A Decode that returns false leaves the
// message unused.
namespace mv::net {

namespace {

constexpr std::size_t kMaxVersionLength = 32;
constexpr std::size_t kMaxReasonLength = 512;

// Starts a message: its type byte first.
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

// A message decoded well only if nothing ran past the end and nothing was left over.
bool Finish(const ByteReader& r) { return r.Ok() && r.AtEnd(); }

// NaN or infinity in a position would spread through the simulation (and collision would never stop it), so they're
// refused at the door.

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
    e.gear = r.Get<std::uint8_t>();
    return Finite(e.position);
}

} // namespace

// What kind of message this is, without decoding it, so the receiver can pick the right Decode. A type byte outside the
// known range (from a newer game, or garbage) gives nothing.
std::optional<MessageType> PeekType(std::span<const std::uint8_t> data)
{
    if (data.empty() || data[0] < static_cast<std::uint8_t>(MessageType::Hello) || data[0] > static_cast<std::uint8_t>(MessageType::Last)) {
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
    m.name = r.GetString(kMaxNameLength * 4); // UTF-8; trimmed to kMaxNameLength characters by the server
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
    m.name = r.GetString(kMaxNameLength * 4);
    const bool finite = GetCharacter(r, m.state);
    m.yaw = r.Get<float>();
    const auto role = r.Get<std::uint8_t>();
    m.role = static_cast<game::Role>(role);
    return finite && role <= game::kHighestRole && Finish(r);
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
    // The sender keeps to the same limit the receiver enforces, so an honest message is never refused for its size.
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
    w.Put(static_cast<std::uint8_t>(m.role));
    PutEntity(w, m.state);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, EntityEnter& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::EntityEnter, r)) return false;
    m.name = r.GetString(kMaxNameLength * 4);
    m.appearance = r.Get<std::uint8_t>();
    const auto role = r.Get<std::uint8_t>();
    m.role = static_cast<game::Role>(role);
    return role <= game::kHighestRole && GetEntity(r, m.state) && Finish(r);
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

// ---- Login messages ----

std::vector<std::uint8_t> Encode(const AccountRequest& m)
{
    ByteWriter w = Begin(MessageType::AccountRequest);
    w.Put(m.protocolVersion);
    w.PutBool(m.createAccount);
    w.PutString(m.email);
    w.PutString(m.password);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, AccountRequest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::AccountRequest, r)) return false;
    m.protocolVersion = r.Get<std::uint32_t>();
    if (m.protocolVersion != kProtocolVersion) return r.Ok(); // the rest may be laid out differently
    m.createAccount = r.GetBool();
    m.email = r.GetString(game::kMaxEmailLength);
    m.password = r.GetString(game::kMaxPasswordLength);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const CharacterList& m)
{
    ByteWriter w = Begin(MessageType::CharacterList);
    // Keep ordinary refusals (including version mismatches) readable by older clients.
    w.Put<std::uint8_t>((m.ok ? 1 : 0) | (m.refreshFailed ? 2 : 0));
    w.PutString(m.message);
    w.Put(static_cast<std::uint8_t>(std::min<std::size_t>(m.characters.size(), 32)));
    for (std::size_t i = 0; i < std::min<std::size_t>(m.characters.size(), 32); ++i) {
        const CharacterInfo& c = m.characters[i];
        w.Put(c.id);
        w.PutString(c.name);
        w.Put(c.appearance);
        w.Put(c.level);
        w.Put(c.gear);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, CharacterList& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::CharacterList, r)) return false;
    const auto flags = r.Get<std::uint8_t>();
    if (flags > 3) return false;
    m.ok = (flags & 1) != 0;
    m.refreshFailed = (flags & 2) != 0;
    m.message = r.GetString(kMaxReasonLength);
    const auto count = r.Get<std::uint8_t>();
    if (count > 32 || (m.refreshFailed && count != 0)) return false;
    m.characters.resize(count);
    for (CharacterInfo& c : m.characters) {
        c.id = r.Get<std::int64_t>();
        c.name = r.GetString(kMaxNameLength * 4);
        c.appearance = r.Get<std::uint8_t>();
        c.level = r.Get<std::uint16_t>();
        c.gear = r.Get<std::uint8_t>();
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const CreateCharacterRequest& m)
{
    ByteWriter w = Begin(MessageType::CreateCharacter);
    w.PutString(m.name);
    w.Put(m.appearance);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, CreateCharacterRequest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::CreateCharacter, r)) return false;
    m.name = r.GetString(kMaxNameLength * 4);
    m.appearance = r.Get<std::uint8_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const DeleteCharacterRequest& m)
{
    ByteWriter w = Begin(MessageType::DeleteCharacter);
    w.Put(m.id);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, DeleteCharacterRequest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::DeleteCharacter, r)) return false;
    m.id = r.Get<std::int64_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const PlayRequest& m)
{
    ByteWriter w = Begin(MessageType::PlayRequest);
    w.Put(m.id);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, PlayRequest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::PlayRequest, r)) return false;
    m.id = r.Get<std::int64_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const ListCharactersRequest&) { return Begin(MessageType::ListCharacters).Take(); }

bool Decode(std::span<const std::uint8_t> data, ListCharactersRequest&)
{
    ByteReader r(data);
    return Open(data, MessageType::ListCharacters, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const PlayTicket& m)
{
    ByteWriter w = Begin(MessageType::PlayTicket);
    w.PutString(m.ticket);
    w.PutString(m.host);
    w.Put(m.port);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, PlayTicket& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::PlayTicket, r)) return false;
    m.ticket = r.GetString(128);
    m.host = r.GetString(255);
    m.port = r.Get<std::uint16_t>();
    return Finish(r);
}

// ---- Equipment ----

std::vector<std::uint8_t> Encode(const EquipItem& m)
{
    ByteWriter w = Begin(MessageType::EquipItem);
    w.Put(m.bagSlot);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, EquipItem& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::EquipItem, r)) return false;
    m.bagSlot = r.Get<std::uint8_t>();
    return Finish(r) && m.bagSlot < Inventory::kSlots;
}

std::vector<std::uint8_t> Encode(const DropItem& m)
{
    ByteWriter w = Begin(MessageType::DropItem);
    w.Put(m.bagSlot);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, DropItem& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::DropItem, r)) return false;
    m.bagSlot = r.Get<std::uint8_t>();
    return Finish(r) && m.bagSlot < Inventory::kSlots;
}

std::vector<std::uint8_t> Encode(const EatItem& m)
{
    ByteWriter w = Begin(MessageType::EatItem);
    w.Put(m.bagSlot);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, EatItem& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::EatItem, r)) return false;
    m.bagSlot = r.Get<std::uint8_t>();
    return Finish(r) && m.bagSlot < Inventory::kSlots;
}

std::vector<std::uint8_t> Encode(const OpenLoot& m)
{
    ByteWriter w = Begin(MessageType::OpenLoot);
    w.Put(m.creature);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, OpenLoot& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::OpenLoot, r)) return false;
    m.creature = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const LootContents& m)
{
    ByteWriter w = Begin(MessageType::LootContents);
    w.Put(m.creature);
    const std::size_t count = std::min<std::size_t>(m.items.size(), 32);
    w.Put(static_cast<std::uint8_t>(count));
    for (std::size_t i = 0; i < count; ++i) {
        w.PutString(m.items[i].item);
        w.Put(static_cast<std::int32_t>(m.items[i].count));
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, LootContents& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::LootContents, r)) return false;
    m.creature = r.Get<std::uint32_t>();
    const auto count = r.Get<std::uint8_t>();
    m.items.clear();
    for (int i = 0; i < count && r.Ok(); ++i) {
        game::LootItem item;
        item.item = r.GetString(64);
        item.count = r.Get<std::int32_t>();
        if (item.count <= 0 || !FindItem(item.item)) return false;
        m.items.push_back(std::move(item));
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const TakeLoot& m)
{
    ByteWriter w = Begin(MessageType::TakeLoot);
    w.Put(m.creature);
    w.Put(m.index);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, TakeLoot& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::TakeLoot, r)) return false;
    m.creature = r.Get<std::uint32_t>();
    m.index = r.Get<std::int16_t>();
    return Finish(r) && m.index >= -1 && m.index < 32;
}

std::vector<std::uint8_t> Encode(const PickUpItem& m)
{
    ByteWriter w = Begin(MessageType::PickUpItem);
    w.Put(m.id);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, PickUpItem& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::PickUpItem, r)) return false;
    m.id = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const GroundState& m)
{
    ByteWriter w = Begin(MessageType::GroundState);
    w.Put(static_cast<std::uint16_t>(m.items.size()));
    for (const game::GroundItem& g : m.items) {
        w.Put(g.id);
        w.PutString(g.item);
        w.Put(static_cast<std::uint16_t>(g.count));
        w.PutVec3(g.position);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, GroundState& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::GroundState, r)) return false;
    const auto count = r.Get<std::uint16_t>();
    if (count > 200) return false;
    m.items.resize(count);
    for (game::GroundItem& g : m.items) {
        g.id = r.Get<std::uint32_t>();
        g.item = r.GetString(64);
        g.count = r.Get<std::uint16_t>();
        g.position = r.GetVec3();
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const TakeTool& m)
{
    ByteWriter w = Begin(MessageType::TakeTool);
    w.Put(static_cast<std::uint8_t>(m.kind));
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, TakeTool& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::TakeTool, r)) return false;
    const auto kind = r.Get<std::uint8_t>();
    m.kind = static_cast<ToolKind>(kind);
    return Finish(r) && kind < kToolKinds;
}

std::vector<std::uint8_t> Encode(const BankDeposit& m)
{
    ByteWriter w = Begin(MessageType::BankDeposit);
    w.Put(m.bagSlot);
    w.Put(m.count);
    w.Put(m.tab);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankDeposit& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankDeposit, r)) return false;
    m.bagSlot = r.Get<std::uint8_t>();
    m.count = r.Get<std::int32_t>();
    m.tab = r.Get<std::uint8_t>();
    return Finish(r) && m.bagSlot < Inventory::kSlots && m.tab < Bank::kTabs;
}

std::vector<std::uint8_t> Encode(const BankDepositAll& m)
{
    ByteWriter w = Begin(MessageType::BankDepositAll);
    w.Put(m.tab);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankDepositAll& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankDepositAll, r)) return false;
    m.tab = r.Get<std::uint8_t>();
    return Finish(r) && m.tab < Bank::kTabs;
}

std::vector<std::uint8_t> Encode(const BankWithdraw& m)
{
    ByteWriter w = Begin(MessageType::BankWithdraw);
    w.Put(m.slot);
    w.Put(m.count);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankWithdraw& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankWithdraw, r)) return false;
    m.slot = r.Get<std::uint16_t>();
    m.count = r.Get<std::int32_t>();
    return Finish(r) && m.slot < Bank::kSlots;
}

std::vector<std::uint8_t> Encode(const BankMove& m)
{
    ByteWriter w = Begin(MessageType::BankMove);
    w.Put(m.from);
    w.Put(m.to);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankMove& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankMove, r)) return false;
    m.from = r.Get<std::uint16_t>();
    m.to = r.Get<std::uint16_t>();
    return Finish(r) && m.from < Bank::kSlots && m.to < Bank::kSlots;
}

std::vector<std::uint8_t> Encode(const UnequipItem& m)
{
    ByteWriter w = Begin(MessageType::UnequipItem);
    w.Put(static_cast<std::uint8_t>(m.slot));
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, UnequipItem& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::UnequipItem, r)) return false;
    const auto slot = r.Get<std::uint8_t>();
    m.slot = static_cast<EquipSlot>(slot);
    return Finish(r) && slot < kEquipSlots;
}

std::vector<std::uint8_t> Encode(const UseGate& m)
{
    ByteWriter w = Begin(MessageType::UseGate);
    w.Put(m.gate);
    w.PutBool(m.open);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, UseGate& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::UseGate, r)) return false;
    m.gate = r.Get<std::uint8_t>();
    m.open = r.GetBool();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const GateStates& m)
{
    ByteWriter w = Begin(MessageType::GateStates);
    w.Put(static_cast<std::uint16_t>(m.open.size()));
    for (const std::uint32_t g : m.open) w.Put(g);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, GateStates& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::GateStates, r)) return false;
    const auto count = r.Get<std::uint16_t>();
    if (count > 1000) return false;
    m.open.resize(count);
    for (std::uint32_t& g : m.open) g = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Attack& m)
{
    ByteWriter w = Begin(MessageType::Attack);
    w.Put(m.creature);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Attack& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Attack, r)) return false;
    m.creature = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const StopAttack&)
{
    return Begin(MessageType::StopAttack).Take();
}

bool Decode(std::span<const std::uint8_t> data, StopAttack&)
{
    ByteReader r(data);
    return Open(data, MessageType::StopAttack, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const CastSpell& m)
{
    ByteWriter w = Begin(MessageType::CastSpell);
    w.Put(m.spell);
    w.Put(m.target);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, CastSpell& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::CastSpell, r)) return false;
    m.spell = r.Get<std::uint8_t>();
    m.target = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Creatures& m)
{
    ByteWriter w = Begin(MessageType::Creatures);
    w.Put(m.health);
    w.Put(m.maxHealth);
    w.Put(m.target);
    w.PutBool(m.swinging);
    w.Put(m.mana);
    w.Put(m.maxMana);
    w.Put(m.globalCooldown);
    const auto spells = static_cast<std::uint8_t>(std::min<std::size_t>(m.cooldowns.size(), 32));
    w.Put(spells);
    for (std::size_t i = 0; i < spells; ++i) w.Put(m.cooldowns[i]);
    const auto count = static_cast<std::uint16_t>(std::min<std::size_t>(m.creatures.size(), 500));
    w.Put(count);
    for (std::size_t i = 0; i < count; ++i) {
        const CreatureState& c = m.creatures[i];
        w.Put(c.id);
        w.PutString(c.kind);
        w.PutVec2(c.position);
        w.Put(c.yaw);
        w.Put(c.health);
        w.Put(c.flags);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Creatures& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Creatures, r)) return false;
    m.health = r.Get<std::int32_t>();
    m.maxHealth = r.Get<std::int32_t>();
    m.target = r.Get<std::uint32_t>();
    m.swinging = r.GetBool();
    m.mana = r.Get<std::int32_t>();
    m.maxMana = r.Get<std::int32_t>();
    m.globalCooldown = r.Get<float>();
    const auto spells = r.Get<std::uint8_t>();
    if (spells > 32) return false;
    m.cooldowns.resize(spells);
    for (float& cd : m.cooldowns) cd = r.Get<float>();
    const auto count = r.Get<std::uint16_t>();
    if (count > 500) return false;
    m.creatures.resize(count);
    for (CreatureState& c : m.creatures) {
        c.id = r.Get<std::uint32_t>();
        c.kind = r.GetString(64);
        c.position = r.GetVec2();
        c.yaw = r.Get<float>();
        c.health = r.Get<std::int32_t>();
        c.flags = r.Get<std::uint8_t>();
    }
    return Finish(r);
}

Creatures CreaturesFor(const game::CreatureWorld& world, const game::Fighter& fighter, const game::Character& who, std::uint32_t id)
{
    Creatures m;
    m.health = fighter.health;
    m.maxHealth = fighter.maxHealth;
    m.target = fighter.target;
    m.swinging = fighter.swinging;
    m.mana = fighter.mana;
    m.maxMana = fighter.maxMana;
    m.globalCooldown = fighter.globalCooldown;
    m.cooldowns.assign(std::begin(fighter.cooldowns), std::end(fighter.cooldowns));
    for (const game::Creature& c : world.All()) {
        if (!world.CanSee(who, c)) continue;
        CreatureState s;
        s.id = c.id;
        s.kind = c.kind;
        s.position = c.position;
        s.yaw = c.yaw;
        s.health = c.health;
        s.flags = static_cast<std::uint8_t>((c.moving ? kCreatureMoving : 0) | (c.rooting ? kCreatureRooting : 0) |
                                            (c.attacking ? kCreatureAttacking : 0) |
                                            (c.state == game::Creature::State::Dead ? kCreatureDead : 0) |
                                            (game::CreatureWorld::CanLoot(id, c) ? kCreatureLootable : 0) |
                                            (c.state == game::Creature::State::Fight || c.state == game::Creature::State::Flee ? kCreatureFighting : 0) |
                                            (c.owner != 0 ? kCreatureMinion : 0) | (c.owner != 0 && c.owner == id ? kCreatureYours : 0));
        m.creatures.push_back(std::move(s));
    }
    return m;
}

// ---- Gameplay messages ----

namespace {
constexpr std::size_t kMaxIdLength = 64;
constexpr std::size_t kMaxEvents = 255;
constexpr std::size_t kMaxDevEntries = 64;
}

std::vector<std::uint8_t> Encode(const Weather& m)
{
    ByteWriter w = Begin(MessageType::Weather);
    const auto& f = m.forecast;
    w.Put(m.serverTime);
    w.Put(f.kind);
    w.Put(f.start);
    w.Put(f.blend);
    w.Put(f.duration);
    w.Put(f.seed);
    w.PutBool(f.forced);
    for (const auto* s : {&f.from, &f.target}) {
        w.Put(s->cloud);
        w.Put(s->rain);
        w.Put(s->storm);
        w.Put(s->fog);
        w.PutVec2(s->wind);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Weather& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Weather, r)) return false;
    auto& f = m.forecast;
    m.serverTime = r.Get<double>();
    f.kind = r.Get<weather::Kind>();
    f.start = r.Get<double>();
    f.blend = r.Get<float>();
    f.duration = r.Get<float>();
    f.seed = r.Get<std::uint32_t>();
    const auto forced = r.Get<std::uint8_t>();
    f.forced = forced != 0;
    if (forced > 1 || f.kind >= weather::Kind::Count || !(0 <= f.start && f.start <= m.serverTime && m.serverTime <= 1e10) ||
        !(0 <= f.blend && f.blend <= 180 && 0 <= f.duration && f.duration <= 86400)) return false;
    for (auto* s : {&f.from, &f.target}) {
        for (auto* value : {&s->cloud, &s->rain, &s->storm, &s->fog}) {
            *value = r.Get<float>();
            if (!(*value >= 0 && *value <= 1)) return false;
        }
        s->wind = r.GetVec2();
        if (!(glm::length(s->wind) <= 5.0f)) return false;
    }
    return Finish(r);
}

// Chat text: up to kMaxChatLength code points, which is at most four bytes each.
constexpr std::size_t kMaxChatBytes = kMaxChatLength * 4;

std::vector<std::uint8_t> Encode(const ChatSay& m)
{
    ByteWriter w = Begin(MessageType::ChatSay);
    w.PutString(m.text);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ChatSay& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ChatSay, r)) return false;
    m.text = r.GetString(kMaxChatBytes);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const ChatLine& m)
{
    ByteWriter w = Begin(MessageType::ChatLine);
    w.Put(static_cast<std::uint8_t>(m.channel));
    w.PutString(m.from);
    w.PutString(m.text);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ChatLine& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ChatLine, r)) return false;
    const auto channel = r.Get<std::uint8_t>();
    m.channel = static_cast<ChatChannel>(channel);
    m.from = r.GetString(64);
    m.text = r.GetString(kMaxChatBytes);
    return Finish(r) && channel <= static_cast<std::uint8_t>(ChatChannel::System);
}

std::vector<std::uint8_t> Encode(const AbandonQuest& m)
{
    ByteWriter w = Begin(MessageType::AbandonQuest);
    w.PutString(m.quest);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, AbandonQuest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::AbandonQuest, r)) return false;
    m.quest = r.GetString(64);
    return Finish(r);
}

namespace {
constexpr std::size_t kMaxReportBytes = game::kMaxReportLength * 4;
} // namespace

std::vector<std::uint8_t> Encode(const OpenedReports&) { return Begin(MessageType::OpenedReports).Take(); }
bool Decode(std::span<const std::uint8_t> data, OpenedReports&)
{
    ByteReader r(data);
    return Open(data, MessageType::OpenedReports, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const SubmitReport& m)
{
    ByteWriter w = Begin(MessageType::SubmitReport);
    w.PutString(m.reported);
    w.Put(static_cast<std::uint8_t>(m.category));
    w.PutString(m.description);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, SubmitReport& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::SubmitReport, r)) return false;
    m.reported = r.GetString(64);
    const auto category = r.Get<std::uint8_t>();
    m.category = static_cast<game::ReportCategory>(category);
    m.description = r.GetString(kMaxReportBytes);
    return Finish(r) && category < game::kReportCategoryCount;
}

std::vector<std::uint8_t> Encode(const RequestReports&) { return Begin(MessageType::RequestReports).Take(); }
bool Decode(std::span<const std::uint8_t> data, RequestReports&)
{
    ByteReader r(data);
    return Open(data, MessageType::RequestReports, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const ReportList& m)
{
    ByteWriter w = Begin(MessageType::ReportList);
    const std::size_t count = std::min(m.reports.size(), kMaxReportsListed);
    w.Put(static_cast<std::uint16_t>(count));
    for (std::size_t i = 0; i < count; ++i) {
        const ReportEntry& e = m.reports[i];
        w.Put(e.id);
        w.PutString(e.reporter);
        w.PutString(e.reported);
        w.Put(static_cast<std::uint8_t>(e.category));
        w.Put(static_cast<std::uint8_t>(e.status));
        w.PutString(e.description);
        w.PutString(e.note);
        w.PutString(e.handledBy);
        w.PutString(e.created);
        w.PutString(e.updated);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ReportList& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ReportList, r)) return false;
    const auto count = r.Get<std::uint16_t>();
    if (count > kMaxReportsListed) return false;
    m.reports.resize(count);
    for (ReportEntry& e : m.reports) {
        e.id = r.Get<std::int64_t>();
        e.reporter = r.GetString(64);
        e.reported = r.GetString(64);
        const auto category = r.Get<std::uint8_t>();
        const auto status = r.Get<std::uint8_t>();
        if (category >= game::kReportCategoryCount || status >= game::kReportStatusCount) return false;
        e.category = static_cast<game::ReportCategory>(category);
        e.status = static_cast<game::ReportStatus>(status);
        e.description = r.GetString(kMaxReportBytes);
        e.note = r.GetString(kMaxReportBytes);
        e.handledBy = r.GetString(64);
        e.created = r.GetString(32);
        e.updated = r.GetString(32);
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const UpdateReport& m)
{
    ByteWriter w = Begin(MessageType::UpdateReport);
    w.Put(m.id);
    w.Put(static_cast<std::uint8_t>(m.status));
    w.PutString(m.note);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, UpdateReport& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::UpdateReport, r)) return false;
    m.id = r.Get<std::int64_t>();
    const auto status = r.Get<std::uint8_t>();
    m.status = static_cast<game::ReportStatus>(status);
    m.note = r.GetString(kMaxReportBytes);
    return Finish(r) && status < game::kReportStatusCount;
}

std::vector<std::uint8_t> Encode(const FinishTalk& m)
{
    ByteWriter w = Begin(MessageType::FinishTalk);
    w.PutString(m.npc);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, FinishTalk& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::FinishTalk, r)) return false;
    m.npc = r.GetString(kMaxIdLength);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const StartChop& m)
{
    ByteWriter w = Begin(MessageType::StartChop);
    w.Put(m.tree);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, StartChop& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::StartChop, r)) return false;
    m.tree = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const StopChop&) { return Begin(MessageType::StopChop).Take(); }

bool Decode(std::span<const std::uint8_t> data, StopChop&)
{
    ByteReader r(data);
    return Open(data, MessageType::StopChop, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const StartSmelt&) { return Begin(MessageType::StartSmelt).Take(); }
std::vector<std::uint8_t> Encode(const StopSmelt&) { return Begin(MessageType::StopSmelt).Take(); }

bool Decode(std::span<const std::uint8_t> data, StartSmelt&)
{
    ByteReader r(data);
    return Open(data, MessageType::StartSmelt, r) && Finish(r);
}

bool Decode(std::span<const std::uint8_t> data, StopSmelt&)
{
    ByteReader r(data);
    return Open(data, MessageType::StopSmelt, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const StartFish&) { return Begin(MessageType::StartFish).Take(); }
std::vector<std::uint8_t> Encode(const StopFish&) { return Begin(MessageType::StopFish).Take(); }

bool Decode(std::span<const std::uint8_t> data, StartFish&)
{
    ByteReader r(data);
    return Open(data, MessageType::StartFish, r) && Finish(r);
}

bool Decode(std::span<const std::uint8_t> data, StopFish&)
{
    ByteReader r(data);
    return Open(data, MessageType::StopFish, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const StartCook&) { return Begin(MessageType::StartCook).Take(); }
std::vector<std::uint8_t> Encode(const StopCook&) { return Begin(MessageType::StopCook).Take(); }

bool Decode(std::span<const std::uint8_t> data, StartCook&)
{
    ByteReader r(data);
    return Open(data, MessageType::StartCook, r) && Finish(r);
}

bool Decode(std::span<const std::uint8_t> data, StopCook&)
{
    ByteReader r(data);
    return Open(data, MessageType::StopCook, r) && Finish(r);
}

std::vector<std::uint8_t> Encode(const ExamineThing& m)
{
    ByteWriter w = Begin(MessageType::ExamineThing);
    w.PutString(m.id);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ExamineThing& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ExamineThing, r)) return false;
    m.id = r.GetString(64);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const DevSetupMessage& m)
{
    ByteWriter w = Begin(MessageType::DevSetup);
    w.Put(m.setup.xp);
    w.Put(static_cast<std::uint8_t>(std::min(m.setup.items.size(), kMaxDevEntries)));
    for (std::size_t i = 0; i < std::min(m.setup.items.size(), kMaxDevEntries); ++i) {
        w.PutString(m.setup.items[i].first);
        w.Put(static_cast<std::int32_t>(m.setup.items[i].second));
    }
    w.Put(static_cast<std::uint8_t>(std::min(m.setup.quests.size(), kMaxDevEntries)));
    for (std::size_t i = 0; i < std::min(m.setup.quests.size(), kMaxDevEntries); ++i) {
        w.PutString(m.setup.quests[i].first);
        w.Put(m.setup.quests[i].second);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, DevSetupMessage& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::DevSetup, r)) return false;
    m.setup.xp = r.Get<std::int64_t>();
    const auto items = r.Get<std::uint8_t>();
    if (items > kMaxDevEntries) return false;
    m.setup.items.clear();
    for (int i = 0; i < items && r.Ok(); ++i) {
        std::string id = r.GetString(kMaxIdLength);
        const auto count = r.Get<std::int32_t>();
        m.setup.items.emplace_back(std::move(id), std::clamp(count, 0, 1000000));
    }
    const auto quests = r.Get<std::uint8_t>();
    if (quests > kMaxDevEntries) return false;
    m.setup.quests.clear();
    for (int i = 0; i < quests && r.Ok(); ++i) {
        std::string id = r.GetString(kMaxIdLength);
        const auto stage = r.Get<QuestStage>();
        if (stage != QuestStage::NotStarted && stage != QuestStage::Active && stage != QuestStage::Complete) return false;
        m.setup.quests.emplace_back(std::move(id), stage);
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Progress& m)
{
    const game::Character& c = m.character;
    ByteWriter w = Begin(MessageType::Progress);
    w.Put(c.experience.Total());
    w.Put(c.coins);

    std::uint8_t used = 0;
    for (const Inventory::Slot& slot : c.bag.Slots()) used += slot.item.empty() ? 0 : 1;
    w.Put(used);
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const Inventory::Slot& slot = c.bag.Slots()[static_cast<std::size_t>(i)];
        if (slot.item.empty()) continue;
        w.Put(static_cast<std::uint8_t>(i));
        w.PutString(slot.item);
        w.Put(static_cast<std::int32_t>(slot.count));
    }

    std::uint8_t worn = 0;
    for (const std::string& item : c.gear.All()) worn += item.empty() ? 0 : 1;
    w.Put(worn);
    for (int i = 0; i < kEquipSlots; ++i) {
        const std::string& item = c.gear.All()[static_cast<std::size_t>(i)];
        if (item.empty()) continue;
        w.Put(static_cast<std::uint8_t>(i));
        w.PutString(item);
    }

    std::uint8_t tools = 0;
    for (const std::string& item : c.belt.All()) tools += item.empty() ? 0 : 1;
    w.Put(tools);
    for (int i = 0; i < kToolKinds; ++i) {
        const std::string& item = c.belt.All()[static_cast<std::size_t>(i)];
        if (item.empty()) continue;
        w.Put(static_cast<std::uint8_t>(i));
        w.PutString(item);
    }

    std::uint16_t banked = 0;
    for (int i = 0; i < Bank::kSlots; ++i) banked += c.bank.At(i).item.empty() ? 0 : 1;
    w.Put(banked);
    for (int i = 0; i < Bank::kSlots; ++i) {
        const Bank::Slot& slot = c.bank.At(i);
        if (slot.item.empty()) continue;
        w.Put(static_cast<std::uint16_t>(i));
        w.PutString(slot.item);
        w.Put(static_cast<std::int32_t>(slot.count));
    }

    w.Put(static_cast<std::uint8_t>(c.skills.All().size()));
    for (const Skill& skill : c.skills.All()) {
        w.PutString(skill.id);
        w.PutBool(skill.unlocked);
        w.Put(skill.xp.Total());
    }

    w.Put(static_cast<std::uint8_t>(c.quests.All().size()));
    for (const Quest& quest : c.quests.All()) {
        w.PutString(quest.id);
        w.Put(quest.stage);
        w.Put(quest.completedOrder);
        w.Put(static_cast<std::uint8_t>(quest.objectives.size()));
        for (const QuestObjective& o : quest.objectives) {
            w.PutString(o.id);
            w.PutBool(o.done);
            w.Put(static_cast<std::uint16_t>(std::clamp(o.progress, 0, 65535)));
        }
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Progress& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Progress, r)) return false;
    game::Character c = game::NewCharacter();
    const auto xp = r.Get<std::int64_t>();
    if (xp < 0) return false;
    c.experience = Experience(xp);
    c.coins = r.Get<std::int64_t>();
    if (c.coins < 0) return false;

    const auto used = r.Get<std::uint8_t>();
    for (int i = 0; i < used && r.Ok(); ++i) {
        const auto index = r.Get<std::uint8_t>();
        std::string item = r.GetString(kMaxIdLength);
        const auto count = r.Get<std::int32_t>();
        if (index >= Inventory::kSlots || count <= 0 || !FindItem(item)) return false;
        c.bag.SetSlot(index, {std::move(item), count});
    }

    const auto worn = r.Get<std::uint8_t>();
    for (int i = 0; i < worn && r.Ok(); ++i) {
        const auto slot = r.Get<std::uint8_t>();
        std::string item = r.GetString(kMaxIdLength);
        const ItemDef* def = FindItem(item);
        if (slot >= kEquipSlots || !def || static_cast<int>(def->slot) != slot) return false;
        c.gear.Set(static_cast<EquipSlot>(slot), std::move(item));
    }

    const auto tools = r.Get<std::uint8_t>();
    for (int i = 0; i < tools && r.Ok(); ++i) {
        const auto kind = r.Get<std::uint8_t>();
        std::string item = r.GetString(kMaxIdLength);
        const ItemDef* def = FindItem(item);
        if (kind >= kToolKinds || !def || static_cast<int>(def->tool) != kind) return false;
        c.belt.Set(static_cast<ToolKind>(kind), std::move(item));
    }

    const auto banked = r.Get<std::uint16_t>();
    if (banked > Bank::kSlots) return false;
    for (int i = 0; i < banked && r.Ok(); ++i) {
        const auto index = r.Get<std::uint16_t>();
        std::string item = r.GetString(kMaxIdLength);
        const auto count = r.Get<std::int32_t>();
        if (index >= Bank::kSlots || count <= 0 || !FindItem(item)) return false;
        c.bank.SetSlot(index, {std::move(item), count});
    }

    const auto skills = r.Get<std::uint8_t>();
    for (int i = 0; i < skills && r.Ok(); ++i) {
        const std::string id = r.GetString(kMaxIdLength);
        const bool unlocked = r.GetBool();
        const auto total = r.Get<std::int64_t>();
        Skill* skill = c.skills.Find(id);
        if (!skill || total < 0) return false;
        skill->unlocked = unlocked;
        skill->xp = Experience(total);
    }

    const auto quests = r.Get<std::uint8_t>();
    for (int i = 0; i < quests && r.Ok(); ++i) {
        const std::string id = r.GetString(kMaxIdLength);
        const auto stage = r.Get<QuestStage>();
        const auto completedOrder = r.Get<std::uint32_t>();
        const auto objectives = r.Get<std::uint8_t>();
        std::vector<bool> done;
        std::vector<int> progress;
        std::vector<std::string> ids;
        for (int o = 0; o < objectives; ++o) {
            ids.push_back(r.GetString(48));
            done.push_back(r.GetBool());
            progress.push_back(r.Get<std::uint16_t>());
        }
        if (stage != QuestStage::NotStarted && stage != QuestStage::Active && stage != QuestStage::Complete) return false;
        c.quests.Restore(id, stage, done, progress, completedOrder, ids); // a quest this side doesn't have (older content) is left out
    }
    if (!Finish(r)) return false;
    m.character = std::move(c);
    return true;
}

std::vector<std::uint8_t> Encode(const GameEvents& m)
{
    ByteWriter w = Begin(MessageType::GameEvents);
    const std::size_t count = std::min(m.events.size(), kMaxEvents);
    w.Put(static_cast<std::uint8_t>(count));
    for (std::size_t i = 0; i < count; ++i) {
        const game::Event& e = m.events[i];
        w.Put(e.type);
        w.PutString(e.id);
        w.PutString(e.text);
        w.Put(e.amount);
        w.Put(e.count);
        w.Put(e.tree);
        w.PutVec2(e.position);
        w.PutBool(e.warning);
        w.Put(e.entity);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, GameEvents& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::GameEvents, r)) return false;
    const auto count = r.Get<std::uint8_t>();
    m.events.resize(count);
    for (game::Event& e : m.events) {
        e.type = r.Get<game::EventType>();
        e.id = r.GetString(kMaxIdLength);
        e.text = r.GetString(kMaxReasonLength);
        e.amount = r.Get<std::int64_t>();
        e.count = r.Get<std::int32_t>();
        e.tree = r.Get<std::uint32_t>();
        e.position = r.GetVec2();
        e.warning = r.GetBool();
        e.entity = r.Get<std::uint32_t>();
        if (e.type < game::EventType::Message || e.type > game::EventType::SpellCast) return false;
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const TreeStates& m)
{
    ByteWriter w = Begin(MessageType::TreeStates);
    w.Put(static_cast<std::uint32_t>(m.felled.size()));
    for (const std::uint32_t t : m.felled) w.Put(t);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, TreeStates& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::TreeStates, r)) return false;
    const auto count = r.Get<std::uint32_t>();
    if (count > 100000) return false;
    m.felled.resize(count);
    for (std::uint32_t& t : m.felled) t = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const MarketPrices& m)
{
    ByteWriter w = Begin(MessageType::MarketPrices);
    w.Put(static_cast<std::uint32_t>(m.prices.size()));
    for (const auto& [item, price] : m.prices) {
        w.PutString(item);
        w.Put(price);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, MarketPrices& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::MarketPrices, r)) return false;
    const auto count = r.Get<std::uint32_t>();
    if (count > 100000) return false;
    m.prices.clear();
    for (std::uint32_t i = 0; i < count; ++i) {
        std::string item = r.GetString(64);
        const auto price = r.Get<std::int32_t>();
        m.prices[std::move(item)] = price;
    }
    return Finish(r);
}

} // namespace mv::net
