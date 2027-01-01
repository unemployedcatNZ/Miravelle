#include "TestFramework.h"
#include "app/CombatTargeting.h"

#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace mv;

namespace {

bool Mentions(const std::vector<std::string>& errors, const std::string& text)
{
    return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) { return e.find(text) != std::string::npos; });
}

bool Has(const game::Events& events, game::EventType type)
{
    return std::any_of(events.begin(), events.end(), [&](const game::Event& e) { return e.type == type; });
}

struct Fight {
    game::Character character = game::NewCharacter();
    game::Fighter fighter;
    game::CreatureWorld world;
    std::mt19937 random{7};
    game::Events own, everyone;
    bool died = false;

    Fight() { world.Populate(game::TutorialSpawns(), random); }

    // One step with the character standing at `at`.
    void Step(glm::vec2 at, float seconds = 0.05f)
    {
        std::vector<game::CreatureWorld::Combatant> players(1);
        players[0] = {1, at, &character, &fighter};
        world.Update(seconds, players, random, everyone);
        own.insert(own.end(), players[0].own.begin(), players[0].own.end());
        died = died || players[0].died;
    }
};

} // namespace

MV_TEST("Tab targeting orders nearby living foes, skips minions and wraps in both directions")
{
    std::vector<targeting::Candidate> options;
    const auto add = [&](std::uint32_t id, glm::vec2 offset, std::uint16_t flags = 0) {
        targeting::Consider(options, id, flags, offset, {1, 0});
    };
    add(1, {1, 0}, net::kCreatureDead);
    add(2, {2, 0}, net::kCreatureMinion);
    add(3, {41, 0});
    MV_CHECK(targeting::Cycle(options, 0, false) == 0);
    add(4, {-5, 0});
    add(6, {10, 0});
    add(5, {10, 0});
    add(7, {-1, 0});
    MV_CHECK(targeting::Cycle(options, 0, false) == 7);
    MV_CHECK(targeting::Cycle(options, 7, false) == 5);
    MV_CHECK(targeting::Cycle(options, 5, false) == 6);
    MV_CHECK(targeting::Cycle(options, 6, false) == 4);
    MV_CHECK(targeting::Cycle(options, 4, false) == 7);
    MV_CHECK(targeting::Cycle(options, 7, true) == 4);
    MV_CHECK(targeting::Cycle(options, 99, true) == 4);
}

MV_TEST("Killing a pig gives XP, pork and the quest objective; it fights back, then comes back later")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    f.character.quests.SetStage("kill_pig", QuestStage::Active);
    MV_CHECK(f.world.All().size() == 82); // 4 pigs, 5 goblins, the Goblin General, 5 dark wizards, Sir Aldwin sparring, 8 zombies, 10 rogues, 8 acolytes, 10 vampires, 10 ghosts, 10 oathbroken paladins, 10 discordant minstrels
    const std::uint32_t pig = f.world.All()[0].id;

    MV_CHECK(f.world.StartAttack(f.character, f.fighter, pig, f.own));
    // Follow it about, just beside it, until it's dead (fists only: it takes a few blows).
    for (int i = 0; i < 2000 && f.world.Find(pig)->state != game::Creature::State::Dead; ++i) {
        f.Step(f.world.Find(pig)->position + glm::vec2(1.0f, 0.0f));
    }
    MV_CHECK(f.world.Find(pig)->state == game::Creature::State::Dead);
    MV_CHECK(Has(f.everyone, game::EventType::CreatureHit) && Has(f.everyone, game::EventType::CreatureDied));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt)); // it bit back
    MV_CHECK(!f.died && f.fighter.health < f.fighter.maxHealth);
    // The pork stays on the corpse until it's looted, by the killer and from close by.
    MV_CHECK(f.character.experience.Total() == 20 && !f.character.bag.Has("raw_pork"));
    MV_CHECK(game::CreatureWorld::CanLoot(1, *f.world.Find(pig)) && !game::CreatureWorld::CanLoot(2, *f.world.Find(pig)));
    const auto position = f.world.Find(pig)->position;
    const auto far = position + glm::vec2(20, 0);
    MV_CHECK(f.world.Loot(1, far, f.character, pig, std::nullopt, f.own).remaining.empty());
    const auto refused = f.world.Loot(1, far, f.character, pig, -1, f.own);
    MV_CHECK(refused.taken == 0 && refused.remaining.empty());
    MV_CHECK(f.world.Loot(2, position, f.character, pig, std::nullopt, f.own).remaining.empty());
    MV_CHECK(f.world.Loot(1, position, f.character, pig, std::nullopt, f.own).remaining.size() == 1);
    MV_CHECK(!f.world.StartAttack(f.character, f.fighter, pig, f.own));
    MV_CHECK(f.world.Loot(2, f.world.Find(pig)->position, f.character, pig, -1, f.own).taken == 0);
    MV_CHECK(f.world.Loot(1, f.world.Find(pig)->position, f.character, pig, -1, f.own).taken == 1 && f.character.bag.Has("raw_pork"));
    MV_CHECK(!game::CreatureWorld::CanLoot(1, *f.world.Find(pig))); // nothing left
    MV_CHECK(f.character.quests.Find("kill_pig")->objectives[0].done && game::QuestMarkerFor(f.character, "chum") == "?");
    MV_CHECK(f.fighter.target == 0);

    // Out of the fight, health comes back; and after a while a new pig turns up.
    for (int i = 0; i < 40 * 20; ++i) f.Step({0.0f, 0.0f}); // 40 s, far away
    MV_CHECK(f.fighter.health == f.fighter.maxHealth);
    MV_CHECK(f.world.Find(pig)->state != game::Creature::State::Dead && f.world.Find(pig)->health == 8);
}

MV_TEST("A character killed in a fight is told so and comes back with full health")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    const std::uint32_t pig = f.world.All()[0].id;
    MV_CHECK(f.world.StartAttack(f.character, f.fighter, pig, f.own));
    f.Step(f.world.Find(pig)->position + glm::vec2(1.0f, 0.0f));
    f.fighter.health = 1; // nearly done for
    for (int i = 0; i < 400 && !f.died; ++i) {
        f.Step(f.world.Find(pig)->position + glm::vec2(1.0f, 0.0f));
        if (f.fighter.health > 1 && !f.died) f.fighter.health = 1; // no chance to recover
    }
    MV_CHECK(f.died && Has(f.own, game::EventType::PlayerDied));
    MV_CHECK(f.fighter.health == f.fighter.maxHealth && f.fighter.target == 0);
    // The pig calms down and heals.
    MV_CHECK(f.world.Find(pig)->state == game::Creature::State::Wander && f.world.Find(pig)->health == 8);
}

MV_TEST("Creature reports survive the trip")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    f.fighter.target = f.world.All()[1].id;
    const net::Creatures sent = net::CreaturesFor(f.world, f.fighter, f.character, 1);
    net::Creatures got;
    MV_CHECK(net::Decode(net::Encode(sent), got));
    MV_CHECK(got.creatures.size() == 70 && got.target == sent.target && got.maxHealth == 20);
    MV_CHECK(got.creatures[2].kind == "pig" && got.creatures[2].position == sent.creatures[2].position);
    net::Attack attack;
    MV_CHECK(net::Decode(net::Encode(net::Attack{42}), attack) && attack.creature == 42);
}

MV_TEST("Goblins outside the castle are only seen, and only fight, once Dressed for Battle is done")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    const game::Creature* goblin = nullptr;
    for (const game::Creature& c : f.world.All()) {
        if (c.kind == "goblin") goblin = &c;
    }
    MV_CHECK(goblin != nullptr);
    const std::uint32_t id = goblin->id;
    game::CreatureWorld::Prepare(f.character, f.fighter);

    // Not yet: they aren't sent, don't notice you, and can't be fought.
    MV_CHECK(!f.world.CanSee(f.character, *goblin));
    MV_CHECK(!f.world.StartAttack(f.character, f.fighter, id, f.own) && !f.fighter.target);
    MV_CHECK(net::CreaturesFor(f.world, f.fighter, f.character, 1).creatures.size() == 70); // the pigs, Thornfield's zombies, the rogues, the acolytes, the vampires, the ghosts, the Oathbroken and the minstrels
    for (int i = 0; i < 40; ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(f.world.Find(id)->state == game::Creature::State::Wander && !Has(f.own, game::EventType::PlayerHurt));
    f.fighter.target = id;
    f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(f.fighter.target == 0);

    // Ready: there they are. They leave you alone until you strike, then fight back.
    f.character.quests.SetStage("dressed_for_battle", QuestStage::Complete);
    MV_CHECK(net::CreaturesFor(f.world, f.fighter, f.character, 1).creatures.size() == 75);
    for (int i = 0; i < 40; ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(f.world.Find(id)->state == game::Creature::State::Wander && !Has(f.own, game::EventType::PlayerHurt));
    MV_CHECK(f.world.StartAttack(f.character, f.fighter, id, f.own));
    for (int i = 0; i < 100; ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(f.world.Find(id)->state == game::Creature::State::Fight || f.world.Find(id)->state == game::Creature::State::Dead);
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
}

MV_TEST("Rogues camp east of the castle, a match for Thornfield's dead, and set upon whoever walks in")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::CreatureDef* rogue = game::GetContent().FindCreature("rogue");
    const game::CreatureDef* dead = game::GetContent().FindCreature("zombie");
    MV_CHECK(rogue && dead && rogue->level == dead->level && rogue->health == dead->health && rogue->xp == dead->xp);
    MV_CHECK(rogue->damageMin == dead->damageMin && rogue->damageMax == dead->damageMax);
    MV_CHECK(mainland::kRogueCamp.x < mainland::kCastleHill.x - mainland::kWallRadius); // east is -X, outside the walls
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    int count = 0;
    std::uint32_t id = 0;
    for (const game::Creature& c : f.world.All()) {
        if (c.kind != "rogue") continue;
        ++count;
        id = c.id;
        MV_CHECK(glm::distance(c.position, mainland::kRogueCamp) < mainland::kRogueCampRadius);
        MV_CHECK(std::abs(mainland::Height(c.position.x, c.position.y) - mainland::kRogueCampLevel) < 0.5f);
    }
    MV_CHECK(count == 10);
    for (int i = 0; i < 200 && !Has(f.own, game::EventType::PlayerHurt); ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
    // The track up to them is a climb you can walk: no step of a metre rises more than the metre it covers.
    for (std::size_t i = 0; i + 1 < std::size(mainland::kRogueTrack); ++i) {
        const glm::vec2 a = mainland::kRogueTrack[i], b = mainland::kRogueTrack[i + 1];
        for (float t = 0.0f; t < 1.0f; t += 0.05f) {
            const glm::vec2 p = glm::mix(a, b, t), q = p + glm::normalize(b - a);
            MV_CHECK(std::abs(mainland::Height(q.x, q.y) - mainland::Height(p.x, p.y)) < 0.6f);
        }
    }
}

MV_TEST("After a kill, the next hostile creature gives you a few seconds, unless you strike first")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const glm::vec2 here(0.0f);
    for (const bool strike : {false, true}) {
        Fight f;
        game::CreatureWorld::Prepare(f.character, f.fighter);
        game::CreatureSpawn camp;
        camp.creature = "rogue";
        camp.center = here;
        camp.halfSize = glm::vec2(1.0f); // all of them within reach
        camp.count = 3;
        f.world = {};
        f.world.Populate({camp}, f.random);
        const auto attacker = [&]() -> const game::Creature* {
            for (const game::Creature& c : f.world.All()) {
                if (c.state == game::Creature::State::Fight) return &c;
            }
            return nullptr;
        };
        f.Step(here);
        MV_CHECK(attacker()); // nothing holds them back from a newcomer
        if (!attacker()) return;
        MV_CHECK(f.world.StartAttack(f.character, f.fighter, attacker()->id, f.own));
        for (int i = 0; i < 20000 && !Has(f.everyone, game::EventType::CreatureDied); ++i) {
            f.fighter.health = f.fighter.maxHealth; // sure to win
            f.Step(here);
        }
        MV_CHECK(Has(f.everyone, game::EventType::CreatureDied) && !attacker());

        if (strike) { // it fights back at once
            const auto& all = f.world.All();
            const auto next = std::find_if(all.begin(), all.end(), [](const auto& c) { return c.state != game::Creature::State::Dead; });
            MV_CHECK(next != all.end() && f.world.StartAttack(f.character, f.fighter, next->id, f.own));
            for (float t = 0.0f; t < game::kPlayerAttackSeconds + 0.2f; t += 0.05f) f.Step(here);
            MV_CHECK(attacker() && f.fighter.breather > 0.0f);
            continue;
        }
        for (float t = 0.0f; t < game::kBreatherSeconds - 0.2f; t += 0.05f) {
            f.Step(here);
            MV_CHECK(!attacker());
        }
        for (int i = 0; i < 10; ++i) f.Step(here);
        MV_CHECK(attacker());
    }
}

MV_TEST("Unfaithful Acolytes keep to Kingsreach Graveyard, fight among its graves, and leave the street alone")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::CreatureDef* acolyte = game::GetContent().FindCreature("unfaithful_acolyte");
    const game::CreatureDef* rogue = game::GetContent().FindCreature("rogue");
    MV_CHECK(acolyte && rogue && acolyte->name == "Unfaithful Acolyte" && acolyte->level == rogue->level && acolyte->health == rogue->health);
    MV_CHECK(acolyte->xp == rogue->xp && acolyte->damageMin == rogue->damageMin && acolyte->damageMax == rogue->damageMax);
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    const glm::vec2 out(std::cos(mainland::kCathedralAngle), std::sin(mainland::kCathedralAngle)), along(-out.y, out.x);
    const auto yard = [&](float x, float z) { return mainland::kGraveyard + along * x + out * z; };
    // All inside the walls, whatever happens.
    const auto inside = [&] {
        int count = 0;
        for (const game::Creature& c : f.world.All()) {
            if (c.kind != "unfaithful_acolyte") continue;
            const glm::vec2 d = c.position - mainland::kGraveyard;
            count += std::abs(glm::dot(d, along)) < 16.0f && std::abs(glm::dot(d, out)) < 8.4f;
        }
        return count;
    };
    MV_CHECK(inside() == 8);
    // Walking up and down the middle of the street outside, for five minutes: nobody minds.
    for (int i = 0; i < 6000; ++i) {
        const float a = mainland::kCathedralAngle + 0.2f * std::sin(static_cast<float>(i) * 0.01f);
        f.Step(mainland::kCity + glm::vec2(std::cos(a), std::sin(a)) * mainland::kInnerRing);
        if (i % 100 == 0) MV_CHECK(inside() == 8);
    }
    MV_CHECK(!Has(f.own, game::EventType::PlayerHurt));
    // Among the front graves, off the aisle they pace: they come out to you.
    for (int i = 0; i < 1200 && !Has(f.own, game::EventType::PlayerHurt); ++i) f.Step(yard(6.0f, 7.6f));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
    MV_CHECK(inside() == 8);
    // Off down the street: they give up, and go back to their places on foot.
    std::vector<glm::vec2> before;
    for (const game::Creature& c : f.world.All()) before.push_back(c.position);
    for (int i = 0; i < 1200; ++i) {
        f.Step({1150.0f, -80.0f});
        for (std::size_t k = 0; k < before.size(); ++k) {
            MV_CHECK(glm::distance(f.world.All()[k].position, before[k]) < 0.5f);
            before[k] = f.world.All()[k].position;
        }
    }
    MV_CHECK(inside() == 8);
}

MV_TEST("Vampires keep the courtyard of Castle Vesperrath, at the end of a road you can walk from the West Gate")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::CreatureDef* vampire = game::GetContent().FindCreature("vampire");
    const game::CreatureDef* rogue = game::GetContent().FindCreature("rogue");
    MV_CHECK(vampire && rogue && vampire->name == "Vampire" && vampire->level == rogue->level && vampire->health == rogue->health);
    MV_CHECK(vampire->xp == rogue->xp && vampire->damageMin == rogue->damageMin && vampire->damageMax == rogue->damageMax);
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    int count = 0;
    std::uint32_t id = 0;
    for (const game::Creature& c : f.world.All()) {
        if (c.kind != "vampire") continue;
        ++count;
        id = c.id;
        const glm::vec2 d = glm::abs(c.position - mainland::kVampireCastle);
        MV_CHECK(std::max(d.x, d.y) < mainland::kVampireCastleHalf - 2.0f);
        MV_CHECK(std::abs(mainland::Height(c.position.x, c.position.y) - mainland::kVampireCastleLevel) < 0.1f);
    }
    MV_CHECK(count == 10);
    for (int i = 0; i < 200 && !Has(f.own, game::EventType::PlayerHurt); ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
    // Both roads stay on dry land, with no step of a metre rising more than an easy climb.
    const auto walk = [](const glm::vec2* points, std::size_t n) {
        for (std::size_t i = 0; i + 1 < n; ++i) {
            for (float t = 0.0f; t < 1.0f; t += 0.02f) {
                const glm::vec2 p = glm::mix(points[i], points[i + 1], t), q = p + glm::normalize(points[i + 1] - points[i]);
                MV_CHECK(std::abs(mainland::Height(q.x, q.y) - mainland::Height(p.x, p.y)) < 0.4f && mainland::CoastDistance(p.x, p.y) > 12.0f);
            }
        }
    };
    walk(mainland::kWesternRoad, std::size(mainland::kWesternRoad));
    walk(mainland::kVampireRoad, std::size(mainland::kVampireRoad));
}

MV_TEST("Ghosts keep to the ward of Greymarsh Hospital, at the end of a level lane off the Western Road")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::CreatureDef* ghost = game::GetContent().FindCreature("ghost");
    const game::CreatureDef* vampire = game::GetContent().FindCreature("vampire");
    MV_CHECK(ghost && vampire && ghost->name == "Ghost" && ghost->level == vampire->level && ghost->health == vampire->health);
    MV_CHECK(ghost->xp == vampire->xp && ghost->damageMin == vampire->damageMin && ghost->damageMax == vampire->damageMax);
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    const auto inside = [&] {
        int count = 0;
        for (const game::Creature& c : f.world.All()) {
            const glm::vec2 d = glm::abs(c.position - mainland::kHospital);
            if (c.kind == "ghost" && d.x < mainland::kHospitalWard.x && d.y < mainland::kHospitalWard.y) ++count;
        }
        return count;
    };
    std::uint32_t id = 0;
    for (const game::Creature& c : f.world.All()) if (c.kind == "ghost") id = c.id;
    MV_CHECK(inside() == 10);
    for (int i = 0; i < 200 && !Has(f.own, game::EventType::PlayerHurt); ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
    MV_CHECK(inside() == 10);
    // The lane stays on dry land and never climbs: no hill to this one.
    for (std::size_t i = 0; i + 1 < std::size(mainland::kHospitalLane); ++i) {
        for (float t = 0.0f; t < 1.0f; t += 0.02f) {
            const glm::vec2 a = mainland::kHospitalLane[i], b = mainland::kHospitalLane[i + 1], p = glm::mix(a, b, t), q = p + glm::normalize(b - a);
            MV_CHECK(std::abs(mainland::Height(q.x, q.y) - mainland::Height(p.x, p.y)) < 0.25f && mainland::CoastDistance(p.x, p.y) > 12.0f);
            MV_CHECK(std::abs(mainland::Height(p.x, p.y) - mainland::kHospitalLevel) < 4.0f);
        }
    }
}

MV_TEST("The Oathbroken keep to the church of Dawnwatch Abbey, across a causeway that stays clear of the sea")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::CreatureDef* paladin = game::GetContent().FindCreature("oathbroken_paladin");
    const game::CreatureDef* vampire = game::GetContent().FindCreature("vampire");
    MV_CHECK(paladin && vampire && paladin->name == "Oathbroken Paladin" && paladin->level == vampire->level && paladin->health == vampire->health);
    MV_CHECK(paladin->xp == vampire->xp && paladin->damageMin == vampire->damageMin && paladin->damageMax == vampire->damageMax);
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    const auto inside = [&] {
        int count = 0;
        for (const game::Creature& c : f.world.All()) {
            const glm::vec2 d = glm::abs(c.position - mainland::kDawnwatchFloor);
            if (c.kind == "oathbroken_paladin" && d.x < mainland::kDawnwatchNave.x && d.y < mainland::kDawnwatchNave.y) ++count;
        }
        return count;
    };
    std::uint32_t id = 0;
    for (const game::Creature& c : f.world.All()) if (c.kind == "oathbroken_paladin") id = c.id;
    MV_CHECK(inside() == 10);
    for (int i = 0; i < 200 && !Has(f.own, game::EventType::PlayerHurt); ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
    MV_CHECK(inside() == 10);
    // The road is dry from the avenue to the gate, never steep, and crosses open sea on the way.
    bool sea = false;
    for (std::size_t i = 0; i + 1 < std::size(mainland::kPilgrimsRoad); ++i) {
        for (float t = 0.0f; t < 1.0f; t += 0.02f) {
            const glm::vec2 a = mainland::kPilgrimsRoad[i], b = mainland::kPilgrimsRoad[i + 1], p = glm::mix(a, b, t), q = p + glm::normalize(b - a);
            MV_CHECK(std::abs(mainland::Height(q.x, q.y) - mainland::Height(p.x, p.y)) < 0.4f);
            MV_CHECK(mainland::Height(p.x, p.y) > tutorial::kSeaLevel + 1.0f);
            sea = sea || mainland::Height(p.x, p.y + 20.0f) < tutorial::kSeaLevel - 2.0f;
        }
    }
    MV_CHECK(sea);
}

MV_TEST("The Discordant Minstrels keep to the floor of the Lastsong Theatre, at the end of a dry and even road")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::CreatureDef* minstrel = game::GetContent().FindCreature("discordant_minstrel");
    const game::CreatureDef* paladin = game::GetContent().FindCreature("oathbroken_paladin");
    MV_CHECK(minstrel && paladin && minstrel->name == "Discordant Minstrel" && minstrel->level == paladin->level && minstrel->health == paladin->health);
    MV_CHECK(minstrel->xp == paladin->xp && minstrel->damageMin == paladin->damageMin && minstrel->damageMax == paladin->damageMax);
    MV_CHECK(minstrel->attackSeconds == paladin->attackSeconds && minstrel->aggroRange == paladin->aggroRange);
    Fight f;
    game::CreatureWorld::Prepare(f.character, f.fighter);
    const auto onFloor = [&] {
        int count = 0;
        for (const game::Creature& c : f.world.All()) {
            if (c.kind == "discordant_minstrel" && glm::distance(c.position, mainland::kTheatre) < mainland::kTheatreFloor) ++count;
        }
        return count;
    };
    std::uint32_t id = 0;
    for (const game::Creature& c : f.world.All()) if (c.kind == "discordant_minstrel") id = c.id;
    MV_CHECK(onFloor() == 10);
    for (int i = 0; i < 200 && !Has(f.own, game::EventType::PlayerHurt); ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(Has(f.own, game::EventType::PlayerHurt));
    MV_CHECK(onFloor() == 10);
    for (std::size_t i = 0; i + 1 < std::size(mainland::kPlayersRoad); ++i) {
        for (float t = 0.0f; t < 1.0f; t += 0.02f) {
            const glm::vec2 a = mainland::kPlayersRoad[i], b = mainland::kPlayersRoad[i + 1], p = glm::mix(a, b, t), q = p + glm::normalize(b - a);
            MV_CHECK(std::abs(mainland::Height(q.x, q.y) - mainland::Height(p.x, p.y)) < 0.3f && mainland::CoastDistance(p.x, p.y) > 12.0f);
        }
    }
}

MV_TEST("Kyron's Holding the Gate counts goblin kills up to eight, and the count survives the trip")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    game::Character c = game::NewCharacter();
    c.quests.SetStage("holding_the_gate", QuestStage::Active);
    game::Events own;
    for (int i = 0; i < 3; ++i) game::CreditKill(c, "goblin", &own);
    MV_CHECK(!c.quests.Find("holding_the_gate")->objectives[0].done && c.quests.Find("holding_the_gate")->objectives[0].progress == 3);
    MV_CHECK(!own.empty() && own.back().text == "Killed 3/8 Goblin Raiders" && own.back().type == game::EventType::QuestProgress);
    MV_CHECK(game::TrackedObjective(c, "holding_the_gate") == "Kill Goblin Raiders outside the castle. (3/8)");

    net::Progress got;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), got));
    MV_CHECK(got.character.quests.Find("holding_the_gate")->objectives[0].progress == 3);

    for (int i = 0; i < 6; ++i) game::CreditKill(c, "goblin", &own);
    MV_CHECK(c.quests.Find("holding_the_gate")->objectives[0].done && c.quests.Find("holding_the_gate")->objectives[0].progress == 8);
    MV_CHECK(game::QuestMarkerFor(c, "kyron") == "?");
}

MV_TEST("Goblins drop coins into the pouch and food into the bag; cooked food is eaten for health, raw food isn't")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    // Coins never take a bag slot.
    game::Character c = game::NewCharacter();
    game::Events events;
    MV_CHECK(game::GiveItem(c, "coins", 7, "", events) == 7 && c.coins == 7 && c.bag.FreeSlots() == Inventory::kSlots);
    MV_CHECK(c.bag.Add("coins", 3) == 0);
    net::Progress got;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), got) && got.character.coins == 7);

    // Kill enough goblins and the loot table turns up a bit of everything.
    Fight f;
    f.character.quests.SetStage("dressed_for_battle", QuestStage::Complete);
    f.character.gear.Set(EquipSlot::MainHand, "stone_sword");
    f.character.experience = Experience(100000); // strong enough not to die doing it
    std::uint32_t goblin = 0;
    for (const game::Creature& g : f.world.All()) {
        if (g.kind == "goblin") goblin = g.id;
    }
    for (int kills = 0; kills < 60; ++kills) {
        for (int i = 0; i < 400 && f.world.Find(goblin)->state == game::Creature::State::Dead; ++i) f.Step({0.0f, 0.0f}, 0.5f); // back again
        f.world.StartAttack(f.character, f.fighter, goblin, f.own);
        for (int i = 0; i < 2000 && f.world.Find(goblin)->state != game::Creature::State::Dead; ++i) {
            f.Step(f.world.Find(goblin)->position + glm::vec2(1.0f, 0.0f));
            f.fighter.health = f.fighter.maxHealth;
        }
        // Loot one thing at a time, then the rest.
        const game::Creature& corpse = *f.world.Find(goblin);
        if (game::CreatureWorld::CanLoot(1, corpse)) {
            const std::size_t before = corpse.loot.size();
            f.world.Loot(1, corpse.position, f.character, goblin, 0, f.own);
            MV_CHECK(corpse.loot.size() == before - 1);
            f.world.Loot(1, corpse.position, f.character, goblin, -1, f.own);
            MV_CHECK(corpse.loot.empty());
        }
    }
    net::LootContents sent{goblin, {{"coins", 7}, {"bread", 1}}}, gotLoot;
    MV_CHECK(net::Decode(net::Encode(sent), gotLoot) && gotLoot.creature == goblin && gotLoot.items.size() == 2 && gotLoot.items[0].count == 7);
    net::TakeLoot take;
    MV_CHECK(net::Decode(net::Encode(net::TakeLoot{goblin, -1}), take) && take.index == -1 && take.creature == goblin);
    MV_CHECK(f.character.coins > 0 && !f.character.bag.Has("coins"));
    MV_CHECK(f.character.bag.Has("bread") && f.character.bag.Has("raw_potato") && f.character.bag.Has("copper_ore"));

    // Eating: health back, one fewer in the bag; not at full health, and never raw.
    game::Character eater = game::NewCharacter();
    game::Fighter fighter;
    game::CreatureWorld::Prepare(eater, fighter);
    eater.bag.Add("bread", 2);
    eater.bag.Add("raw_potato", 1);
    MV_CHECK(!game::Eat(eater, fighter, 0, events) && eater.bag.Count("bread") == 2); // full health
    fighter.health = 5;
    MV_CHECK(game::Eat(eater, fighter, 0, events) && fighter.health == 11 && eater.bag.Count("bread") == 1);
    MV_CHECK(!game::Eat(eater, fighter, 1, events) && eater.bag.Has("raw_potato") && fighter.health == 11);
    MV_CHECK(events.back().text == "You can't eat that raw. It'll need cooking first.");
    net::EatItem eat;
    MV_CHECK(net::Decode(net::Encode(net::EatItem{3}), eat) && eat.bagSlot == 3);
}

MV_TEST("Creature files: mistakes are reported with the file and field")
{
    std::vector<std::string> errors;
    game::CreatureDef def;
    MV_CHECK(!game::ParseCreature(R"({ "id": "wolf", "name": "Wolf", "model": "dragon", "damage": [5, 2], "temper": "grumpy" })", "creatures/wolf.json",
        def, errors));
    MV_CHECK(Mentions(errors, "creatures/wolf.json: model:"));
    MV_CHECK(Mentions(errors, "creatures/wolf.json: damage:"));
    MV_CHECK(Mentions(errors, "creatures/wolf.json: temper:"));

    // A kill objective must name a creature that exists.
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors = {}));
    game::Content content = game::GetContent();
    content.quests[0].objectives[0].creature = "dragon";
    errors.clear();
    game::CheckContent(content, errors);
    MV_CHECK(Mentions(errors, "there's no creature called \"dragon\""));
}

MV_TEST("The Goblin General only turns up once his quest is taken, and players at different points in the story don't see each other there")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    game::Character before = game::NewCharacter();
    before.quests.SetStage("holding_the_gate", QuestStage::Complete);
    game::Character after = before;
    MV_CHECK(game::QuestMarkerFor(after, "kyron") == "!");
    MV_CHECK(!game::NpcPresent(before, "goblin_general"));
    MV_CHECK(game::QuestMarkerFor(before, "goblin_general").empty());
    after.quests.SetStage("the_dark_general", QuestStage::Active);
    MV_CHECK(game::NpcPresent(after, "goblin_general"));
    MV_CHECK(game::QuestMarkerFor(after, "goblin_general") == "?");

    const glm::vec2 general = game::FindNpc("goblin_general")->position;
    const glm::vec2 gate(0.0f, -40.0f);
    // Out by the general, the two are in different phases; at the gate they see each other again.
    MV_CHECK(!game::SamePhase(before, general, after, gate));
    MV_CHECK(!game::SamePhase(before, gate, after, general + glm::vec2(2.0f, 0.0f)));
    MV_CHECK(game::SamePhase(before, gate, after, gate + glm::vec2(5.0f, 0.0f)));
    MV_CHECK(game::SamePhase(after, general, after, general));

    game::Events events;
    game::FinishConversation(after, "goblin_general", events);
    MV_CHECK(after.quests.Stage("the_dark_general") == QuestStage::Complete);
}

MV_TEST("Kylia's Slay the Dark General: he's only there while the quest is under way, fights hard, and dies with a warning")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    const game::Creature* general = nullptr;
    for (const game::Creature& c : f.world.All()) {
        if (c.kind == "goblin_general") general = &c;
    }
    MV_CHECK(general != nullptr);
    const std::uint32_t id = general->id;
    f.character.quests.SetStage("holding_the_gate", QuestStage::Complete);
    f.character.quests.SetStage("the_dark_general", QuestStage::Complete);
    MV_CHECK(game::NpcPresent(f.character, "goblin_general")); // still standing there to talk to
    MV_CHECK(!f.world.CanSee(f.character, *general));
    MV_CHECK(game::QuestMarkerFor(f.character, "kylia") == "!");

    // A fresh recruit with bare fists doesn't stand a chance.
    f.character.quests.SetStage("slay_the_dark_general", QuestStage::Active);
    MV_CHECK(!game::NpcPresent(f.character, "goblin_general"));
    MV_CHECK(f.world.CanSee(f.character, *general));
    game::CreatureWorld::Prepare(f.character, f.fighter);
    MV_CHECK(f.world.StartAttack(f.character, f.fighter, id, f.own));
    for (int i = 0; i < 2000 && !f.died; ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(f.died);
    MV_CHECK(f.world.Find(id)->state != game::Creature::State::Dead);

    // A seasoned fighter wins, and hears his last words.
    f.character.experience = Experience(100000);
    f.fighter = {};
    game::CreatureWorld::Prepare(f.character, f.fighter);
    f.own.clear();
    MV_CHECK(f.world.StartAttack(f.character, f.fighter, id, f.own));
    for (int i = 0; i < 4000 && f.world.Find(id)->state != game::Creature::State::Dead; ++i) f.Step(f.world.Find(id)->position + glm::vec2(1.0f, 0.0f));
    MV_CHECK(f.world.Find(id)->state == game::Creature::State::Dead);
    const auto words = std::find_if(f.own.begin(), f.own.end(), [](const game::Event& e) { return e.type == game::EventType::CreatureSays; });
    MV_CHECK(words != f.own.end() && words->text.find("Chalzron") != std::string::npos);
    MV_CHECK(f.world.CanSee(f.character, *f.world.Find(id))); // his corpse, to loot

    // Once he's back for someone else, the one who killed him doesn't see him; Kylia waits for the news.
    for (int i = 0; i < 1000 && f.world.Find(id)->state == game::Creature::State::Dead; ++i) f.Step({0.0f, 0.0f});
    MV_CHECK(f.world.Find(id)->state != game::Creature::State::Dead);
    MV_CHECK(!f.world.CanSee(f.character, *f.world.Find(id)));
    MV_CHECK(game::QuestMarkerFor(f.character, "kylia") == "?");
    game::Events events;
    game::FinishConversation(f.character, "kylia", events);
    MV_CHECK(f.character.quests.Stage("slay_the_dark_general") == QuestStage::Complete);
    MV_CHECK(!f.world.CanSee(f.character, *f.world.Find(id)));
}

MV_TEST("Sir Aldwin's sparring bout beats you without killing you, and counts as the challenge")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    f.character.quests.SetStage("the_bladesworns_challenge", QuestStage::Active);
    std::uint32_t aldwin = 0;
    for (const game::Creature& c : f.world.All()) {
        if (c.kind == "aldwin_sparring") aldwin = c.id;
    }
    MV_CHECK(aldwin != 0 && f.world.CanSee(f.character, *f.world.Find(aldwin)));
    MV_CHECK(f.world.StartAttack(f.character, f.fighter, aldwin, f.own));
    for (int i = 0; i < 4000 && !f.character.quests.Find("the_bladesworns_challenge")->objectives[0].done; ++i) {
        f.Step(f.world.Find(aldwin)->position + glm::vec2(1.0f, 0.0f));
    }
    // Beaten, but on your feet: 1 health, the fight over, and the objective done.
    MV_CHECK(!f.died && !Has(f.own, game::EventType::PlayerDied));
    MV_CHECK(f.fighter.health == 1 && f.fighter.target == 0);
    MV_CHECK(f.character.quests.Find("the_bladesworns_challenge")->objectives[0].done);
    // He's gone from the ring now, and the man himself is back to hand it in to.
    MV_CHECK(!f.world.CanSee(f.character, *f.world.Find(aldwin)));
    MV_CHECK(game::NpcPresent(f.character, "sir_aldwin"));
}

MV_TEST("Morrigan makes you a Necromancer: robes on, mana, and Shadow Blast and Raise Dead to fight with")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    Fight f;
    // No class yet: no mana, no spells.
    f.Step({0.0f, 0.0f});
    MV_CHECK(game::ClassOf(f.character) == game::CharacterClass::None && f.fighter.maxMana == 0);
    MV_CHECK(!f.world.Cast(f.character, f.fighter, game::Spell::ShadowBlast, 1, f.own));

    // Karva sends you; Morrigan takes you on and dresses you.
    f.character.quests.SetStage("the_bladesworns_challenge", QuestStage::Complete);
    f.character.quests.SetStage("choosing_a_path", QuestStage::Active);
    game::Events events;
    game::FinishConversation(f.character, "morrigan", events);
    MV_CHECK(f.character.quests.Stage("choosing_a_path") == QuestStage::Complete);
    MV_CHECK(game::ClassOf(f.character) == game::CharacterClass::Necromancer);
    MV_CHECK(f.character.gear.In(EquipSlot::Chest) == "necromancer_robe" && f.character.gear.In(EquipSlot::MainHand) == "bone_staff");
    MV_CHECK(f.character.gear.In(EquipSlot::Back) == "necromancer_shroud" && !f.character.bag.Has("necromancer_hood"));
    MV_CHECK(game::KnownSpells(f.character).size() == 2);

    // Mana fills, and Shadow Blast hits a pig from range.
    std::uint32_t pig = 0;
    for (const game::Creature& c : f.world.All()) {
        if (c.kind == "pig" && pig == 0) pig = c.id;
    }
    const glm::vec2 near = f.world.Find(pig)->position + glm::vec2(8.0f, 0.0f);
    f.Step(near);
    MV_CHECK(f.fighter.maxMana > 0 && f.fighter.mana == f.fighter.maxMana);
    const int before = f.world.Find(pig)->health;
    MV_CHECK(f.world.Cast(f.character, f.fighter, game::Spell::ShadowBlast, pig, f.own));
    f.Step(near);
    MV_CHECK(f.world.Find(pig)->health < before || f.world.Find(pig)->state == game::Creature::State::Dead);
    MV_CHECK(f.fighter.mana == f.fighter.maxMana - game::GetSpell(game::Spell::ShadowBlast).mana);
    MV_CHECK(Has(f.everyone, game::EventType::SpellCast));
    // Not again straight away.
    f.own.clear();
    MV_CHECK(!f.world.Cast(f.character, f.fighter, game::Spell::ShadowBlast, pig, f.own));

    // Raise Dead: a skeleton rises beside you, can't be fought, and crumbles after a minute.
    for (int i = 0; i < 40; ++i) f.Step(near);
    MV_CHECK(f.world.Cast(f.character, f.fighter, game::Spell::RaiseDead, 0, f.own));
    f.Step(near);
    const auto minion = std::find_if(f.world.All().begin(), f.world.All().end(), [](const game::Creature& c) { return c.owner == 1; });
    MV_CHECK(minion != f.world.All().end());
    const std::uint32_t minionId = minion->id;
    game::Fighter other;
    MV_CHECK(!f.world.StartAttack(f.character, other, minionId, f.own));
    MV_CHECK(net::CreaturesFor(f.world, f.fighter, f.character, 1).creatures.size() == 71); // the pigs, the zombies, the rogues, the acolytes, the vampires, the ghosts, the Oathbroken, the minstrels, and it
    for (int i = 0; i < 1300; ++i) f.Step(near);
    MV_CHECK(f.world.Find(minionId) == nullptr);
}
