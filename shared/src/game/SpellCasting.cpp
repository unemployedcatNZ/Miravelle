#include "CombatRolls.h"

#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/StoryPhases.h"

#include <algorithm>
#include <cmath>
#include <format>

// What happens when a class's skill is cast: whom it reaches, and what it does to them.
namespace mv::game {

namespace {

// The caster, and everyone near enough to hear a song or stand in the light (who shares their part of the story).
template <typename F>
void ForFriends(CreatureWorld::Combatant& caster, std::span<CreatureWorld::Combatant> players, float radius, F each)
{
    for (CreatureWorld::Combatant& p : players) {
        if (p.died || glm::distance(p.position, caster.position) > radius) continue;
        if (&p != &caster && !SamePhase(*caster.character, caster.position, *p.character, p.position)) continue;
        each(p);
    }
}

} // namespace

int Rallied(const Fighter& f, int damage)
{
    return f.rallyLeft > 0.0f ? damage + f.rallyBonus : damage;
}

void CreatureWorld::CastQueued(Combatant& p, std::span<Combatant> players, std::mt19937& random, Events& world)
{
    Fighter& f = *p.fighter;
    const Spell spell = f.queued;
    f.queued = Spell::None;
    const SpellDef& def = GetSpell(spell);
    const glm::ivec2 amount = SpellAmount(*p.character, def);
    if (spell == Spell::None || f.globalCooldown > 0.0f || f.cooldowns[static_cast<int>(spell)] > 0.0f || f.mana < def.mana) return;
    const auto warn = [&](std::string text) { p.own.push_back({.type = EventType::Message, .text = std::move(text), .warning = true}); };
    const auto spend = [&](std::uint32_t at) {
        f.mana -= def.mana;
        f.globalCooldown = kGlobalCooldown;
        f.cooldowns[static_cast<int>(spell)] = def.cooldown;
        world.push_back({.type = EventType::SpellCast, .count = static_cast<std::int32_t>(spell), .position = p.position, .entity = at});
    };
    const auto strike = [&](Creature& c) {
        const CreatureDef* kind = GetContent().FindCreature(c.kind);
        if (!kind) return;
        f.sinceCombat = 0.0f;
        if (def.hold > 0.0f) c.held = std::max(c.held, def.hold);
        Hurt(c, *kind, Rallied(f, Roll(amount, random)), p, players, random, world, {}, true);
    };

    switch (def.effect) {
    case SpellEffect::Strike: {
        Creature* c = FindMutable(f.queuedTarget);
        if (!c || !CanAttack(*p.character, *c)) return;
        if (glm::distance(p.position, c->position) > def.range) return warn("Your target is too far away.");
        spend(c->id);
        if (f.target == 0) f.target = c->id; // you're in the fight now
        strike(*c);
        return;
    }
    case SpellEffect::Sweep: {
        // Only those already in a fight (with you, or a friend), and whatever you're attacking: it never wakes a whole camp.
        std::vector<Creature*> near;
        for (Creature& c : m_creatures) {
            if (!CanAttack(*p.character, c) || glm::distance(p.position, c.position) > def.radius) continue;
            if (c.state == Creature::State::Fight || c.id == f.target) near.push_back(&c);
        }
        if (near.empty()) return warn(std::string("There's nobody fighting close enough for ") + def.name + ".");
        spend(0);
        for (Creature* c : near) strike(*c);
        return;
    }
    case SpellEffect::Raise: {
        // One at a time: an old one crumbles as the new one rises.
        std::erase_if(m_creatures, [&](const Creature& m) { return m.owner == p.id; });
        Creature m;
        m.id = m_nextId++;
        m.kind = kMinionKind;
        m.spawn = static_cast<std::size_t>(-1);
        m.owner = p.id;
        m.lifeLeft = kRiseSeconds;
        m.position = m.goal = p.position + glm::vec2(1.2f, -0.6f);
        m.state = Creature::State::Wander;
        const CreatureDef* mdef = GetContent().FindCreature(kMinionKind);
        m.health = mdef ? mdef->health : 1;
        spend(m.id);
        m_creatures.push_back(std::move(m));
        p.own.push_back({.type = EventType::Message, .text = "A skeleton claws its way out of the ground to serve you."});
        return;
    }
    case SpellEffect::Ward:
        spend(0);
        f.ward = Roll(amount, random);
        f.wardLeft = def.seconds;
        p.own.push_back({.type = EventType::Message, .text = std::format("{} will soak up {} damage.", def.name, f.ward)});
        return;
    case SpellEffect::Mend: {
        bool hurt = false;
        ForFriends(p, players, def.radius, [&](Combatant& friendly) { hurt = hurt || friendly.fighter->health < friendly.fighter->maxHealth; });
        if (!hurt) return warn("Nobody here needs healing.");
        spend(0);
        ForFriends(p, players, def.radius, [&](Combatant& friendly) {
            const int mended = std::min(Roll(amount, random), friendly.fighter->maxHealth - friendly.fighter->health);
            if (mended <= 0) return;
            friendly.fighter->health += mended;
            friendly.own.push_back({.type = EventType::Message, .text = std::format("{} gives you back {} health.", def.name, mended)});
        });
        return;
    }
    case SpellEffect::Rally: {
        const int bonus = Roll(amount, random);
        spend(0);
        ForFriends(p, players, def.radius, [&](Combatant& friendly) {
            Fighter& lifted = *friendly.fighter;
            if (lifted.rallyLeft > 0.0f && lifted.rallyBonus > bonus) return; // a better song is still ringing in their ears
            lifted.rallyBonus = bonus;
            lifted.rallyLeft = def.seconds;
            friendly.own.push_back({.type = EventType::Message, .text = std::format("{} lifts you: every hit does {} more damage.", def.name, bonus)});
        });
        return;
    }
    }
}

} // namespace mv::game
