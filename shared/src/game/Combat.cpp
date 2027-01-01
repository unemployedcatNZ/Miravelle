#include "miravelle/shared/game/Combat.h"

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/CombatStats.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/CreatureSpawns.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/Spells.h"
#include "miravelle/shared/game/StoryPhases.h"

#include <algorithm>

namespace mv::game {

namespace {

constexpr float kPi = 3.14159265f;

} // namespace

void CreatureWorld::Populate(const std::vector<CreatureSpawn>& spawns, std::mt19937& random)
{
    m_spawns = spawns;
    m_creatures.clear();
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    for (std::size_t s = 0; s < m_spawns.size(); ++s) {
        const CreatureDef* def = GetContent().FindCreature(m_spawns[s].creature);
        for (int i = 0; i < m_spawns[s].count; ++i) {
            Creature c;
            c.id = m_nextId++;
            c.kind = m_spawns[s].creature;
            c.spawn = s;
            c.position = c.goal = RandomSpot(m_spawns[s], random);
            c.yaw = u(random) * 2.0f * kPi;
            c.health = def ? def->health : 1;
            c.wait = 0.5f + u(random) * 4.0f;
            m_creatures.push_back(c);
        }
    }
}

const Creature* CreatureWorld::Find(std::uint32_t id) const
{
    for (const Creature& c : m_creatures) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

bool CreatureWorld::CanSee(const Character& who, const Creature& c) const
{
    // Nothing is left alive on the burned island.
    if (WorldBurned(who) && !OnMainland(who)) return false;
    if (c.spawn >= m_spawns.size()) return true;
    const CreatureSpawn& spawn = m_spawns[c.spawn];
    if (!spawn.requiresQuest.empty() && who.quests.Stage(spawn.requiresQuest) != QuestStage::Complete) return false;
    if (spawn.duringQuest.empty()) return true;
    const Quest* quest = who.quests.Find(spawn.duringQuest);
    const QuestDef* def = GetContent().FindQuest(spawn.duringQuest);
    if (!quest || !def || quest->stage != QuestStage::Active) return false;
    // Killed it already: only its corpse is left to see.
    for (std::size_t i = 0; i < def->objectives.size() && i < quest->objectives.size(); ++i) {
        const ObjectiveDef& o = def->objectives[i];
        if (o.type == ObjectiveDef::Type::Kill && o.creature == c.kind && quest->objectives[i].done) return c.state == Creature::State::Dead;
        if (o.type == ObjectiveDef::Type::LoseTo && o.creature == c.kind && quest->objectives[i].done) return false; // the bout's over
    }
    return true;
}

Creature* CreatureWorld::FindMutable(std::uint32_t id) { return const_cast<Creature*>(Find(id)); }

bool CreatureWorld::CanAttack(const Character& who, const Creature& creature) const
{
    return creature.owner == 0 && creature.state != Creature::State::Dead && CanSee(who, creature);
}

bool CreatureWorld::StartAttack(const Character& who, Fighter& f, std::uint32_t creature, Events& own) const
{
    const Creature* c = Find(creature);
    if (!c || !CanAttack(who, *c)) {
        own.push_back({.type = EventType::Message, .text = "There's nothing there to fight.", .warning = true});
        return false;
    }
    if (f.target != creature) {
        f.target = creature;
        f.swing = kPlayerAttackSeconds * 0.6f; // the first blow comes quickly
    }
    return true;
}

void CreatureWorld::StopAttack(Fighter& f)
{
    f.target = 0;
    f.swinging = false;
}

bool CreatureWorld::Cast(const Character& who, Fighter& f, Spell spell, std::uint32_t target, Events& own) const
{
    const auto say = [&](std::string text) {
        own.push_back({.type = EventType::Message, .text = std::move(text), .warning = true});
        return false;
    };
    const std::vector<Spell> known = KnownSpells(who);
    if (std::find(known.begin(), known.end(), spell) == known.end()) return say("You haven't learned that.");
    const SpellDef& def = GetSpell(spell);
    if (f.globalCooldown > 0.0f || f.cooldowns[static_cast<int>(spell)] > 0.0f) return say(std::string(def.name) + " isn't ready yet.");
    if (f.mana < def.mana) return say("Not enough mana.");
    if (def.NeedsTarget()) {
        const Creature* c = Find(target);
        if (!c || !CanAttack(who, *c)) return say("You need a target for " + std::string(def.name) + ".");
    }
    f.queued = spell;
    f.queuedTarget = target;
    return true;
}

void CreatureWorld::Prepare(const Character& c, Fighter& f)
{
    const bool grown = c.experience.Level() > f.level || ClassOf(c) != f.kind;
    f.level = c.experience.Level();
    f.kind = ClassOf(c);
    const int mana = MaxMana(c);
    if (grown && mana > f.maxMana) f.mana += mana - f.maxMana;
    f.maxMana = mana;
    f.mana = std::clamp(f.mana, 0, mana);
    const int max = MaxHealth(c);
    if (f.maxHealth == 0) {
        f.health = max;
    } else if (grown && max > f.maxHealth) {
        f.health += max - f.maxHealth;
    }
    f.maxHealth = max;
    f.health = std::clamp(f.health, 0, max);
}

} // namespace mv::game
