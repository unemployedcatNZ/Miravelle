#include "TestDatabase.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <format>
#include <random>
#include <stdexcept>

using namespace mv;

namespace {

// Pin a playable route independently of the prerequisite graph. Other branches can coexist.
constexpr const char* kRoute[] = {
    "report_for_duty", "help_carla", "logs_for_carla",
    "help_chum", "kill_pig", "meet_father_joshua",
    "speak_up", "meet_father_abraham", "keeping_the_peace",
    "help_at_the_mines", "goblin_rumours", "forged_in_stone",
    "dressed_for_battle", "holding_the_gate", "the_dark_general",
    "slay_the_dark_general", "brotherly_love", "fresh_from_the_lake",
    "supper_by_the_fire", "words_from_the_hill", "the_mage_in_the_woods",
    "he_did_not_stand_alone", "the_undying_king", "the_hero_returns",
    "find_the_mage", "the_king_across_the_sea", "the_keeper_of_the_stones",
    "a_word_with_the_tellers", "many_kinds_of_hero", "an_audience_with_the_queen",
    "what_ysolde_knows", "the_hidden_guild", "something_dark",
    "preparing_for_battle", "shadows_in_the_hollow", "word_to_the_keeper",
    "before_the_throne", "the_heroes_request", "the_guilds_trial",
    "the_bladesworns_challenge",
};

void Require(bool ok, const std::string& reason)
{
    if (!ok) throw std::runtime_error(reason);
}

int Count(const game::Events& events, game::EventType type, const std::string& id)
{
    return static_cast<int>(std::count_if(events.begin(), events.end(), [&](const auto& e) {
        return e.type == type && e.id == id;
    }));
}

std::int64_t Owned(const game::Character& c, const std::string& item)
{
    if (item == "coins") return c.coins;
    return c.bag.Count(item) + (c.gear.Wearing(item) ? 1 : 0);
}

struct Journey {
    Database& db;
    store::SavedCharacter saved;
    store::SaveHistory history;
    game::Character& c = saved.character;
    std::mt19937 random{35};
    std::string step = "character creation";
    game::CharacterClass choosing = game::CharacterClass::None; // whose trainer to go to, at the end of Choosing a Path

    void Reload()
    {
        ++saved.sequence;
        Require(history.Write(db, std::make_shared<const store::SavedCharacter>(saved)), "save failed");
        auto loaded = store::LoadCharacter(db, saved.id);
        Require(loaded.has_value(), "reload failed");
        Require(net::Encode(net::Progress{loaded->character}) == net::Encode(net::Progress{c}),
            "progress changed on reload");
        Require(loaded->position == saved.position, "position changed on reload");
        c = std::move(loaded->character);
        saved.position = loaded->position;
    }

    void Gather(const game::ObjectiveDef& o)
    {
        game::Events events, world;
        if (o.item == "logs" || o.item == "stone") {
            for (int n = 0; n < o.count && c.bag.Count(o.item) < o.count; ++n) {
                game::TreeField trees({{{3.0f, 0.0f, 0.0f}, 0.8f, o.item == "stone"}});
                game::Chopping chop;
                const glm::vec2 at{4.5f, 0.0f};
                Require(game::StartChopping(c, chop, trees, 0, at, events), "cannot gather " + o.item);
                for (int i = 0; i < 200 && chop.tree >= 0; ++i)
                    game::UpdateChopping(c, chop, trees, at, 0.5f, random, events, world);
            }
        } else if (o.item == "stone_bar") {
            game::Smelting smelt;
            const auto at = game::kSmelterPosition - glm::vec2(2, 0);
            Require(game::StartSmelting(c, smelt, at, events), "cannot smelt stone");
            for (int i = 0; i < 100 && smelt.active; ++i) game::UpdateSmelting(c, smelt, at, 0.5f, events);
        } else if (o.item == "raw_trout" || o.item == "cooked_trout") {
            game::Fishing fish;
            const auto at = game::FishingSpotNear(tutorial::kJettyEnd);
            Require(game::StartFishing(c, fish, at, events), "cannot fish at the lake");
            for (int i = 0; i < 400 && c.bag.Count("raw_trout") < o.count; ++i)
                game::UpdateFishing(c, fish, at, 0.5f, random, events);
            if (o.item == "cooked_trout") {
                game::Cooking cook;
                Require(game::StartCooking(c, cook, game::CookingSpot(), events), "cannot cook trout");
                for (int i = 0; i < 100 && cook.active; ++i)
                    game::UpdateCooking(c, cook, game::CookingSpot(), 0.5f, events);
            }
        }
        Require(c.bag.Count(o.item) >= o.count, std::format("need {} {}, have {}", o.count, o.item, c.bag.Count(o.item)));
    }

    void Wear(const std::string& item)
    {
        game::Events events;
        for (int i = 0; i < Inventory::kSlots; ++i) {
            if (c.bag.Slots()[i].item == item) {
                Require(game::Equip(c, i, events).status == game::TransferStatus::Applied, "cannot equip " + item);
                break;
            }
        }
        Require(c.gear.Wearing(item), "missing gear " + item);
    }

    int HealingAvailable() const
    {
        int total = 0;
        for (const auto& slot : c.bag.Slots()) {
            if (const auto* item = FindItem(slot.item)) total += item->heals * slot.count;
        }
        return total;
    }

    void Fight(const std::string& creature, bool sparring = false, bool skills = false)
    {
        const auto& spawns = game::TutorialSpawns();
        const auto it = std::find_if(spawns.begin(), spawns.end(), [&](const auto& s) { return s.creature == creature; });
        Require(it != spawns.end() && it->count > 0, "missing spawn " + creature);
        // Isolate one encounter at a time, keeping the shipped phase and visibility rules.
        auto spawn = *it;
        spawn.count = 1;
        game::CreatureWorld world;
        world.Populate({spawn}, random);
        Require(world.All().size() == 1, "failed to spawn " + creature);
        const auto& foe = world.All().front();
        Require(world.CanSee(c, foe), "cannot see " + creature);
        game::Fighter fighter;
        game::CreatureWorld::Prepare(c, fighter);
        game::Events own, everyone;
        Require(world.StartAttack(c, fighter, foe.id, own), "cannot attack " + creature);
        std::vector<game::CreatureWorld::Combatant> players(1);
        for (int i = 0; i < 4000 && fighter.target != 0; ++i) {
            if (skills) {
                const game::SpellDef& strike = game::GetSpell(game::KnownSpells(c).front());
                if (fighter.globalCooldown <= 0 && fighter.cooldowns[static_cast<int>(strike.id)] <= 0 && fighter.mana >= strike.mana)
                    Require(world.Cast(c, fighter, strike.id, foe.id, own), std::string("cannot use ") + strike.name);
            }
            players[0] = {1, foe.position + glm::vec2(1, 0), &c, &fighter};
            world.Update(0.05f, players, random, everyone);
            Require(!players[0].died, "died fighting " + creature);
            if (foe.state == game::Creature::State::Dead) break;
            if (!sparring && fighter.health <= fighter.maxHealth / 2) {
                for (int slot = 0; slot < Inventory::kSlots; ++slot) {
                    const auto* food = FindItem(c.bag.Slots()[slot].item);
                    if (food && food->Edible() && game::Eat(c, fighter, slot, own)) break;
                }
            }
        }
        if (!sparring)
            Require(foe.state == game::Creature::State::Dead, "failed to kill " + creature);
    }

    void Objective(const game::ObjectiveDef& o)
    {
        game::Events events;
        using Type = game::ObjectiveDef::Type;
        switch (o.type) {
        case Type::TurnIn: break;
        case Type::HaveItem: Gather(o); break;
        case Type::Chat: Require(game::CanChat(c) && game::CreditChat(c), "chat unavailable or not credited"); break;
        case Type::OpenReports:
            Require(game::CanReport(c) && game::CreditOpenReports(c), "reports unavailable or not credited");
            break;
        case Type::WearItem:
            Wear(o.item);
            break;
        case Type::Examine: {
            const auto* target = game::FindExaminable(o.thing);
            Require(target && game::CanExamine(c, *target) && game::Examine(c, o.thing, target->standAt, events),
                "cannot examine " + o.thing);
            break;
        }
        case Type::Kill:
        case Type::LoseTo:
            for (int i = 0; i < o.count; ++i) {
                Fight(o.creature, o.type == Type::LoseTo, o.withSkills);
                if (i == 0 && o.count > 1) Reload();
            }
            break;
        }
    }

    void Visit(const std::string& npc)
    {
        Require(game::NpcPresent(c, npc), "NPC unavailable: " + npc);
        const auto pos = game::FindNpc(npc)->position;
        Require(!game::WrongLand(c, pos, {}), "NPC in wrong land: " + npc);
        saved.position = glm::vec3(pos.x, 0, pos.y);
    }

    void Accept(const game::QuestDef& q)
    {
        Visit(q.giver);
        for (const auto& prerequisite : q.requiresQuests)
            Require(c.quests.Stage(prerequisite) == QuestStage::Complete, "missing prerequisite " + prerequisite);
        Require(c.experience.Level() >= q.requiresLevel, std::format("requires level {}", q.requiresLevel));
        Require(c.quests.Stage(q.id) == QuestStage::NotStarted, "quest already started or skipped");
        Require(game::QuestMarkerFor(c, q.giver) == "!" && !q.offer.empty() && game::DialogueFor(c, q.giver) == q.offer,
            "missing offer at " + q.giver);
        game::Events events;
        game::FinishConversation(c, q.giver, events);
        Require(Count(events, game::EventType::QuestStarted, q.id) == 1 && c.quests.Stage(q.id) == QuestStage::Active,
            "quest did not start at " + q.giver);
        if (q.id == "slay_the_dark_general" || q.id == "the_bladesworns_challenge") {
            Reload();
            const std::string opponent = q.id == "slay_the_dark_general" ? "goblin_general" : "sir_aldwin";
            Require(!game::NpcPresent(c, opponent), "still present as a friendly NPC during combat: " + opponent);
        }
        if (q.id == game::kBurnedQuest) {
            Reload();
            Require(game::WorldBurned(c) && !game::NpcPresent(c, "kylia") && !game::NpcPresent(c, "sebridon"),
                "burned island phase missing");
        }
        if (q.id == game::kMainlandQuest) {
            const auto arrival = game::WrongLand(c, game::FindNpc(q.giver)->position, {});
            Require(arrival.has_value(), "mainland transfer unavailable");
            saved.position = glm::vec3(arrival->x, 0, arrival->y);
            Reload();
            Require(game::OnMainland(c) && !game::WrongLand(c, {saved.position->x, saved.position->z}, {}),
                "mainland arrival lost on reload");
        }
    }

    void HandIn(const game::QuestDef& q)
    {
        // A quest with paths is handed in to whoever teaches the one they're after.
        const auto path = std::find_if(q.paths.begin(), q.paths.end(), [&](const auto& p) { return p.teaches == choosing; });
        const auto it = std::find_if(q.turnIns.begin(), q.turnIns.end(), [&](const auto& id) {
            return game::NpcPresent(c, id) && (q.paths.empty() || (path != q.paths.end() && path->trainer == id));
        });
        Require(it != q.turnIns.end(), "no available hand-in NPC, expected " + q.turnIn);
        const auto& npc = *it;
        Visit(npc);
        Reload();
        Require(game::NpcPresent(c, npc) && game::QuestMarkerFor(c, npc) == "?", "missing hand-in at " + npc);
        const auto& pages = q.paths.empty() ? q.turnInPages : path->pages;
        Require(!pages.empty() && game::DialogueFor(c, npc) == pages, "wrong hand-in dialogue at " + npc);
        const auto before = c;
        game::Events events;
        game::FinishConversation(c, npc, events);
        Require(Count(events, game::EventType::QuestCompleted, q.id) == 1 && c.quests.Stage(q.id) == QuestStage::Complete,
            "hand-in failed at " + npc + (events.empty() ? "" : " " + events.back().text));
        step = "rewards after hand-in at " + npc;
        Reload();
        Require(c.experience.Total() == before.experience.Total() + q.xpReward, std::format("expected {} XP", q.xpReward));

        // A second conversation can legitimately start the next quest. Probe it on a copy.
        auto replay = c;
        events.clear();
        game::FinishConversation(replay, npc, events);
        Require(Count(events, game::EventType::QuestCompleted, q.id) == 0 &&
            replay.experience.Total() == c.experience.Total() && replay.coins == c.coins, "repeat completion or payout");
        auto check = [&](const std::string& item, int count) {
            Require(Owned(c, item) == Owned(before, item) + count, std::format("expected {} {}", count, item));
            Require(Owned(replay, item) == Owned(c, item), "repeat reward " + item);
        };
        for (const auto& r : q.itemRewards) check(r.item, r.count);
        for (const auto& a : q.onComplete)
            if (a.what == game::Action::Do::GiveItem) check(a.item, a.count);
        if (!q.paths.empty()) {
            for (const auto& r : path->itemRewards) {
                check(r.item, r.count);
                Require(c.gear.Wearing(r.item), "not equipped: " + r.item);
            }
            Require(game::ClassOf(c) == choosing && game::KnownSpells(c).size() == 2, "class or skills missing");
        }
        if (q.id == "preparing_for_battle") Wear("wardweave_cloak");
        if (q.id == game::kToolbeltQuest) Require(game::HasToolbelt(c), "toolbelt locked");
        if (q.id == game::kBankQuest) Require(game::HasBank(c), "bank locked");
    }

    void Play(const std::string& id)
    {
        step = "offer";
        const auto* q = game::GetContent().FindQuest(id);
        Require(q != nullptr, "missing definition");
        if (id == "slay_the_dark_general") {
            // Kylia advises bringing food. Eight raiders don't always drop enough.
            step = "stocking up on food before the General";
            for (int i = 0; i < 50 && HealingAvailable() < 35; ++i) Fight("goblin");
            step = "offer";
        }
        Accept(*q);
        for (std::size_t i = 0; i < q->objectives.size(); ++i) {
            const auto& o = q->objectives[i];
            if (o.type == game::ObjectiveDef::Type::TurnIn) continue;
            step = o.id + " " + o.text;
            Objective(o);
            const auto* quest = c.quests.Find(id);
            Require(quest && i < quest->objectives.size() && quest->objectives[i].done,
                "objective not credited: " + game::TrackedObjective(c, id));
        }
        step = "hand-in";
        HandIn(*q);
    }
};

} // namespace

MV_TEST("Main quest journey from a new character through every class's own quest survives database reloads")
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    if (!test::ResetDatabase(db)) return test::ReportFailure(__FILE__, __LINE__, "test database setup failed");
    const auto account = store::CreateAccount(db, "journey@example.invalid", "journey test password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    auto saved = store::LoadCharacter(db, id);
    if (!saved || store::ClaimCharacter(db, id, &saved->session) != store::Admission::Claimed)
        return test::ReportFailure(__FILE__, __LINE__, "could not create and claim fresh character");
    Journey journey{db, std::move(*saved)};
    const auto play = [&](const std::string& quest) {
        try {
            journey.Play(quest);
            return true;
        } catch (const std::exception& e) {
            test::ReportFailure(__FILE__, __LINE__, std::format("blocked quest {} ({}) / {}: {}", quest, game::ClassName(journey.choosing), journey.step, e.what()));
            return false;
        }
    };
    for (const auto* quest : kRoute) {
        if (!play(quest)) return;
    }
    // From here the road forks: each class in turn, from the same place.
    const game::Character undecided = journey.c;
    for (const auto& path : game::GetContent().FindQuest(game::kPathQuest)->paths) {
        journey.c = undecided;
        journey.choosing = path.teaches;
        const auto& quests = game::GetContent().quests;
        const auto own = std::find_if(quests.begin(), quests.end(), [&](const auto& q) { return q.requiresClass == path.teaches; });
        MV_CHECK(own != quests.end());
        if (own == quests.end() || !play(game::kPathQuest)) return;
        if (!play(own->id)) return;
    }
}
