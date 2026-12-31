#include "miravelle/shared/game/Combat.h"

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/CombatStats.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/CreatureSpawns.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/QuestProgress.h"
#include "miravelle/shared/game/Spells.h"

#include <algorithm>
#include <cmath>

// Each step of the fight: creatures wandering, chasing, striking, being struck and dying.
namespace mv::game {

namespace {

constexpr float kPi = 3.14159265f;

float AngleDelta(float from, float to)
{
    float d = std::fmod(to - from + kPi, 2.0f * kPi);
    if (d < 0.0f) d += 2.0f * kPi;
    return d - kPi;
}

int Roll(glm::ivec2 range, std::mt19937& random)
{
    return std::uniform_int_distribution<int>(range.x, std::max(range.x, range.y))(random);
}

} // namespace

glm::vec2 CreatureWorld::RandomSpot(const CreatureSpawn& spawn, std::mt19937& random) const
{
    std::uniform_real_distribution<float> x(-spawn.halfSize.x, spawn.halfSize.x), z(-spawn.halfSize.y, spawn.halfSize.y);
    const float right = x(random);
    return spawn.At({right, z(random)});
}

bool CreatureWorld::Walk(Creature& c, glm::vec2 to, float speed, const CreatureSpawn& spawn, float dt)
{
    const glm::vec2 d = to - c.position;
    if (glm::length(d) < 0.05f) return false;
    const float want = std::atan2(d.x, d.y);
    c.yaw += AngleDelta(c.yaw, want) * std::min(1.0f, dt * (speed > 1.5f ? 8.0f : 3.0f));
    // Only set off once roughly facing the way, so it turns on the spot like an animal does.
    if (std::abs(AngleDelta(c.yaw, want)) > 0.6f) return false;
    const float step = std::min(glm::length(d), speed * dt);
    const glm::vec2 next = spawn.Nearest(c.position + glm::vec2(std::sin(c.yaw), std::cos(c.yaw)) * step, true);
    const bool moved = glm::distance(next, c.position) > 1e-4f;
    c.position = next;
    return moved;
}

void CreatureWorld::Wander(Creature& c, const CreatureDef& def, const CreatureSpawn& spawn, float dt, std::mt19937& random)
{
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    if (c.wait > 0.0f) {
        c.wait -= dt;
        if (c.wait <= 0.0f) {
            c.goal = RandomSpot(spawn, random);
            c.rooting = false;
        }
        return;
    }
    if (glm::distance(c.position, c.goal) < 0.15f) {
        // Arrived: stand a while, often with the nose in the mud.
        c.wait = 1.5f + u(random) * 5.0f;
        c.rooting = u(random) < 0.6f;
        return;
    }
    // Don't walk through each other: pick somewhere else if another is in the way.
    for (const Creature& o : m_creatures) {
        if (&o != &c && o.state != Creature::State::Dead && glm::distance(c.position, o.position) < 0.9f &&
            glm::distance(c.goal, o.position) < glm::distance(c.goal, c.position)) {
            c.goal = RandomSpot(spawn, random);
            return;
        }
    }
    c.moving = Walk(c, c.goal, def.walkSpeed, spawn, dt);
}

void CreatureWorld::Kill(Creature& c, const CreatureDef& def, Combatant& killer, std::span<Combatant> players, std::mt19937& random, Events& world)
{
    c.state = Creature::State::Dead;
    c.deadFor = 0.0f;
    c.health = 0;
    c.foe = 0;
    c.moving = c.attacking = false;
    world.push_back({.type = EventType::CreatureDied, .text = def.name, .position = c.position, .entity = c.id});

    Character& ch = *killer.character;
    Events& own = killer.own;
    if (!def.deathWords.empty()) own.push_back({.type = EventType::CreatureSays, .text = def.deathWords, .position = c.position, .entity = c.id});
    own.push_back({.type = EventType::Message, .text = "You killed the " + def.name + "."});
    GainExperience(ch, def.xp, "Killed a " + def.name, own);
    // What it was carrying stays on the corpse, for the killer to loot (until it comes back).
    c.loot.clear();
    c.looter = killer.id;
    std::uniform_int_distribution<int> percent(1, 100);
    for (const LootDrop& drop : def.loot) {
        if (percent(random) <= drop.chance) {
            const int count = drop.countMax > drop.count ? std::uniform_int_distribution<int>(drop.count, drop.countMax)(random) : drop.count;
            c.loot.push_back({drop.item, count});
        }
    }
    CreditKill(ch, def.id, &own);
    UpdateObjectives(ch);
    for (Combatant& p : players) {
        if (p.fighter->target == c.id) StopAttack(*p.fighter);
    }
}

void CreatureWorld::Hurt(Creature& c, const CreatureDef& def, int damage, Combatant& by, std::span<Combatant> players, std::mt19937& random, Events& world,
    const std::string& source)
{
    c.health -= damage;
    world.push_back({.type = EventType::CreatureHit, .id = source, .amount = damage, .position = c.position, .entity = c.id});
    if (c.health <= 0) {
        Kill(c, def, by, players, random, world);
        return;
    }
    // It reacts: fights back, or runs.
    c.rooting = false;
    c.wait = 0.0f;
    if (def.temper == CreatureDef::Temper::Passive) {
        c.state = Creature::State::Flee;
        c.foe = by.id;
        c.deadFor = 0.0f; // reused: how long it has been running
    } else if (c.state != Creature::State::Fight || c.foe == 0) {
        c.state = Creature::State::Fight;
        c.foe = by.id;
        c.swing = 0.0f;
    }
}

void CreatureWorld::CastQueued(Combatant& p, std::span<Combatant> players, std::mt19937& random, Events& world)
{
    Fighter& f = *p.fighter;
    const Spell spell = f.queued;
    f.queued = Spell::None;
    const SpellDef& def = GetSpell(spell);
    if (spell == Spell::None || f.globalCooldown > 0.0f || f.cooldowns[static_cast<int>(spell)] > 0.0f || f.mana < def.mana) return;
    const auto spend = [&] {
        f.mana -= def.mana;
        f.globalCooldown = kGlobalCooldown;
        f.cooldowns[static_cast<int>(spell)] = def.cooldown;
    };

    if (spell == Spell::ShadowBlast) {
        Creature* c = FindMutable(f.queuedTarget);
        const CreatureDef* cdef = c ? GetContent().FindCreature(c->kind) : nullptr;
        if (!c || !cdef || !CanAttack(*p.character, *c)) return;
        if (glm::distance(p.position, c->position) > def.range) {
            p.own.push_back({.type = EventType::Message, .text = "Your target is too far away.", .warning = true});
            return;
        }
        spend();
        f.sinceCombat = 0.0f;
        if (f.target == 0) f.target = c->id; // you're in the fight now
        world.push_back({.type = EventType::SpellCast, .count = static_cast<std::int32_t>(spell), .position = p.position, .entity = c->id});
        Hurt(*c, *cdef, Roll(SpellDamage(*p.character), random), p, players, random, world);
        return;
    }
    if (spell == Spell::RaiseDead) {
        // One at a time: an old one crumbles as the new one rises.
        m_creatures.erase(std::remove_if(m_creatures.begin(), m_creatures.end(), [&](const Creature& m) { return m.owner == p.id; }), m_creatures.end());
        spend();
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
        m_creatures.push_back(m);
        world.push_back({.type = EventType::SpellCast, .count = static_cast<std::int32_t>(spell), .position = p.position, .entity = m.id});
        p.own.push_back({.type = EventType::Message, .text = "A skeleton claws its way out of the ground to serve you."});
    }
}

void CreatureWorld::UpdateMinion(Creature& m, float dt, std::span<Combatant> players, std::mt19937& random, Events& world)
{
    m.moving = m.attacking = false;
    m.lifeLeft -= dt;
    Combatant* owner = nullptr;
    for (Combatant& p : players) {
        if (p.id == m.owner && !p.died) owner = &p;
    }
    const CreatureDef* def = GetContent().FindCreature(m.kind);
    if (!owner || !def || m.lifeLeft <= 0.0f) {
        m.state = Creature::State::Dead; // crumbles away (removed after the update)
        return;
    }
    CreatureSpawn anywhere;
    anywhere.center = m.position;
    anywhere.halfSize = glm::vec2(1e6f);
    // Its owner's foe: what they're attacking, or failing that whatever is attacking them.
    Creature* foe = nullptr;
    if (Creature* t = FindMutable(owner->fighter->target); t && CanAttack(*owner->character, *t) &&
                                                          glm::distance(t->position, owner->position) < kGiveUpDistance) {
        foe = t;
    }
    for (Creature& c : m_creatures) {
        if (!foe && c.state == Creature::State::Fight && c.foe == owner->id && CanAttack(*owner->character, c)) foe = &c;
    }
    if (glm::distance(m.position, owner->position) > 40.0f) m.position = owner->position + glm::vec2(1.2f, -0.6f); // left behind: catches up
    if (!foe) {
        m.foe = 0;
        if (glm::distance(m.position, owner->position) > 3.0f) m.moving = Walk(m, owner->position, def->runSpeed, anywhere, dt);
        return;
    }
    m.foe = foe->id;
    const float distance = glm::distance(m.position, foe->position);
    if (distance > kMeleeReach * 0.8f) m.moving = Walk(m, foe->position, def->runSpeed, anywhere, dt);
    if (distance > kMeleeReach) {
        m.swing = std::min(m.swing + dt, def->attackSeconds * 0.5f);
        return;
    }
    const glm::vec2 d = foe->position - m.position;
    m.yaw += AngleDelta(m.yaw, std::atan2(d.x, d.y)) * std::min(1.0f, dt * 8.0f);
    m.attacking = true;
    m.swing += dt;
    if (m.swing < def->attackSeconds) return;
    m.swing -= def->attackSeconds;
    if (const CreatureDef* fdef = GetContent().FindCreature(foe->kind)) Hurt(*foe, *fdef, Roll({def->damageMin, def->damageMax}, random), *owner, players, random, world, m.kind);
}

void CreatureWorld::Update(float dt, std::span<Combatant> players, std::mt19937& random, Events& world)
{
    auto findPlayer = [&](std::uint32_t id) -> Combatant* {
        for (Combatant& p : players) {
            if (p.id == id && !p.died) return &p;
        }
        return nullptr;
    };

    // Characters: swinging at their targets, and getting their breath back.
    for (Combatant& p : players) {
        Fighter& f = *p.fighter;
        Prepare(*p.character, f);
        f.sinceCombat += dt;
        f.swinging = false;
        if (f.sinceCombat > kOutOfCombatSeconds && f.health < f.maxHealth) {
            // A full recovery takes about 20 seconds, whatever your level.
            f.regen += dt * static_cast<float>(f.maxHealth) / 20.0f;
            const int whole = static_cast<int>(f.regen);
            f.health = std::min(f.maxHealth, f.health + whole);
            f.regen -= static_cast<float>(whole);
        }
        // Mana comes back all the time: in full over half a minute, three times as fast out of a fight.
        if (f.mana < f.maxMana) {
            f.manaRegen += dt * static_cast<float>(f.maxMana) / (f.sinceCombat > kOutOfCombatSeconds ? 10.0f : 30.0f);
            const int whole = static_cast<int>(f.manaRegen);
            f.mana = std::min(f.maxMana, f.mana + whole);
            f.manaRegen -= static_cast<float>(whole);
        } else {
            f.manaRegen = 0.0f;
        }
        f.globalCooldown = std::max(0.0f, f.globalCooldown - dt);
        for (float& cd : f.cooldowns) cd = std::max(0.0f, cd - dt);
        if (f.queued != Spell::None) CastQueued(p, players, random, world);
        if (f.target == 0) continue;
        Creature* c = FindMutable(f.target);
        const CreatureDef* def = c ? GetContent().FindCreature(c->kind) : nullptr;
        if (!c || !def || !CanAttack(*p.character, *c)) {
            StopAttack(f);
            continue;
        }
        const float distance = glm::distance(p.position, c->position);
        if (distance > kGiveUpDistance) {
            StopAttack(f);
            p.own.push_back({.type = EventType::AttackStopped, .entity = c->id});
            continue;
        }
        if (distance > kMeleeReach) {
            f.swing = std::min(f.swing + dt, kPlayerAttackSeconds * 0.6f); // ready to strike as soon as you arrive
            continue;
        }
        f.swinging = true;
        f.swing += dt;
        if (f.swing < kPlayerAttackSeconds) continue;
        f.swing -= kPlayerAttackSeconds;
        f.sinceCombat = 0.0f;

        Hurt(*c, *def, Roll(PlayerDamage(*p.character), random), p, players, random, world);
        if (c->state == Creature::State::Fight && c->foe != p.id) { // you're the one hitting it
            c->foe = p.id;
            c->swing = 0.0f;
        }
    }

    // Raised minions, fighting for their owners.
    for (Creature& m : m_creatures) {
        if (m.owner != 0 && m.state != Creature::State::Dead) UpdateMinion(m, dt, players, random, world);
    }

    // Creatures.
    for (Creature& c : m_creatures) {
        const CreatureDef* def = GetContent().FindCreature(c.kind);
        if (!def || c.spawn >= m_spawns.size() || c.owner != 0) continue;
        const CreatureSpawn& spawn = m_spawns[c.spawn];
        c.moving = false;
        c.attacking = false;

        switch (c.state) {
        case Creature::State::Dead:
            c.deadFor += dt;
            if (c.deadFor >= def->respawnSeconds) {
                // A new one turns up somewhere in its patch.
                c.state = Creature::State::Wander;
                c.health = def->health;
                c.loot.clear(); // anything not looted goes with the old corpse
                c.looter = 0;
                c.position = c.goal = RandomSpot(spawn, random);
                c.wait = 1.0f;
                c.deadFor = 0.0f;
            }
            break;

        case Creature::State::Flee: {
            Combatant* foe = findPlayer(c.foe);
            c.deadFor += dt;
            if (!foe || c.deadFor > 6.0f) {
                c.state = Creature::State::Wander;
                c.foe = 0;
                break;
            }
            // Away from them, as far as its patch allows.
            const glm::vec2 away = c.position - foe->position;
            const glm::vec2 dir = glm::length(away) > 0.01f ? glm::normalize(away) : glm::vec2(0.0f, 1.0f);
            c.moving = Walk(c, c.position + dir * 3.0f, def->runSpeed, spawn, dt);
            break;
        }

        case Creature::State::Fight: {
            Combatant* foe = findPlayer(c.foe);
            // Give up on someone who has gone, died or walked well away from its patch, and calm down.
            const glm::vec2 nearest = foe ? spawn.Nearest(foe->position, true) : glm::vec2(0.0f);
            if (!foe || !CanSee(*foe->character, c) || glm::distance(foe->position, nearest) > 10.0f) {
                c.state = Creature::State::Wander;
                c.foe = 0;
                c.health = def->health;
                c.goal = c.position;
                break;
            }
            const float distance = glm::distance(c.position, foe->position);
            if (distance > kMeleeReach * 0.8f) {
                c.moving = Walk(c, foe->position, def->runSpeed, spawn, dt);
            } else {
                const glm::vec2 d = foe->position - c.position;
                c.yaw += AngleDelta(c.yaw, std::atan2(d.x, d.y)) * std::min(1.0f, dt * 8.0f);
            }
            if (distance > kMeleeReach) {
                c.swing = std::min(c.swing + dt, def->attackSeconds * 0.5f);
                break;
            }
            c.attacking = true;
            c.swing += dt;
            if (c.swing < def->attackSeconds) break;
            c.swing -= def->attackSeconds;

            Fighter& f = *foe->fighter;
            // Armour takes the edge off: every 4 points stop 1 damage, but a blow always lands for at least 1.
            const int damage = std::max(1, Roll({def->damageMin, def->damageMax}, random) - Armour(*foe->character) / 4);
            f.health -= damage;
            f.sinceCombat = 0.0f;
            foe->own.push_back({.type = EventType::PlayerHurt, .text = def->name, .amount = damage, .entity = c.id});
            if (f.health <= 0 && def->spares) {
                // A sparring partner: the fight's over and you've lost, but you're still standing (just).
                f.health = 1;
                StopAttack(f);
                if (!def->deathWords.empty()) foe->own.push_back({.type = EventType::Message, .text = def->name + ": \"" + def->deathWords + "\""});
                Character& ch = *foe->character;
                for (const QuestDef& q : GetContent().quests) {
                    if (ch.quests.Stage(q.id) != QuestStage::Active) continue;
                    for (std::size_t i = 0; i < q.objectives.size(); ++i) {
                        const ObjectiveDef& o = q.objectives[i];
                        if (o.type == ObjectiveDef::Type::LoseTo && o.creature == c.kind && ch.quests.SetObjectiveDone(q.id, i, true)) {
                            foe->own.push_back({.type = EventType::QuestProgress, .text = o.text + " (done)"});
                        }
                    }
                }
                c.state = Creature::State::Wander;
                c.foe = 0;
                c.health = def->health;
            } else if (f.health <= 0) {
                foe->died = true;
                f.health = f.maxHealth;
                StopAttack(f);
                foe->own.push_back({.type = EventType::PlayerDied, .text = def->name, .entity = c.id});
                c.state = Creature::State::Wander;
                c.foe = 0;
                c.health = def->health;
            }
            break;
        }

        case Creature::State::Wander:
            // Hostile ones go for whoever comes too close.
            if (def->temper == CreatureDef::Temper::Hostile) {
                // Some wait their turn: they leave alone anyone already in a fight (attacking, or being attacked).
                const auto busy = [&](const Combatant& p) {
                    if (p.fighter && p.fighter->target != 0) return true;
                    return std::any_of(m_creatures.begin(), m_creatures.end(), [&](const Creature& o) {
                        return &o != &c && o.state == Creature::State::Fight && o.foe == p.id;
                    });
                };
                for (Combatant& p : players) {
                    if (def->oneAtATime && busy(p)) continue;
                    if (!p.died && CanSee(*p.character, c) && glm::distance(p.position, c.position) < def->aggroRange) {
                        c.state = Creature::State::Fight;
                        c.foe = p.id;
                        c.swing = 0.0f;
                        break;
                    }
                }
                if (c.state == Creature::State::Fight) break;
            }
            Wander(c, *def, spawn, dt, random);
            break;
        }
    }
    // Minions whose time is up, or whose owner has gone, crumble away.
    m_creatures.erase(std::remove_if(m_creatures.begin(), m_creatures.end(), [](const Creature& m) { return m.owner != 0 && m.state == Creature::State::Dead; }),
        m_creatures.end());
}

} // namespace mv::game
