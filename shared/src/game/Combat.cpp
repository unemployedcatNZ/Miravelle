#include "miravelle/shared/game/Combat.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <format>
#include <cmath>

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

glm::vec2 CreatureSpawn::At(glm::vec2 local) const
{
    if (turn == 0.0f) return center + local;
    const float c = std::cos(turn), s = std::sin(turn);
    return center + glm::vec2(c * local.x - s * local.y, s * local.x + c * local.y);
}

glm::vec2 CreatureSpawn::Nearest(glm::vec2 p, bool chasing) const
{
    const glm::vec2 half = chasing ? halfSize + chase : halfSize;
    if (turn == 0.0f) return glm::clamp(p, center - half, center + half);
    const float c = std::cos(turn), s = std::sin(turn);
    const glm::vec2 d = p - center;
    return At(glm::clamp(glm::vec2(c * d.x + s * d.y, c * d.y - s * d.x), -half, half));
}

const std::vector<CreatureSpawn>& TutorialSpawns()
{
    static const std::vector<CreatureSpawn> spawns = [] {
        using namespace tutorial;
        // Chum's pigs: inside the fence, clear of it and of the trough along the back.
        CreatureSpawn pigs;
        pigs.creature = "pig";
        pigs.center = kPigPenCenter + glm::vec2(0.0f, -0.4f);
        pigs.halfSize = kPigPenHalfSize - glm::vec2(1.0f, 1.4f);
        pigs.count = 4;
        // The goblin war band, camped on the open ground south-west of the castle: there once you're ready to fight.
        CreatureSpawn goblins;
        goblins.creature = "goblin";
        goblins.center = {-34.0f, -68.0f};
        goblins.halfSize = {7.0f, 5.0f};
        goblins.count = 5;
        goblins.requiresQuest = "dressed_for_battle";
        // The Goblin General, where he stood on the road: there to fight once Kylia has sent you to kill him.
        CreatureSpawn general;
        general.creature = "goblin_general";
        general.center = FindNpc("goblin_general")->position;
        general.halfSize = {5.0f, 5.0f};
        general.count = 1;
        general.duringQuest = "slay_the_dark_general";
        // Dark wizards at their rites in the Gloamhollow, east of the Heroes' Guild: there once you've found the Guild.
        // Spread about the bowl so a careful hero can take them one or two at a time.
        CreatureSpawn wizards;
        wizards.creature = "dark_wizard";
        wizards.center = mainland::kHollow;
        wizards.halfSize = {16.0f, 16.0f}; // in the bowl, out of sight of the arch where the trail comes in
        wizards.count = 5;
        wizards.requiresQuest = "the_hidden_guild";
        // Sir Aldwin in the Guild's sparring ring, for his challenge (the man himself steps away while it's on).
        CreatureSpawn aldwin;
        aldwin.creature = "aldwin_sparring";
        aldwin.center = mainland::kGuild + glm::vec2(24.0f, 9.5f);
        aldwin.halfSize = {1.5f, 1.5f};
        aldwin.count = 1;
        aldwin.duringQuest = "the_bladesworns_challenge";
        // The dead, risen from the graves at Thornfield Farm, shambling about its burning yard.
        CreatureSpawn zombies;
        zombies.creature = "zombie";
        zombies.center = mainland::kFarm;
        zombies.halfSize = {22.0f, 22.0f};
        zombies.count = 8;
        // Rogues in their camp in the crags, east of the castle. Their patch is the open floor of it, clear of the
        // tents and fires round the edge (creatures don't walk round things).
        CreatureSpawn rogues;
        rogues.creature = "rogue";
        rogues.center = mainland::kRogueCamp + glm::vec2(0.0f, -3.0f);
        rogues.halfSize = {14.0f, 13.0f};
        rogues.count = 10;
        // Unfaithful Acolytes in Kingsreach Graveyard: pacing the aisle between the headstones, and on the grass either
        // side of the tomb. They keep to where there are no graves to walk through, but come out among them after
        // whoever they're fighting. From the aisle they don't notice people passing in the street.
        // x runs out toward the street, z along the yard.
        const glm::vec2 out(std::cos(mainland::kCathedralAngle), std::sin(mainland::kCathedralAngle)), along(-out.y, out.x);
        CreatureSpawn aisle;
        aisle.creature = "unfaithful_acolyte";
        aisle.turn = mainland::kCathedralAngle;
        aisle.center = mainland::kGraveyard + out * 2.7f;
        aisle.halfSize = {0.6f, 14.5f};
        aisle.chase = {5.0f, 0.5f};
        aisle.count = 4;
        CreatureSpawn left = aisle;
        left.center = mainland::kGraveyard - out * 5.9f - along * 8.7f;
        left.halfSize = {1.2f, 4.0f};
        left.chase = {1.0f, 2.0f};
        left.count = 2;
        CreatureSpawn right = left;
        right.center = mainland::kGraveyard - out * 5.9f + along * 8.7f;
        // Vampires in the courtyard of Castle Vesperrath, out at the end of the road over the Westmoor. Their patch is
        // the open middle of it, between the gate and the steps of the keep.
        CreatureSpawn vampires;
        vampires.creature = "vampire";
        vampires.center = mainland::kVampireCastle + glm::vec2(0.0f, 13.0f);
        vampires.halfSize = {16.5f, 11.0f};
        vampires.count = 10;
        // Ghosts in the long ward of Greymarsh Hospital, at the end of its lane off the Western Road: the open floor
        // between the two rows of beds.
        CreatureSpawn ghosts;
        ghosts.creature = "ghost";
        ghosts.center = mainland::kHospital;
        ghosts.halfSize = {18.0f, 6.5f};
        ghosts.count = 10;
        // The Oathbroken on the floor of Dawnwatch Abbey's roofless church, between the columns.
        CreatureSpawn oathbroken;
        oathbroken.creature = "oathbroken_paladin";
        oathbroken.center = mainland::kDawnwatchFloor;
        oathbroken.halfSize = {13.0f, 6.0f};
        oathbroken.count = 10;
        return std::vector<CreatureSpawn>{pigs, goblins, general, wizards, aldwin, zombies, rogues, aisle, left, right, vampires, ghosts, oathbroken};
    }();
    return spawns;
}

// Gear enchanted by the Guild's mages (Fennick, in "Preparing for Battle"): it stays with you, whatever you wear.
bool Enchanted(const Character& c) { return c.quests.Stage("preparing_for_battle") == QuestStage::Complete; }

int Armour(const Character& c)
{
    int armour = Enchanted(c) ? 2 : 0;
    for (const std::string& item : c.gear.All()) {
        if (const ItemDef* def = FindItem(item)) armour += def->armour;
    }
    return armour;
}

int MaxHealth(const Character& c) { return 20 + 5 * (c.experience.Level() - 1); }

CharacterClass ClassOf(const Character& c)
{
    return c.quests.Stage(kNecromancyQuest) == QuestStage::Complete ? CharacterClass::Necromancer : CharacterClass::None;
}

const char* ClassName(CharacterClass k) { return k == CharacterClass::Necromancer ? "Necromancer" : "None"; }

const SpellDef& GetSpell(Spell s)
{
    static const SpellDef kSpells[kSpellCount] = {
        {},
        {Spell::ShadowBlast, "shadow_blast", "Shadow Blast", "Hurl a bolt of shadow at your target.", 10, 0.0f, 25.0f, true},
        {Spell::RaiseDead, "raise_dead", "Raise Dead", "Raise a skeleton from the ground to fight beside you for a minute.", 35, 30.0f, 0.0f, false},
    };
    const auto i = static_cast<std::size_t>(s);
    return i < static_cast<std::size_t>(kSpellCount) ? kSpells[i] : kSpells[0];
}

std::vector<Spell> KnownSpells(const Character& c)
{
    if (ClassOf(c) == CharacterClass::Necromancer) return {Spell::ShadowBlast, Spell::RaiseDead};
    return {};
}

int MaxMana(const Character& c) { return ClassOf(c) == CharacterClass::None ? 0 : 50 + 6 * (c.experience.Level() - 1); }

glm::ivec2 SpellDamage(const Character& c)
{
    return glm::ivec2(6, 10) + glm::ivec2((c.experience.Level() - 1) / 2) + glm::ivec2(Enchanted(c) ? 1 : 0);
}

glm::ivec2 PlayerDamage(const Character& c)
{
    // Fists, or whatever is in hand.
    glm::ivec2 base(1, 2);
    if (const ItemDef* held = FindItem(c.gear.In(EquipSlot::MainHand)); held && held->damageMax > 0) base = {held->damageMin, held->damageMax};
    return base + glm::ivec2((c.experience.Level() - 1) / 2) + glm::ivec2(Enchanted(c) ? 1 : 0);
}

void CreditKill(Character& c, const std::string& creature, Events* own)
{
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        const Quest* quest = c.quests.Find(def.id);
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            const ObjectiveDef& o = def.objectives[i];
            if (o.type != ObjectiveDef::Type::Kill || o.creature != creature) continue;
            if (!quest || i >= quest->objectives.size() || quest->objectives[i].done) continue;
            const int count = c.quests.CountUp(def.id, i);
            if (count >= o.count) c.quests.SetObjectiveDone(def.id, i, true);
            if (own && o.count > 1) {
                const CreatureDef* kind = GetContent().FindCreature(creature);
                const std::string name = kind ? kind->name : creature;
                own->push_back({.type = EventType::QuestProgress, .text = std::format("Killed {}/{} {}s", std::min(count, o.count), o.count, name)});
            }
        }
    }
}

bool CreatureWorld::CanLoot(std::uint32_t who, const Creature& c)
{
    return c.state == Creature::State::Dead && c.looter == who && !c.loot.empty();
}

CreatureWorld::LootResult CreatureWorld::Loot(std::uint32_t who, glm::vec2 at, Character& ch, std::uint32_t creature,
    std::optional<int> index, Events& events)
{
    Creature* c = FindMutable(creature);
    if (!c || !CanLoot(who, *c) || !CanSee(ch, *c)) {
        events.push_back({.type = EventType::Message, .text = "There's nothing there to loot.", .warning = true});
        return {};
    }
    if (glm::distance(at, c->position) > kLootReach + 0.5f) { // a little slack for lag
        events.push_back({.type = EventType::Message, .text = "You're too far away to loot that.", .warning = true});
        return {};
    }
    if (!index) return {0, c->loot};
    int taken = 0;
    for (int i = static_cast<int>(c->loot.size()) - 1; i >= 0; --i) {
        if (*index != -1 && i != *index) continue;
        LootItem& item = c->loot[static_cast<std::size_t>(i)];
        const ItemDef* def = FindItem(item.item);
        const std::string name = def ? def->name : item.item;
        const std::string text = def && def->currency ? std::format("You take {} coin{}.", item.count, item.count == 1 ? "" : "s")
                                 : item.count > 1     ? std::format("You take {} {}.", item.count, name)
                                                      : "You take the " + name + ".";
        const int got = GiveItem(ch, item.item, item.count, text, events); // a full bag says so, and it stays on the corpse
        taken += got;
        item.count -= got;
        if (item.count <= 0) c->loot.erase(c->loot.begin() + i);
    }
    return {taken, c->loot};
}

bool Eat(Character& c, Fighter& f, int bagSlot, Events& events)
{
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots) return false;
    const std::string item = c.bag.Slots()[static_cast<std::size_t>(bagSlot)].item;
    const ItemDef* def = FindItem(item);
    if (!def) return false;
    if (def->Raw()) {
        events.push_back({.type = EventType::Message, .text = "You can't eat that raw. It'll need cooking first.", .warning = true});
        return false;
    }
    if (!def->Edible()) {
        events.push_back({.type = EventType::Message, .text = "You can't eat that.", .warning = true});
        return false;
    }
    CreatureWorld::Prepare(c, f);
    if (f.health >= f.maxHealth) {
        events.push_back({.type = EventType::Message, .text = "You're not hungry: your health is already full.", .warning = true});
        return false;
    }
    if (c.bag.Remove(item, 1) != 1) return false;
    const int before = f.health;
    f.health = std::min(f.maxHealth, f.health + def->heals);
    events.push_back({.type = EventType::Ate, .id = item});
    events.push_back({.type = EventType::Message, .text = std::format("You eat the {}. (+{} health)", def->name, f.health - before)});
    UpdateObjectives(c);
    return true;
}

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
    if (std::find(known.begin(), known.end(), spell) == known.end()) return say("You don't know that spell.");
    const SpellDef& def = GetSpell(spell);
    if (f.globalCooldown > 0.0f || f.cooldowns[static_cast<int>(spell)] > 0.0f) return say(std::string(def.name) + " isn't ready yet.");
    if (f.mana < def.mana) return say("Not enough mana.");
    if (def.needsTarget) {
        const Creature* c = Find(target);
        if (!c || !CanAttack(who, *c)) return say("You need a target for " + std::string(def.name) + ".");
    }
    f.queued = spell;
    f.queuedTarget = target;
    return true;
}

void CreatureWorld::Prepare(const Character& c, Fighter& f)
{
    const int mana = MaxMana(c);
    if (mana > f.maxMana) f.mana += mana - f.maxMana; // a new class, or a level: topped up by the difference
    f.maxMana = mana;
    f.mana = std::clamp(f.mana, 0, mana);
    const int max = MaxHealth(c);
    if (f.maxHealth == 0) {
        f.health = max;
    } else if (max > f.maxHealth) {
        f.health += max - f.maxHealth; // levelling up tops you up by the difference
    }
    f.maxHealth = max;
    f.health = std::clamp(f.health, 0, max);
}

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
