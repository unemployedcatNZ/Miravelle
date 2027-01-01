#include "miravelle/shared/net/protocol/Combat.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

namespace mv::net {

namespace {

constexpr std::size_t kMaxCooldowns = 32;
constexpr std::size_t kMaxCreatures = 500;

} // namespace

std::vector<std::uint8_t> Encode(const OpenLoot& m)
{
    return EncodeScalar(MessageType::OpenLoot, m.creature);
}

bool Decode(std::span<const std::uint8_t> data, OpenLoot& m)
{
    return DecodeScalar(data, MessageType::OpenLoot, m.creature);
}

std::vector<std::uint8_t> Encode(const LootContents& m)
{
    ByteWriter w = Begin(MessageType::LootContents);
    w.Put(m.creature);
    const auto count = PutCount<std::uint8_t, 32>(w, m.items.size());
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

std::vector<std::uint8_t> Encode(const Attack& m)
{
    return EncodeScalar(MessageType::Attack, m.creature);
}

bool Decode(std::span<const std::uint8_t> data, Attack& m)
{
    return DecodeScalar(data, MessageType::Attack, m.creature);
}

std::vector<std::uint8_t> Encode(const StopAttack&)
{
    return Begin(MessageType::StopAttack).Take();
}

bool Decode(std::span<const std::uint8_t> data, StopAttack&)
{
    return DecodeEmpty(data, MessageType::StopAttack);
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
    const auto spells = PutCount<std::uint8_t, kMaxCooldowns>(w, m.cooldowns.size());
    for (std::size_t i = 0; i < spells; ++i) w.Put(m.cooldowns[i]);
    w.Put(m.ward);
    w.Put(m.wardLeft);
    w.Put(m.rallyLeft);
    const auto count = PutCount<std::uint16_t, kMaxCreatures>(w, m.creatures.size());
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
    if (spells > kMaxCooldowns) return false;
    m.cooldowns.resize(spells);
    for (float& cd : m.cooldowns) cd = r.Get<float>();
    m.ward = r.Get<std::int32_t>();
    m.wardLeft = r.Get<float>();
    m.rallyLeft = r.Get<float>();
    const auto count = r.Get<std::uint16_t>();
    if (count > kMaxCreatures) return false;
    m.creatures.resize(count);
    for (CreatureState& c : m.creatures) {
        c.id = r.Get<std::uint32_t>();
        c.kind = r.GetString(64);
        c.position = r.GetVec2();
        c.yaw = r.Get<float>();
        c.health = r.Get<std::int32_t>();
        c.flags = r.Get<std::uint16_t>();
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
    m.ward = fighter.ward;
    m.wardLeft = fighter.wardLeft;
    m.rallyLeft = fighter.rallyLeft;
    for (const game::Creature& c : world.All()) {
        if (!world.CanSee(who, c)) continue;
        CreatureState s;
        s.id = c.id;
        s.kind = c.kind;
        s.position = c.position;
        s.yaw = c.yaw;
        s.health = c.health;
        s.flags = static_cast<std::uint16_t>((c.moving ? kCreatureMoving : 0) | (c.rooting ? kCreatureRooting : 0) |
                                            (c.attacking ? kCreatureAttacking : 0) |
                                            (c.state == game::Creature::State::Dead ? kCreatureDead : 0) |
                                            (game::CreatureWorld::CanLoot(id, c) ? kCreatureLootable : 0) |
                                            (c.state == game::Creature::State::Fight || c.state == game::Creature::State::Flee ? kCreatureFighting : 0) |
                                            (c.owner != 0 ? kCreatureMinion : 0) | (c.owner != 0 && c.owner == id ? kCreatureYours : 0) |
                                            (c.held > 0.0f ? kCreatureHeld : 0));
        m.creatures.push_back(std::move(s));
    }
    return m;
}

} // namespace mv::net
