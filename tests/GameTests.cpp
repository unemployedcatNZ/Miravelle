#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Reports.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Activities.h"

#include "WorldServer.h"

#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <limits>
#include <functional>
#include <thread>

using namespace mv;

namespace {

bool Has(const game::Events& events, game::EventType type, const std::string& id = {})
{
    for (const game::Event& e : events) {
        if (e.type == type && (id.empty() || e.id == id)) return true;
    }
    return false;
}

game::TreeField OneTree()
{
    return game::TreeField({{{3.0f, 0.0f, 0.0f}, 0.3f}});
}

// Chops until something stops it (at most ~10 s). Returns the events.
game::Events ChopAway(game::Character& c, game::Chopping& chop, game::TreeField& trees, glm::vec2 at, game::Events& world)
{
    std::mt19937 random(7);
    game::Events own;
    for (int i = 0; i < 200 && chop.tree >= 0; ++i) {
        game::UpdateChopping(c, chop, trees, at, 0.05f, random, own, world);
    }
    return own;
}

} // namespace

MV_TEST("The tutorial quests play through from Kyron to Carla")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    MV_CHECK(game::QuestMarkerFor(c, "kyron") == "!");
    game::FinishConversation(c, "carla", events); // too early: nothing happens
    MV_CHECK(events.empty());

    game::FinishConversation(c, "kyron", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "report_for_duty") && game::QuestMarkerFor(c, "kylia") == "?");
    events.clear();
    game::FinishConversation(c, "kylia", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "report_for_duty") && c.experience.Total() == 100);
    // Kylia then sends us to Carla: a short errand of its own, worth a little experience.
    MV_CHECK(game::QuestMarkerFor(c, "kylia") == "!");
    events.clear();
    game::FinishConversation(c, "carla", events); // not sent yet: nothing happens
    MV_CHECK(events.empty());
    game::FinishConversation(c, "kylia", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "help_carla") && game::QuestMarkerFor(c, "carla") == "?");
    events.clear();
    game::FinishConversation(c, "carla", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "help_carla") && c.experience.Total() == 115);
    MV_CHECK(game::QuestMarkerFor(c, "carla") == "!"); // and she has work for us straight away
    events.clear();
    game::FinishConversation(c, "carla", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "logs_for_carla") && Has(events, game::EventType::ItemReceived, "stone_axe"));
    MV_CHECK(Has(events, game::EventType::SkillUnlocked, "lumbering") && c.bag.Has("stone_axe"));

    // Back to Carla without logs: still waiting.
    events.clear();
    game::FinishConversation(c, "carla", events);
    MV_CHECK(events.empty() && c.quests.Stage("logs_for_carla") == QuestStage::Active);

    game::TreeField trees = OneTree();
    game::Chopping chop;
    // An axe in the bag is enough to chop with, and so is one in hand.
    MV_CHECK(game::StartChopping(c, chop, trees, 0, {4.2f, 0.0f}, events));
    chop = {};
    MV_CHECK(game::Equip(c, 0, events) && game::HoldingAxe(c) && !c.bag.Has("stone_axe"));
    MV_CHECK(game::StartChopping(c, chop, trees, 0, {4.2f, 0.0f}, events));
    game::Events world;
    const game::Events own = ChopAway(c, chop, trees, {4.2f, 0.0f}, world);
    MV_CHECK(Has(world, game::EventType::TreeFelled) && !trees.Standing(0));
    MV_CHECK(Has(own, game::EventType::ItemReceived, "logs") && Has(own, game::EventType::SkillExperience, "lumbering"));
    MV_CHECK(c.bag.Count("logs") == 1 && c.skills.Find("lumbering")->xp.Total() == game::kXpPerLog);
    MV_CHECK(c.quests.Find("logs_for_carla")->objectives[0].done && game::QuestMarkerFor(c, "carla") == "?");

    events.clear();
    game::FinishConversation(c, "carla", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "logs_for_carla"));
    MV_CHECK(c.experience.Total() == 265 && !c.bag.Has("logs") && game::HoldingAxe(c));

    // Then Carla sends us to Chum at the pig pen: another small errand.
    MV_CHECK(game::QuestMarkerFor(c, "carla") == "!");
    events.clear();
    game::FinishConversation(c, "carla", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "help_chum") && game::QuestMarkerFor(c, "chum") == "?");
    events.clear();
    game::FinishConversation(c, "chum", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "help_chum") && c.experience.Total() == 275);

    // And Chum has a pig that needs killing.
    MV_CHECK(game::QuestMarkerFor(c, "chum") == "!");
    events.clear();
    game::FinishConversation(c, "chum", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "kill_pig") && game::QuestMarkerFor(c, "chum").empty());
    game::CreditKill(c, "pig");
    MV_CHECK(game::QuestMarkerFor(c, "chum") == "?");
    events.clear();
    game::FinishConversation(c, "chum", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "kill_pig") && c.experience.Total() == 305);

    // Then Chum sends us up the hill to meet Father Joshua.
    MV_CHECK(game::QuestMarkerFor(c, "chum") == "!");
    events.clear();
    game::FinishConversation(c, "chum", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "meet_father_joshua") && game::QuestMarkerFor(c, "father_joshua") == "?");
    events.clear();
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "meet_father_joshua") && c.experience.Total() == 345);

    // Father Joshua asks us to speak up: the chat box opens with the quest, and saying anything ticks it off.
    MV_CHECK(!game::CanChat(c) && game::QuestMarkerFor(c, "father_joshua") == "!");
    events.clear();
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "speak_up") && game::CanChat(c));
    MV_CHECK(game::QuestMarkerFor(c, "father_joshua").empty());
    MV_CHECK(game::CreditChat(c) && !game::CreditChat(c));
    MV_CHECK(game::QuestMarkerFor(c, "father_joshua") == "?");
    events.clear();
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "speak_up") && c.experience.Total() == 385 && game::CanChat(c));

    // Then he sends us down to the village chapel, to Father Abraham.
    MV_CHECK(game::QuestMarkerFor(c, "father_joshua") == "!");
    events.clear();
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "meet_father_abraham") && game::QuestMarkerFor(c, "father_abraham") == "?");
    events.clear();
    game::FinishConversation(c, "father_abraham", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "meet_father_abraham") && c.experience.Total() == 435);

    // Abraham can be asked about Chalzron before he gives Keeping the Peace, which opens up reporting players.
    MV_CHECK(game::QuestMarkerFor(c, "father_abraham") == "!" && !game::CanReport(c));
    const std::vector<game::QuestQuestion> questions = game::QuestionsFor(c, "father_abraham");
    MV_CHECK(questions.size() == 1 && questions[0].ask == "Ask about Chalzron" && !questions[0].pages.empty());
    events.clear();
    game::FinishConversation(c, "father_abraham", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "keeping_the_peace") && game::CanReport(c));
    MV_CHECK(game::QuestionsFor(c, "father_abraham").empty()); // only while it's on offer
    MV_CHECK(game::QuestMarkerFor(c, "father_abraham").empty());
    MV_CHECK(game::CreditOpenReports(c) && !game::CreditOpenReports(c));
    MV_CHECK(game::QuestMarkerFor(c, "father_abraham") == "?");
    events.clear();
    game::FinishConversation(c, "father_abraham", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "keeping_the_peace") && c.experience.Total() == 495 && game::CanReport(c));
    // Father Abraham sends us down to Sam at the old mine.
    MV_CHECK(game::QuestMarkerFor(c, "father_abraham") == "!");
    events.clear();
    game::FinishConversation(c, "father_abraham", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "help_at_the_mines") && game::QuestMarkerFor(c, "sam") == "?");
    events.clear();
    game::FinishConversation(c, "sam", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "help_at_the_mines") && c.experience.Total() == 545);
    // Sam hands over a pickaxe and wants four stone mined, then word taken to Kylia. The stone is kept.
    MV_CHECK(game::QuestMarkerFor(c, "sam") == "!");
    events.clear();
    game::FinishConversation(c, "sam", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "goblin_rumours") && c.bag.Has("stone_pickaxe"));
    MV_CHECK(Has(events, game::EventType::SkillUnlocked, "mining") && game::QuestMarkerFor(c, "kylia").empty());
    game::TreeField rocks({{{3.0f, 0.0f, 0.0f}, 0.8f, true}});
    for (int i = 0; i < 4; ++i) {
        game::Chopping mine;
        events.clear();
        MV_CHECK(game::StartChopping(c, mine, rocks, 0, {4.5f, 0.0f}, events));
        game::Events world;
        events = ChopAway(c, mine, rocks, {4.5f, 0.0f}, world);
        MV_CHECK(Has(world, game::EventType::TreeFelled) && Has(events, game::EventType::SkillExperience, "mining"));
        rocks.SetStanding(0);
        if (i == 1) MV_CHECK(game::TrackedObjective(c, "goblin_rumours").ends_with("(2/4)"));
    }
    MV_CHECK(c.bag.Count("stone") == 4 && !c.bag.Has("logs") && game::QuestMarkerFor(c, "kylia") == "?");
    events.clear();
    game::FinishConversation(c, "kylia", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "goblin_rumours") && c.bag.Count("stone") == 4);
    // Jones at the smelter: the stone becomes bars, and the bars become a set of stone gear.
    MV_CHECK(game::QuestMarkerFor(c, "jones") == "!");
    events.clear();
    game::FinishConversation(c, "jones", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "forged_in_stone"));
    game::Smelting smelt;
    MV_CHECK(!game::StartSmelting(c, smelt, game::kSmelterPosition + glm::vec2(10.0f, 0.0f), events));
    const glm::vec2 atSmelter = game::kSmelterPosition + glm::vec2(-2.0f, 0.0f);
    MV_CHECK(game::StartSmelting(c, smelt, atSmelter, events));
    events.clear();
    for (int i = 0; i < 100 && smelt.active; ++i) game::UpdateSmelting(c, smelt, atSmelter, 0.5f, events);
    MV_CHECK(!smelt.active && Has(events, game::EventType::SmeltStopped) && !c.bag.Has("stone") && c.bag.Count("stone_bar") == 4);
    MV_CHECK(game::QuestMarkerFor(c, "jones") == "?");
    events.clear();
    game::FinishConversation(c, "jones", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "forged_in_stone") && !c.bag.Has("stone_bar"));
    for (const char* item : {"stone_helmet", "stone_platebody", "stone_platelegs", "stone_sword"}) {
        MV_CHECK(c.bag.Has(item));
        for (int slot = 0; slot < Inventory::kSlots; ++slot) {
            if (c.bag.Slots()[static_cast<std::size_t>(slot)].item == item) {
                game::Equip(c, slot, events);
                break;
            }
        }
    }
    MV_CHECK(c.gear.In(EquipSlot::MainHand) == "stone_sword" && game::Armour(c) == 4);
    MV_CHECK(game::PlayerDamage(c).y >= 6);
    {
        const game::ShownGear shown = game::UnpackGear(game::PackGear(c));
        MV_CHECK(shown.helmet && shown.platebody && shown.platelegs && shown.hand == game::GearHand::Sword);
        net::Snapshot snap{7, {{.id = 3, .gear = game::PackGear(c)}}}, back;
        MV_CHECK(net::Decode(net::Encode(snap), back) && back.entities.size() == 1 && back.entities[0].gear == game::PackGear(c));
    }
    // Kylia wants it worn: taking a piece off undoes that objective.
    MV_CHECK(game::QuestMarkerFor(c, "kylia") == "!");
    events.clear();
    game::FinishConversation(c, "kylia", events);
    MV_CHECK(Has(events, game::EventType::QuestStarted, "dressed_for_battle") && game::QuestMarkerFor(c, "kylia") == "?");
    MV_CHECK(game::Unequip(c, EquipSlot::Head, events) && game::QuestMarkerFor(c, "kylia") != "?");
    for (int slot = 0; slot < Inventory::kSlots; ++slot) {
        if (c.bag.Slots()[static_cast<std::size_t>(slot)].item == "stone_helmet") game::Equip(c, slot, events);
    }
    events.clear();
    game::FinishConversation(c, "kylia", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "dressed_for_battle"));
}

MV_TEST("Dropped items lie on the ground to be picked up again, until they vanish")
{
    game::Character c = game::NewCharacter();
    c.bag.Add("stone", 3);
    c.bag.Add("stone_axe");
    game::Events events;
    game::GroundItems ground;
    MV_CHECK(game::DropItem(c, 0, {1, 0, 1}, ground, events) && !c.bag.Has("stone") && c.bag.Has("stone_axe") && ground.items.size() == 1);
    MV_CHECK(!events.empty() && events.back().text == "You drop 3 Stone.");
    MV_CHECK(!game::DropItem(c, 0, {}, ground, events) && !game::DropItem(c, 99, {}, ground, events));
    MV_CHECK(!game::PickUp(c, ground, ground.items[0].id, {9, 9}, events));
    MV_CHECK(game::PickUp(c, ground, ground.items[0].id, {1, 1.5f}, events) && c.bag.Count("stone") == 3 && ground.items.empty());
    game::DropItem(c, 0, {}, ground, events);
    MV_CHECK(!ground.Update(10.0f) && ground.Update(game::GroundItems::kLifetime));
    net::DropItem decoded;
    MV_CHECK(net::Decode(net::Encode(net::DropItem{1}), decoded) && decoded.bagSlot == 1);
}

MV_TEST("Rocks need a pickaxe, not an axe")
{
    game::Character c = game::NewCharacter();
    c.bag.Add("stone_axe");
    game::TreeField rocks({{{3.0f, 0.0f, 0.0f}, 0.8f, true}});
    game::Chopping mine;
    game::Events events;
    MV_CHECK(!game::StartChopping(c, mine, rocks, 0, {4.5f, 0.0f}, events));
    c.bag.Add("stone_pickaxe");
    MV_CHECK(game::StartChopping(c, mine, rocks, 0, {4.5f, 0.0f}, events));
}

MV_TEST("Report descriptions are tidied and kept short")
{
    MV_CHECK(game::CleanReportText("  they   kept\nshouting  ") == "they kept shouting");
    MV_CHECK(game::CleanReportText(std::string(900, 'a')).size() == game::kMaxReportLength);
    MV_CHECK(std::string(game::ReportCategoryName(game::ReportCategory::Other)) == "Other");
    MV_CHECK(std::string(game::ReportStatusName(game::ReportStatus::InReview)) == "In review");
}

MV_TEST("Abandoning a quest resets it and hands back what it gave")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    MV_CHECK(!game::AbandonQuest(c, "logs_for_carla", events)); // not taken yet
    c.quests.SetStage("help_carla", QuestStage::Complete);
    game::FinishConversation(c, "carla", events);
    MV_CHECK(c.quests.Stage("logs_for_carla") == QuestStage::Active && game::HasAxe(c));
    // Even with the axe in hand, it goes back.
    for (int slot = 0; slot < Inventory::kSlots; ++slot) {
        if (c.bag.Slots()[static_cast<std::size_t>(slot)].item == "stone_axe") game::Equip(c, slot, events);
    }
    MV_CHECK(game::HoldingAxe(c));
    events.clear();
    MV_CHECK(game::AbandonQuest(c, "logs_for_carla", events));
    MV_CHECK(Has(events, game::EventType::QuestAbandoned, "logs_for_carla"));
    MV_CHECK(c.quests.Stage("logs_for_carla") == QuestStage::NotStarted && !game::HasAxe(c));
    MV_CHECK(game::QuestMarkerFor(c, "carla") == "!");
    // Taking it up again gives one axe, not two.
    game::FinishConversation(c, "carla", events);
    MV_CHECK(c.quests.Stage("logs_for_carla") == QuestStage::Active && c.bag.Count("stone_axe") == 1);
    // Finished quests can't be abandoned.
    MV_CHECK(!game::AbandonQuest(c, "help_carla", events));
}

MV_TEST("Kylia sends you to Tobin, who gives you a rod and has you catch five trout")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    c.quests.SetStage("slay_the_dark_general", QuestStage::Complete);
    game::FinishConversation(c, "kylia", events);
    MV_CHECK(c.quests.Stage("brotherly_love") == QuestStage::Active && game::QuestMarkerFor(c, "tobin") == "?");
    const glm::vec2 jetty = game::FishingSpotNear(tutorial::kLakeCenter + glm::vec2(0.0f, 40.0f)); // a spot on the bank
    game::Fishing fish;
    MV_CHECK(!game::StartFishing(c, fish, jetty, events)); // can't fish yet
    game::FinishConversation(c, "tobin", events);
    MV_CHECK(c.quests.Stage("brotherly_love") == QuestStage::Complete);
    game::FinishConversation(c, "tobin", events);
    MV_CHECK(c.quests.Stage("fresh_from_the_lake") == QuestStage::Active && c.bag.Has("fishing_rod"));
    // Only at the water's edge.
    MV_CHECK(game::AtFishingWater(jetty) && !game::AtFishingWater(tutorial::kLakeCenter + glm::vec2(30.0f, 0.0f)));
    MV_CHECK(!game::StartFishing(c, fish, tutorial::kLakeCenter + glm::vec2(30.0f, 0.0f), events));
    // Not from the jetty: a click on the water by it sends you along the bank instead.
    MV_CHECK(!game::AtFishingWater(tutorial::kJettyEnd));
    const glm::vec2 byJetty = game::FishingSpotNear(tutorial::kJettyEnd);
    MV_CHECK(game::AtFishingWater(byJetty) && glm::distance(byJetty, tutorial::kJettyEnd) > 2.0f);
    MV_CHECK(game::StartFishing(c, fish, jetty, events));
    std::mt19937 random(7);
    events.clear();
    for (int i = 0; i < 400 && c.bag.Count("raw_trout") < 5; ++i) game::UpdateFishing(c, fish, jetty, 0.5f, random, events);
    MV_CHECK(c.bag.Count("raw_trout") == 5 && Has(events, game::EventType::SkillExperience, "fishing"));
    MV_CHECK(game::QuestMarkerFor(c, "tobin") == "?");
    // Walking away reels the line in.
    game::UpdateFishing(c, fish, tutorial::kLakeCenter + glm::vec2(30.0f, 0.0f), 0.5f, random, events);
    MV_CHECK(!fish.active && Has(events, game::EventType::FishStopped));
    events.clear();
    game::FinishConversation(c, "tobin", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "fresh_from_the_lake") && !c.bag.Has("raw_trout") && c.bag.Has("fishing_rod"));
    // Rona: five more, cooked over her fire.
    MV_CHECK(game::QuestMarkerFor(c, "rona") == "!");
    game::FinishConversation(c, "rona", events);
    MV_CHECK(c.quests.Stage("supper_by_the_fire") == QuestStage::Active);
    MV_CHECK(game::StartFishing(c, fish, jetty, events));
    for (int i = 0; i < 400 && c.bag.Count("raw_trout") < 5; ++i) game::UpdateFishing(c, fish, jetty, 0.5f, random, events);
    game::Cooking cook;
    MV_CHECK(!game::StartCooking(c, cook, jetty, events)); // too far from the fire
    const glm::vec2 fire = game::CookingSpot();
    MV_CHECK(glm::distance(fire, tutorial::FishermansFire()) <= game::kCookReach);
    MV_CHECK(game::StartCooking(c, cook, fire, events));
    events.clear();
    for (int i = 0; i < 100 && cook.active; ++i) game::UpdateCooking(c, cook, fire, 0.5f, events);
    MV_CHECK(!cook.active && c.bag.Count("cooked_trout") == 5 && !c.bag.Has("raw_trout") && Has(events, game::EventType::SkillExperience, "cooking"));
    MV_CHECK(game::QuestMarkerFor(c, "rona") == "?");
    events.clear();
    game::FinishConversation(c, "rona", events);
    MV_CHECK(Has(events, game::EventType::QuestCompleted, "supper_by_the_fire") && c.bag.Count("cooked_trout") == 5);
    // Tobin sends you up the hill to Father Joshua, who sends you on to the mage.
    game::FinishConversation(c, "tobin", events);
    MV_CHECK(c.quests.Stage("words_from_the_hill") == QuestStage::Active);
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(c.quests.Stage("words_from_the_hill") == QuestStage::Complete);
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(c.quests.Stage("the_mage_in_the_woods") == QuestStage::Active && game::QuestMarkerFor(c, "sebridon") == "?");
    game::FinishConversation(c, "sebridon", events);
    MV_CHECK(c.quests.Stage("the_mage_in_the_woods") == QuestStage::Complete);
    // The mage sends you to the guild: the statue gives the hero's name, and Father Joshua owns up to it.
    game::FinishConversation(c, "sebridon", events);
    MV_CHECK(c.quests.Stage("he_did_not_stand_alone") == QuestStage::Active);
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(c.quests.Stage("he_did_not_stand_alone") == QuestStage::Active); // not until you've seen the statue
    const game::Examinable* statue = game::FindExaminable("hero_statue");
    MV_CHECK(statue != nullptr);
    MV_CHECK(!game::Examine(c, "hero_statue", statue->position + glm::vec2(0.0f, 20.0f), events)); // too far away
    events.clear();
    MV_CHECK(game::Examine(c, "hero_statue", statue->standAt, events));
    MV_CHECK(Has(events, game::EventType::QuestProgress) && game::QuestMarkerFor(c, "father_joshua") == "?");
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(c.quests.Stage("he_did_not_stand_alone") == QuestStage::Complete);
    // Joshua leaves the monastery and is waiting at the guild as the king he was.
    MV_CHECK(game::NpcPresent(c, "father_joshua") && !game::NpcPresent(c, "king_joshua"));
    game::FinishConversation(c, "father_joshua", events);
    MV_CHECK(c.quests.Stage("the_undying_king") == QuestStage::Active);
    MV_CHECK(!game::NpcPresent(c, "father_joshua") && game::NpcPresent(c, "king_joshua") && game::QuestMarkerFor(c, "king_joshua") == "?");
    game::FinishConversation(c, "king_joshua", events);
    MV_CHECK(c.quests.Stage("the_undying_king") == QuestStage::Complete && game::NpcPresent(c, "king_joshua"));

    // He sends you back to Kylia: and Velthymyr has burned, everyone on it dead, seen only by those who've got this far.
    const game::Character before = c;
    MV_CHECK(game::QuestMarkerFor(c, "king_joshua") == "!" && !game::WorldBurned(c));
    game::FinishConversation(c, "king_joshua", events);
    MV_CHECK(c.quests.Stage("the_hero_returns") == QuestStage::Active && game::WorldBurned(c));
    MV_CHECK(!game::NpcPresent(c, "kylia") && game::NpcDead(c, "kylia") && game::NpcDead(c, "tobin") && game::NpcDead(c, "rona"));
    MV_CHECK(game::NpcPresent(c, "king_joshua") && !game::NpcDead(c, "king_joshua"));
    MV_CHECK(!game::SamePhase(c, {0.0f, -40.0f}, before, {-100.0f, -40.0f}) && game::SamePhase(c, {0.0f, -40.0f}, c, {-100.0f, -40.0f}));
    const game::Examinable* body = game::FindExaminable("kylia_body");
    MV_CHECK(body && game::CanExamine(c, *body) && !game::CanExamine(before, *body));
    game::Character early = before;
    MV_CHECK(!game::Examine(early, "kylia_body", body->standAt, events)); // nobody has died yet
    MV_CHECK(game::Examine(c, "kylia_body", body->standAt, events) && game::QuestMarkerFor(c, "king_joshua") == "?");
    game::FinishConversation(c, "king_joshua", events);
    MV_CHECK(c.quests.Stage("the_hero_returns") == QuestStage::Complete && game::WorldBurned(c));

    // He sends you to find Sebridon: dead outside his tower. Then across the sea, to his brother.
    game::FinishConversation(c, "king_joshua", events);
    MV_CHECK(c.quests.Stage("find_the_mage") == QuestStage::Active);
    const game::Examinable* mage = game::FindExaminable("sebridon_body");
    MV_CHECK(mage && game::Examine(c, "sebridon_body", mage->standAt, events));
    game::FinishConversation(c, "king_joshua", events);
    MV_CHECK(c.quests.Stage("find_the_mage") == QuestStage::Complete && !game::OnMainland(c));
    const glm::vec2 guild = game::FindNpc("king_joshua")->position;
    MV_CHECK(!game::WrongLand(c, guild, {0.0f, -40.0f}));
    game::FinishConversation(c, "king_joshua", events);
    MV_CHECK(c.quests.Stage("the_king_across_the_sea") == QuestStage::Active && game::OnMainland(c));
    const std::optional<glm::vec2> sent = game::WrongLand(c, guild, {0.0f, -40.0f});
    MV_CHECK(sent && glm::distance(*sent, mainland::kArrival) < 5.0f && !game::WrongLand(c, *sent, {0.0f, -40.0f}));
    MV_CHECK(!game::AbandonQuest(c, "the_king_across_the_sea", events)); // no way back
    MV_CHECK(game::NpcPresent(c, "king_vedrick") && game::QuestMarkerFor(c, "king_vedrick") == "?");
    game::FinishConversation(c, "king_vedrick", events);
    MV_CHECK(c.quests.Stage("the_king_across_the_sea") == QuestStage::Complete && game::OnMainland(c));
}

MV_TEST("Chat lines are tidied before anyone hears them")
{
    MV_CHECK(game::CleanChat("  hello   there  ") == "hello there");
    MV_CHECK(game::CleanChat("line\nbreak\tand\x01 bell") == "line break and bell");
    MV_CHECK(game::CleanChat("   ").empty() && game::CleanChat("").empty());
    MV_CHECK(game::CleanChat("caf\xc3\xa9") == "caf\xc3\xa9"); // UTF-8 kept whole
    const std::string longLine(500, 'a');
    MV_CHECK(game::CleanChat(longLine).size() == net::kMaxChatLength);
    std::string accents;
    for (int i = 0; i < 300; ++i) accents += "\xc3\xa9";
    MV_CHECK(game::CleanChat(accents).size() == net::kMaxChatLength * 2); // counted in characters, not bytes
}

MV_TEST("Gear is equipped from the bag and taken off into it")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    c.bag.Add("logs", 2);
    c.bag.Add("stone_axe");
    MV_CHECK(!game::Equip(c, 0, events) && c.bag.Count("logs") == 2); // logs aren't worn
    MV_CHECK(!game::Equip(c, 5, events) && !game::Equip(c, -1, events) && !game::Equip(c, 99, events));
    events.clear();
    MV_CHECK(game::Equip(c, 1, events) && Has(events, game::EventType::Equipped, "stone_axe"));
    MV_CHECK(c.gear.In(EquipSlot::MainHand) == "stone_axe" && c.bag.Slots()[1].item.empty());

    // Equipping another for the same hand swaps them.
    c.bag.Add("stone_axe");
    events.clear();
    MV_CHECK(game::Equip(c, 1, events) && Has(events, game::EventType::Unequipped, "stone_axe") && c.bag.Slots()[1].item == "stone_axe");

    MV_CHECK(game::Unequip(c, EquipSlot::MainHand, events) && !game::HoldingAxe(c) && c.bag.Count("stone_axe") == 2);
    MV_CHECK(!game::Unequip(c, EquipSlot::MainHand, events)); // nothing there
    MV_CHECK(!game::Unequip(c, EquipSlot::Count, events));

    // Taking something off needs room in the bag.
    MV_CHECK(game::Equip(c, 1, events));
    for (int i = 0; i < Inventory::kSlots; ++i) c.bag.SetSlot(i, {"stone_axe", 1});
    events.clear();
    MV_CHECK(!game::Unequip(c, EquipSlot::MainHand, events) && game::HoldingAxe(c) && Has(events, game::EventType::Message));
}

MV_TEST("Chopping needs an axe, a standing tree and being close; trees grow back")
{
    game::Character c = game::NewCharacter();
    game::TreeField trees = OneTree();
    game::Chopping chop;
    game::Events events;
    MV_CHECK(!game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events) && Has(events, game::EventType::ChopStopped));
    c.bag.Add("stone_axe");
    MV_CHECK(game::Equip(c, 0, events));
    events.clear();
    MV_CHECK(!game::StartChopping(c, chop, trees, 0, {9.0f, 0.0f}, events)); // too far
    MV_CHECK(!game::StartChopping(c, chop, trees, 5, {4.0f, 0.0f}, events)); // no such tree
    MV_CHECK(game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events));

    // Walking away stops it.
    game::Events own, world;
    std::mt19937 random(1);
    game::UpdateChopping(c, chop, trees, {12.0f, 0.0f}, 0.1f, random, own, world);
    MV_CHECK(chop.tree < 0 && Has(own, game::EventType::ChopStopped) && trees.Standing(0));

    // A tree never takes more than six blows, even at level 1 with bad luck.
    MV_CHECK(game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events));
    world.clear();
    std::mt19937 unlucky(12345);
    float seconds = 0.0f;
    while (chop.tree >= 0 && seconds < 20.0f) {
        game::UpdateChopping(c, chop, trees, {4.0f, 0.0f}, 0.05f, unlucky, own, world);
        seconds += 0.05f;
    }
    MV_CHECK(!trees.Standing(0) && seconds <= game::kChopSeconds * (game::kMaxBlows - 1 + game::kBlowFraction) + 0.06f);

    // Someone else can't start on a stump; it grows back after a while.
    MV_CHECK(!game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events));
    world.clear();
    trees.Update(game::TreeField::kRegrowSeconds - 1.0f, world);
    MV_CHECK(world.empty() && !trees.Standing(0));
    trees.Update(1.5f, world);
    MV_CHECK(Has(world, game::EventType::TreeRegrown) && trees.Standing(0));
}

MV_TEST("Characters, events and trees survive the network")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    game::FinishConversation(c, "kyron", events);
    game::FinishConversation(c, "kylia", events); // reported
    game::FinishConversation(c, "kylia", events); // sent to Carla
    game::FinishConversation(c, "carla", events); // found her
    game::FinishConversation(c, "carla", events); // and took on the logs
    c.bag.Add("logs", 3);
    game::UpdateObjectives(c);
    game::Equip(c, 0, events);

    net::Progress decoded;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), decoded));
    const game::Character& d = decoded.character;
    MV_CHECK(d.experience.Total() == 115 && d.bag.Count("logs") == 3 && game::HoldingAxe(d) && !d.bag.Has("stone_axe"));
    MV_CHECK(d.skills.Find("lumbering")->unlocked && d.quests.Stage("logs_for_carla") == QuestStage::Active);
    MV_CHECK(d.quests.Find("logs_for_carla")->objectives[0].done && !d.quests.Find("logs_for_carla")->title.empty());

    net::GameEvents ge;
    MV_CHECK(net::Decode(net::Encode(net::GameEvents{events}), ge) && ge.events.size() == events.size());
    MV_CHECK(ge.events[0].type == events[0].type && ge.events[0].id == events[0].id);

    net::TreeStates ts;
    MV_CHECK(net::Decode(net::Encode(net::TreeStates{{4, 9}}), ts) && ts.felled == std::vector<std::uint32_t>({4, 9}));

    // A bag holding an item that doesn't exist is refused.
    game::Character bad = game::NewCharacter();
    bad.bag.SetSlot(0, {"sword_of_cheating", 1});
    MV_CHECK(!net::Decode(net::Encode(net::Progress{bad}), decoded));

    std::vector<game::TreeInfo> trees{{{1, 2, 3}, 0.4f}, {{-5, 0, 7}, 0.25f, true}}, loaded;
    MV_CHECK(game::LoadTrees(game::SaveTrees(trees), loaded) && loaded.size() == 2 && loaded[1].base == glm::vec3(-5, 0, 7) && loaded[1].rock && !loaded[0].rock);
}

namespace {

struct TestClient {
    net::NetClient net;
    std::vector<net::NetEvent> received;

    template <typename T>
    std::vector<T> All(net::MessageType type) const
    {
        std::vector<T> out;
        for (const net::NetEvent& e : received) {
            T m;
            if (e.type == net::NetEvent::Type::Received && net::PeekType(e.data) == type && net::Decode(e.data, m)) out.push_back(std::move(m));
        }
        return out;
    }
    game::Events Events() const
    {
        game::Events out;
        for (const net::GameEvents& m : All<net::GameEvents>(net::MessageType::GameEvents)) out.insert(out.end(), m.events.begin(), m.events.end());
        return out;
    }
    std::optional<game::Character> Character() const
    {
        const auto all = All<net::Progress>(net::MessageType::Progress);
        return all.empty() ? std::nullopt : std::optional(all.back().character);
    }
};

bool Pump(WorldServer& server, std::vector<TestClient*> clients, const std::function<bool()>& done, int maxTicks = 400,
    std::chrono::milliseconds interval = std::chrono::milliseconds(3))
{
    for (int i = 0; i < maxTicks; ++i) {
        server.Tick();
        for (TestClient* c : clients) c->net.Poll(c->received);
        if (done()) return true;
        std::this_thread::sleep_for(interval);
    }
    return false;
}

void Join(WorldServer& server, TestClient& client, std::uint16_t port, glm::vec2 spawn)
{
    client.net.Connect("127.0.0.1", port);
    Pump(server, {&client}, [&] { return client.net.IsConnected(); });
    net::Hello hello{.compatibility = server.Compatibility()};
    hello.spawn = spawn;
    client.net.Send(net::Channel::Reliable, net::Encode(hello));
    Pump(server, {&client}, [&] { return client.Character().has_value(); });
}

std::unique_ptr<CollisionWorld> Flat()
{
    return std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
}

} // namespace

MV_TEST("Activity transitions cancel work before payout and preserve compatible combat")
{
    using Change = game::ActivityChange;
    struct Case {
        Change change;
        bool attack;
        bool spell;
    };
    for (const Case row : {Case{Change::BeginWork, false, false}, Case{Change::BeginCombat, true, true},
             Case{Change::Move, true, true}, Case{Change::Navigate, false, true}, Case{Change::Reset, false, false}}) {
        game::Character c = game::NewCharacter();
        c.bag.Add("stone", 1);
        c.bag.Add("raw_trout", 1);
        game::Chopping chop{0, 1.0f, 3};
        game::Smelting smelt{true, game::kSmeltSeconds - 0.01f};
        game::Fishing fish{true, game::kFishSeconds - 0.01f};
        game::Cooking cook{true, game::kCookSeconds - 0.01f};
        game::Fighter fighter;
        fighter.target = fighter.queuedTarget = 42;
        fighter.swinging = true;
        fighter.queued = game::Spell::ShadowBlast;
        fighter.mana = 7;
        fighter.globalCooldown = 0.5f;
        fighter.cooldowns[static_cast<int>(game::Spell::ShadowBlast)] = 1.5f;
        game::Events events;
        game::ActivityState{chop, smelt, fish, cook, fighter}.Interrupt(row.change, &events);
        MV_CHECK(chop.tree == -1 && chop.blows == 0 && chop.time == 0.0f);
        MV_CHECK(!smelt.active && !fish.active && !cook.active && smelt.time == 0 && fish.time == 0 && cook.time == 0);
        MV_CHECK(events.size() == 4 && fighter.mana == 7);
        MV_CHECK(fighter.globalCooldown == 0.5f && fighter.cooldowns[static_cast<int>(game::Spell::ShadowBlast)] == 1.5f);
        MV_CHECK(fighter.target == (row.attack ? 42u : 0u) && fighter.swinging == row.attack);
        MV_CHECK(fighter.queued == (row.spell ? game::Spell::ShadowBlast : game::Spell::None));
        MV_CHECK(fighter.queuedTarget == (row.spell ? 42u : 0u));
        events.clear();
        game::TreeField trees = OneTree();
        game::Events world;
        std::mt19937 random(7);
        game::UpdateChopping(c, chop, trees, {4.2f, 0.0f}, 5.0f, random, events, world);
        game::UpdateFishing(c, fish, game::FishingSpotNear(tutorial::kJettyEnd), 5.0f, random, events);
        game::UpdateCooking(c, cook, game::CookingSpot(), 5.0f, events);
        game::UpdateSmelting(c, smelt, game::kSmelterPosition, 5.0f, events);
        MV_CHECK(world.empty() && trees.Standing(0) && c.bag.Count("raw_trout") == 1 && !c.bag.Has("cooked_trout"));
        MV_CHECK(events.empty() && c.bag.Has("stone") && !c.bag.Has("stone_bar"));
    }
}

MV_TEST("Server scopes StopChop and interrupts smelting even on failed starts")
{
    ServerConfig config;
    config.loopbackOnly = config.allowGuests = config.allowSpawnRequests = true;
    config.port = 27614;
    WorldServer server(config, Flat(), net::WorldRules{}, {});
    MV_CHECK(server.Start());
    TestClient smith;
    Join(server, smith, config.port, game::kSmelterPosition + glm::vec2(-2.0f, 0.0f));
    const auto send = [&](const auto& message) { smith.net.Send(net::Channel::Reliable, net::Encode(message)); };
    game::DevSetup dev;
    dev.items = {{"stone", 3}};
    send(net::DevSetupMessage{dev});
    MV_CHECK(Pump(server, {&smith}, [&] {
        const auto c = smith.Character();
        return c && c->bag.Count("stone") == 3;
    }));
    for (const auto& conflict : {net::Encode(net::Attack{99999}), net::Encode(net::CastSpell{1, 99999}), net::Encode(net::StartChop{99999})}) {
        send(net::StartSmelt{});
        smith.net.Send(net::Channel::Reliable, conflict);
        Pump(server, {&smith}, [] { return false; }, config.tickRate * 4);
        const auto c = smith.Character();
        MV_CHECK(c && c->bag.Count("stone") == 3 && !c->bag.Has("stone_bar"));
    }
    // A single step still within reach interrupts work. A turn in place does not.
    net::MoveCommand step;
    step.sequence = 1;
    step.deltaSeconds = 0.02f;
    step.speed = 2.0f;
    step.direction = {1.0f, 0.0f};
    send(net::StartSmelt{});
    send(net::Input{{step}});
    MV_CHECK(Pump(server, {&smith}, [&] { return Has(smith.Events(), game::EventType::SmeltStopped); }));
    step.sequence++;
    step.direction = {0.0f, 0.0f};
    step.yaw = 1.0f;
    send(net::StartSmelt{});
    send(net::Input{{step}});
    send(net::StopChop{});
    MV_CHECK(Pump(server, {&smith}, [&] {
        const auto c = smith.Character();
        return c && c->bag.Count("stone_bar") == 1;
    }));
}

MV_TEST("An observer sees a disconnected fighter stay idle through resume or expiry")
{
    for (const bool resume : {true, false}) {
        ServerConfig config;
        config.loopbackOnly = config.allowGuests = config.allowSpawnRequests = true;
        config.port = resume ? 27615 : 27616;
        config.tickRate = 40;
        config.resumeGraceSeconds = 5;
        WorldServer server(config, Flat(), net::WorldRules{}, {});
        MV_CHECK(server.Start());
        TestClient watcher, fighter;
        Join(server, watcher, config.port, tutorial::kPigPenCenter);
        const auto& creatures = server.Creatures().All();
        const auto pig = std::find_if(creatures.begin(), creatures.end(), [](const auto& c) { return c.kind == "pig"; });
        MV_CHECK(pig != creatures.end());
        if (pig == creatures.end()) return;
        const auto target = pig->id;
        const int health = pig->health;
        Join(server, fighter, config.port, pig->position);
        const auto welcome = fighter.All<net::Welcome>(net::MessageType::Welcome);
        MV_CHECK(welcome.size() == 1);
        if (welcome.size() != 1) return;
        const auto id = welcome.front().playerId;
        fighter.net.Send(net::Channel::Reliable, net::Encode(net::Attack{target}));
        // Disconnect during the first wind-up, before the first damage roll.
        const bool swinging = Pump(server, {&fighter, &watcher}, [&] {
            for (const auto& snapshot : watcher.All<net::Snapshot>(net::MessageType::Snapshot)) {
                for (const auto& entity : snapshot.entities) {
                    if (entity.id == id && entity.action == net::Action::Fighting) return true;
                }
            }
            return false;
        }, config.tickRate / 2, std::chrono::milliseconds(15));
        MV_CHECK(swinging);
        if (!swinging) return;
        fighter.net.Disconnect();
        MV_CHECK(Pump(server, {&watcher}, [&] { return server.ConnectedCount() == 1; }, config.tickRate / 4,
            std::chrono::milliseconds(15)));
        MV_CHECK(server.PlayerCount() == 2 && server.Creatures().Find(target)->health == health);
        // Packets sent before the disconnect may still be in transit.
        const auto dropTick = static_cast<std::uint32_t>(std::lround(server.Time() * config.tickRate));
        const int swingTicks = static_cast<int>(game::kPlayerAttackSeconds * config.tickRate) + 1;
        Pump(server, {&watcher}, [] { return false; }, swingTicks);
        MV_CHECK(server.PlayerCount() == 2 && server.Creatures().Find(target)->health == health);

        // Require observer evidence near expiry or after the resumed player is admitted.
        auto lateTick = dropTick + static_cast<std::uint32_t>((config.resumeGraceSeconds - 1) * config.tickRate);
        TestClient back;
        if (resume) {
            MV_CHECK(back.net.Connect("127.0.0.1", config.port));
            MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.net.IsConnected(); }));
            net::Hello hello{.compatibility = server.Compatibility()};
            hello.resumeToken = welcome.front().resumeToken;
            back.net.Send(net::Channel::Reliable, net::Encode(hello));
            MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.Character().has_value(); }));
            const auto resumed = back.All<net::Welcome>(net::MessageType::Welcome);
            MV_CHECK(resumed.size() == 1 && resumed.front().resumed && resumed.front().playerId == id);
            lateTick = static_cast<std::uint32_t>(std::lround(server.Time() * config.tickRate));
            Pump(server, {&back, &watcher}, [] { return false; }, swingTicks);
            const auto states = back.All<net::Creatures>(net::MessageType::Creatures);
            MV_CHECK(!states.empty());
            for (const auto& state : states) MV_CHECK(state.target == 0 && !state.swinging);
            MV_CHECK(watcher.All<net::EntityLeave>(net::MessageType::EntityLeave).empty());
        } else {
            MV_CHECK(Pump(server, {&watcher}, [&] {
                for (const auto& leave : watcher.All<net::EntityLeave>(net::MessageType::EntityLeave)) {
                    if (leave.id == id) return true;
                }
                return false;
            }));
            MV_CHECK(server.PlayerCount() == 1);
        }
        bool earlyIdle = false, lateIdle = false;
        for (const auto& snapshot : watcher.All<net::Snapshot>(net::MessageType::Snapshot)) {
            if (snapshot.serverTick < dropTick) continue;
            for (const auto& entity : snapshot.entities) {
                if (entity.id != id) continue;
                MV_CHECK(entity.action == net::Action::None);
                if (snapshot.serverTick < dropTick + swingTicks) earlyIdle = true;
                if (snapshot.serverTick >= lateTick) lateIdle = true;
            }
        }
        MV_CHECK(earlyIdle && lateIdle);
        MV_CHECK(server.Creatures().Find(target)->health == health);
        MV_CHECK(!Has(watcher.Events(), game::EventType::CreatureHit));
    }
}

MV_TEST("An observer sees chopping stop on disconnect and resume only after a fresh request")
{
    ServerConfig config;
    config.loopbackOnly = config.allowGuests = config.allowSpawnRequests = true;
    config.port = 27612;
    config.tickRate = 40; // give loopback delivery more ticks before the first blow
    WorldServer server(config, Flat(), net::WorldRules{}, {{{3.0f, 0.0f, 0.0f}, 0.3f}});
    MV_CHECK(server.Start());
    TestClient cutter, watcher;
    Join(server, cutter, config.port, {4.2f, 0.0f});
    Join(server, watcher, config.port, {10.0f, 10.0f});
    const auto welcome = cutter.All<net::Welcome>(net::MessageType::Welcome);
    MV_CHECK(welcome.size() == 1 && watcher.Character());
    if (welcome.size() != 1 || !watcher.Character()) return;
    const auto id = welcome.front().playerId;
    const auto observed = [&](net::Action action) {
        for (const auto& snapshot : watcher.All<net::Snapshot>(net::MessageType::Snapshot)) {
            for (const auto& entity : snapshot.entities) {
                if (entity.id == id && entity.action == action) return true;
            }
        }
        return false;
    };

    game::DevSetup dev;
    dev.items = {{"stone_axe", 1}};
    cutter.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    MV_CHECK(Pump(server, {&cutter, &watcher}, [&] {
        const auto c = cutter.Character();
        return c && game::HoldingAxe(*c);
    }));
    watcher.received.clear();
    cutter.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    // Drop before even the earliest possible blow, regardless of the random seed.
    const int firstBlow = static_cast<int>(game::kChopSeconds * game::kBlowFraction * config.tickRate);
    // Pace the first swing in real time so the network pump has time to deliver
    // the action on Debug builds without advancing the simulation past the blow.
    const auto interval = std::chrono::milliseconds(1000 / config.tickRate);
    MV_CHECK(Pump(server, {&cutter, &watcher}, [&] { return observed(net::Action::Chopping); }, firstBlow / 2, interval));
    cutter.net.Disconnect();
    MV_CHECK(Pump(server, {&watcher}, [&] { return server.ConnectedCount() == 1; }, firstBlow / 2, interval));
    MV_CHECK(server.PlayerCount() == 2);
    watcher.received.clear();
    MV_CHECK(Pump(server, {&watcher}, [&] { return observed(net::Action::None); }));

    TestClient back;
    MV_CHECK(back.net.Connect("127.0.0.1", config.port));
    MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.net.IsConnected(); }));
    net::Hello resume{.compatibility = server.Compatibility()};
    resume.resumeToken = welcome.front().resumeToken;
    back.net.Send(net::Channel::Reliable, net::Encode(resume));
    MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.Character().has_value(); }));
    const auto resumed = back.All<net::Welcome>(net::MessageType::Welcome);
    MV_CHECK(resumed.size() == 1 && resumed.front().resumed && resumed.front().playerId == id);
    MV_CHECK(!observed(net::Action::Chopping));

    // Wait a full harvest. A stale or silently restarted action would fell the tree.
    watcher.received.clear();
    const int harvest = static_cast<int>(game::kChopSeconds * game::kMaxBlows * config.tickRate) + 5;
    Pump(server, {&back, &watcher}, [] { return false; }, harvest);
    MV_CHECK(observed(net::Action::None) && !observed(net::Action::Chopping));
    MV_CHECK(server.Trees().Standing(0) && !Has(watcher.Events(), game::EventType::TreeFelled));
    const auto idle = back.Character();
    MV_CHECK(idle && game::HoldingAxe(*idle) && !idle->bag.Has("logs"));

    watcher.received.clear();
    back.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    MV_CHECK(Pump(server, {&back, &watcher}, [&] {
        const auto c = back.Character();
        return c && c->bag.Count("logs") == 1 && Has(watcher.Events(), game::EventType::TreeFelled);
    }));
    MV_CHECK(observed(net::Action::Chopping) && !server.Trees().Standing(0));
}

MV_TEST("The server decides: chopping a shared tree, and refusing cheats")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27593;
    config.allowSpawnRequests = true;
    WorldServer server(config, Flat(), net::WorldRules{}, {{{3.0f, 0.0f, 0.0f}, 0.3f}});
    MV_CHECK(server.Start());

    TestClient woodcutter, watcher;
    Join(server, woodcutter, config.port, {4.2f, 0.0f});
    Join(server, watcher, config.port, {10.0f, 10.0f});
    MV_CHECK(woodcutter.Character() && !woodcutter.Character()->bag.Has("stone_axe"));

    // No axe: refused.
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { return Has(woodcutter.Events(), game::EventType::ChopStopped); }));

    // Talking to Carla from across the world does nothing.
    woodcutter.received.clear();
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::FinishTalk{"kyron"}));
    Pump(server, {&woodcutter, &watcher}, [] { return false; }, 30);
    MV_CHECK(woodcutter.Events().empty());

    // A developer server hands out an axe on request; then the tree comes down, for everyone.
    game::DevSetup dev;
    dev.items = {{"stone_axe", 1}};
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && game::HoldingAxe(*c); }));

    // Putting it away and taking it out again goes through the server.
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::UnequipItem{EquipSlot::MainHand}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && c->bag.Has("stone_axe") && !game::HoldingAxe(*c); }));
    int axeSlot = -1;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        if (woodcutter.Character()->bag.Slots()[static_cast<std::size_t>(i)].item == "stone_axe") axeSlot = i;
    }
    MV_CHECK(axeSlot >= 0);
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::EquipItem{static_cast<std::uint8_t>(axeSlot)}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && game::HoldingAxe(*c); }));
    woodcutter.received.clear();
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { return Has(watcher.Events(), game::EventType::TreeFelled); }, 600));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && c->bag.Has("logs"); }));
    MV_CHECK(Has(woodcutter.Events(), game::EventType::SkillExperience, "lumbering"));
    MV_CHECK(!server.Trees().Standing(0));

    // A newcomer is told the tree is down.
    TestClient late;
    Join(server, late, config.port, {20.0f, 0.0f});
    Pump(server, {&late}, [&] { return !late.All<net::TreeStates>(net::MessageType::TreeStates).empty(); });
    const auto states = late.All<net::TreeStates>(net::MessageType::TreeStates);
    MV_CHECK(!states.empty() && states.back().felled == std::vector<std::uint32_t>{0});
}

MV_TEST("A live server ignores developer shortcuts")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27594;
    WorldServer server(config, Flat(), net::WorldRules{});
    MV_CHECK(server.Start());
    TestClient client;
    Join(server, client, config.port, {0.0f, 0.0f});
    game::DevSetup dev;
    dev.xp = 1000000;
    dev.items = {{"logs", 50}};
    client.received.clear();
    client.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    Pump(server, {&client}, [] { return false; }, 40);
    MV_CHECK(!client.Character().has_value()); // nothing changed, so nothing was sent
}

MV_TEST("Ysolde's toolbelt carries one tool of each kind, outside the bag")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    // Without the belt, tools stay in the bag.
    game::GiveItem(c, "stone_axe", 1, "", events);
    MV_CHECK(c.bag.Has("stone_axe") && c.belt.In(ToolKind::Axe).empty());
    MV_CHECK(!game::BeltTools(c, events));

    // Finishing The Keeper of the Stones puts everything you have on the belt.
    c.bag.Add("fishing_rod", 1);
    c.quests.SetStage(game::kToolbeltQuest, QuestStage::Complete);
    MV_CHECK(game::HasToolbelt(c));
    MV_CHECK(game::BeltTools(c, events));
    MV_CHECK(c.belt.In(ToolKind::Axe) == "stone_axe" && c.belt.In(ToolKind::FishingRod) == "fishing_rod");
    MV_CHECK(!c.bag.Has("stone_axe") && !c.bag.Has("fishing_rod"));
    MV_CHECK(game::HasAxe(c) && game::HasFishingRod(c));

    // New tools go straight on; a second one of a kind no better than the first stays in the bag.
    game::GiveItem(c, "stone_pickaxe", 1, "", events);
    MV_CHECK(c.belt.In(ToolKind::Pickaxe) == "stone_pickaxe" && !c.bag.Has("stone_pickaxe"));
    game::GiveItem(c, "stone_axe", 1, "", events);
    MV_CHECK(c.belt.In(ToolKind::Axe) == "stone_axe" && c.bag.Count("stone_axe") == 1);

    // Taking one off puts it in the bag.
    c.bag.Remove("stone_axe", 1);
    MV_CHECK(game::TakeFromBelt(c, ToolKind::Axe, events));
    MV_CHECK(c.belt.In(ToolKind::Axe).empty() && c.bag.Has("stone_axe"));

    // And the belt goes over the wire with the rest of the character.
    net::Progress got;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), got));
    MV_CHECK(got.character.belt.In(ToolKind::Pickaxe) == "stone_pickaxe" && got.character.belt.In(ToolKind::FishingRod) == "fishing_rod");
}

MV_TEST("King Vedrick sends you to Ysolde, and she puts your tools on a toolbelt")
{
    game::Character c = game::NewCharacter();
    game::DevSetup setup;
    setup.quests.push_back({game::kMainlandQuest, QuestStage::Complete});
    game::ApplyDevSetup(c, setup);
    c.bag.Add("stone_axe", 1);
    c.bag.Add("stone_pickaxe", 1);
    game::Events events;
    MV_CHECK(game::QuestMarkerFor(c, "king_vedrick") == "!");
    game::FinishConversation(c, "king_vedrick", events);
    MV_CHECK(c.quests.Stage(game::kToolbeltQuest) == QuestStage::Active);
    MV_CHECK(game::QuestMarkerFor(c, "ysolde") == "?");
    game::FinishConversation(c, "ysolde", events);
    MV_CHECK(c.quests.Stage(game::kToolbeltQuest) == QuestStage::Complete);
    MV_CHECK(c.belt.In(ToolKind::Axe) == "stone_axe" && c.belt.In(ToolKind::Pickaxe) == "stone_pickaxe");
    MV_CHECK(!c.bag.Has("stone_axe") && !c.bag.Has("stone_pickaxe"));
}

MV_TEST("Ysolde sends you to the bank, and any teller opens an account")
{
    game::Character c = game::NewCharacter();
    game::DevSetup setup;
    setup.quests.push_back({game::kToolbeltQuest, QuestStage::Complete});
    game::ApplyDevSetup(c, setup);
    game::Events events;
    MV_CHECK(game::QuestMarkerFor(c, "ysolde") == "!");
    game::FinishConversation(c, "ysolde", events);
    MV_CHECK(c.quests.Stage(game::kBankQuest) == QuestStage::Active);
    MV_CHECK(game::QuestMarkerFor(c, "teller_agatha") == "?" && game::QuestMarkerFor(c, "teller_rosamund") == "?");
    events.clear();
    game::FinishConversation(c, "teller_hollis", events);
    MV_CHECK(game::HasBank(c));
    MV_CHECK(std::any_of(events.begin(), events.end(), [](const game::Event& e) { return e.type == game::EventType::BankOpened && e.id == "teller_hollis"; }));
}

MV_TEST("Rejected item transfers preserve the bag, gear, belt, bank and quest progress")
{
    using game::TransferStatus;
    auto c = game::NewCharacter();
    game::Events events;
    const auto rejected = [&](TransferStatus expected, const auto& transfer) {
        const auto before = net::Encode(net::Progress{c});
        events.clear();
        const auto result = transfer();
        MV_CHECK(!result && result.status == expected && result.moved == 0);
        MV_CHECK(net::Encode(net::Progress{c}) == before);
        for (const auto& event : events) MV_CHECK(event.type == game::EventType::Message && event.warning);
    };
    c.bag.Add("stone_sword");
    c.bag.Add("logs", 5);
    rejected(TransferStatus::Locked, [&] { return game::BankDepositAll(c, 0, events); });
    c.quests.SetStage(game::kBankQuest, QuestStage::Complete);
    c.quests.SetStage(game::kToolbeltQuest, QuestStage::Complete);
    rejected(TransferStatus::InvalidSlot, [&] { return game::BankDeposit(c, 1, 1, Bank::kTabs, events); });
    rejected(TransferStatus::InvalidSlot, [&] { return game::BankMove(c, -1, 2, events); });
    rejected(TransferStatus::Empty, [&] { return game::BankWithdraw(c, 0, 1, events); });
    rejected(TransferStatus::InvalidItem, [&] { return game::Equip(c, 1, events); });

    // Room for the sword and only two logs. A failed batch must credit neither.
    c.bank.Deposit("logs", Bank::kMaxStack - 2, 0);
    rejected(TransferStatus::StackLimit, [&] { return game::BankDepositAll(c, 0, events); });
    rejected(TransferStatus::StackLimit, [&] { return game::BankDeposit(c, 1, 0, 0, events); });
    MV_CHECK(game::BankDeposit(c, 1, 2, 0, events).moved == 2);
    MV_CHECK(c.bank.Count("logs") == Bank::kMaxStack && c.bag.Count("logs") == 3);

    c.bag.SetSlot(1, {"logs", std::numeric_limits<int>::max() - 1});
    rejected(TransferStatus::StackLimit, [&] { return game::BankWithdraw(c, 0, 2, events); });
    MV_CHECK(game::BankWithdraw(c, 0, 1, events).moved == 1);
    MV_CHECK(c.bag.Count("logs") == std::numeric_limits<int>::max());
    c.bank.Deposit("stone_sword", 4, 0);
    c.bag.Add("stone_helmet", Inventory::kSlots);
    c.gear.Set(EquipSlot::Head, "stone_helmet");
    c.belt.Set(ToolKind::Axe, "stone_axe");
    rejected(TransferStatus::BagFull, [&] { return game::Unequip(c, EquipSlot::Head, events); });
    rejected(TransferStatus::BagFull, [&] { return game::TakeFromBelt(c, ToolKind::Axe, events); });
    rejected(TransferStatus::BagFull, [&] { return game::BankWithdraw(c, 1, 0, events); });
    c.bag.Remove("stone_helmet", 2);
    MV_CHECK(game::BankWithdraw(c, 1, 0, events).moved == 2);
    MV_CHECK(c.bag.Count("stone_sword") == 3 && c.bank.Count("stone_sword") == 2);
}

MV_TEST("A full bank refuses new items and can still grow existing stacks")
{
    auto c = game::NewCharacter();
    c.quests.SetStage(game::kBankQuest, QuestStage::Complete);
    game::Events events;
    // Synthetic occupied slots model a bank larger than today's item catalogue.
    for (int i = 0; i < Bank::kSlots; ++i) c.bank.SetSlot(i, {"stone", 1});
    c.bag.Add("stone");
    c.bag.Add("logs");
    MV_CHECK(game::BankDepositAll(c, 0, events).status == game::TransferStatus::BankFull);
    MV_CHECK(c.bank.At(0).count == 1 && c.bag.Has("stone") && c.bag.Has("logs"));
    MV_CHECK(game::BankDeposit(c, 0, 1, 0, events).moved == 1);
    MV_CHECK(c.bank.At(0).count == 2 && !c.bag.Has("stone"));
}

MV_TEST("The bank stacks everything, in tabs, and gives it back")
{
    game::Character c = game::NewCharacter();
    game::DevSetup setup;
    setup.quests.push_back({game::kBankQuest, QuestStage::Complete});
    game::ApplyDevSetup(c, setup);
    game::Events events;
    MV_CHECK(c.bank.Tabs() == 1); // one tab to start with
    c.bag.Add("stone_sword", 3); // three slots in the bag...
    c.bag.Add("logs", 40);
    const auto slotOf = [&](const std::string& item) {
        for (int i = 0; i < Inventory::kSlots; ++i) if (c.bag.Slots()[static_cast<std::size_t>(i)].item == item) return i;
        return -1;
    };
    MV_CHECK(game::BankDeposit(c, slotOf("stone_sword"), 0, 0, events));
    MV_CHECK(!c.bag.Has("stone_sword") && c.bank.Find("stone_sword") == 0 && c.bank.At(0).count == 3); // ...one stack in the bank

    // Part of a stack, then the rest: onto the same stack, packed after the swords.
    MV_CHECK(game::BankDeposit(c, slotOf("logs"), 10, 0, events));
    MV_CHECK(c.bag.Count("logs") == 30 && c.bank.Find("logs") == 1 && c.bank.Count("logs") == 10);
    MV_CHECK(game::BankDepositAll(c, 0, events).moved > 0);
    MV_CHECK(c.bag.FreeSlots() == Inventory::kSlots && c.bank.Count("logs") == 40);

    // A tab far past the last can't be skipped to: putting something in it makes tab 2.
    c.bag.Add("stone", 5);
    MV_CHECK(game::BankDeposit(c, slotOf("stone"), 0, 6, events));
    MV_CHECK(c.bank.Tabs() == 2 && c.bank.Find("stone") == Bank::kTabSlots);

    // Dragging the logs onto the new tab: tab 1 closes up, tab 2 gets them at its end.
    MV_CHECK(game::BankMove(c, c.bank.Find("logs"), c.bank.FirstFree(1), events));
    MV_CHECK(c.bank.Find("logs") == Bank::kTabSlots + 1 && c.bank.Find("stone_sword") == 0);
    // Taking the last of tab 2's first item out leaves no gap.
    MV_CHECK(game::BankWithdraw(c, c.bank.Find("stone"), 0, events));
    MV_CHECK(c.bank.Find("logs") == Bank::kTabSlots);
    // And emptying tab 1 closes it: tab 2 becomes tab 1... except the first tab always stays.
    MV_CHECK(game::BankWithdraw(c, c.bank.Find("logs"), 0, events));
    MV_CHECK(c.bank.Tabs() == 1 && c.bag.Count("logs") == 40);

    // Out again: swords one slot each.
    MV_CHECK(game::BankWithdraw(c, c.bank.Find("stone_sword"), 2, events));
    MV_CHECK(c.bag.Count("stone_sword") == 2 && c.bank.Count("stone_sword") == 1);

    // A full bag takes no more swords out.
    c.bag.Add("stone_helmet", Inventory::kSlots);
    MV_CHECK(!game::BankWithdraw(c, c.bank.Find("stone_sword"), 1, events) && c.bank.Count("stone_sword") == 1);

    // The whole bank across the wire.
    net::Progress p;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), p));
    MV_CHECK(p.character.bank.Find("stone_sword") == 0 && p.character.bank.Count("stone_sword") == 1);

    // No account, no bank.
    game::Character stranger = game::NewCharacter();
    stranger.bag.Add("logs", 5);
    MV_CHECK(!game::BankDeposit(stranger, 0, 0, 0, events));
}

MV_TEST("Depositing and withdrawing at a teller goes through the server")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27595;
    config.allowSpawnRequests = true;
    const game::NpcDef* wim = game::FindNpc("teller_wim");
    MV_CHECK(wim != nullptr);
    if (!wim) return;
    net::WorldRules rules;
    rules.spawn = glm::vec3(wim->position.x - 2.0f, 0.0f, wim->position.y); // so being sent "home" keeps them at the counter
    WorldServer server(config, std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, wim->position - 100.0f, wim->position + 100.0f),
        rules);
    MV_CHECK(server.Start());
    TestClient client;
    Join(server, client, config.port, wim->position - glm::vec2(2.0f, 0.0f));
    game::DevSetup dev;
    dev.items = {{"logs", 40}};
    dev.quests = {{game::kMainlandQuest, QuestStage::Complete}, {game::kBankQuest, QuestStage::Complete}};
    client.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    MV_CHECK(Pump(server, {&client}, [&] { const auto c = client.Character(); return c && c->bag.Has("logs") && game::HasBank(*c); }));
    int slot = 0;
    while (client.Character()->bag.Slots()[static_cast<std::size_t>(slot)].item != "logs") ++slot;
    client.net.Send(net::Channel::Reliable, net::Encode(net::BankDeposit{static_cast<std::uint8_t>(slot), 0, 0}));
    MV_CHECK(Pump(server, {&client}, [&] { const auto c = client.Character(); return c && c->bank.Count("logs") == 40 && !c->bag.Has("logs"); }));
    client.net.Send(net::Channel::Reliable, net::Encode(net::BankWithdraw{0, 5}));
    MV_CHECK(Pump(server, {&client}, [&] { const auto c = client.Character(); return c && c->bank.Count("logs") == 35 && c->bag.Count("logs") == 5; }));
}

MV_TEST("The exported gathering resources load and round-trip without changing IDs")
{
    std::ifstream in(std::filesystem::path(MV_WORLD_FILE).replace_extension(".trees"), std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<game::TreeInfo> trees;
    MV_CHECK(game::LoadTrees(bytes, trees));
    MV_CHECK(!trees.empty() && game::SaveTrees(trees) == bytes);
    for (const auto& tree : trees) {
        MV_CHECK(std::isfinite(tree.base.x) && std::isfinite(tree.base.y) && std::isfinite(tree.base.z));
        MV_CHECK(std::isfinite(tree.trunkRadius) && tree.trunkRadius > 0);
    }
}

MV_TEST("Dreadmere residents are present and have dialogue after the crossing")
{
    auto visitor = game::NewCharacter();
    visitor.quests.SetStage(game::kBurnedQuest, QuestStage::Complete);
    visitor.quests.SetStage(game::kMainlandQuest, QuestStage::Complete);
    for (const char* id : {"nessa", "orrick", "ida", "ephraim", "dorrin", "sister_verity", "lark", "ansel"}) {
        const auto* npc = game::FindNpc(id);
        MV_CHECK(npc && glm::distance(npc->position, mainland::kDreadmere) <= mainland::kDreadmereRadius + 4.0f);
        MV_CHECK(game::NpcPresent(visitor, id));
        const auto pages = game::DialogueFor(visitor, id);
        MV_CHECK(!pages.empty() && !pages.front().empty() && pages.front() != "...");
    }
}

MV_TEST("Tobin stands on the jetty above the lake")
{
    std::ifstream in(MV_WORLD_FILE, std::ios::binary);
    MV_CHECK(in.good());
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(bytes));

    const glm::vec2 p = game::FindNpc("tobin")->position;
    const float water = tutorial::LakeWaterLevel();
    const float deck = world.GroundHeight(p.x, p.y, water + 1.0f, 0.0f);
    MV_CHECK(deck > water);
    // A player on the planks must collide with Tobin, not walk through him.
    const glm::vec2 pushed = world.ResolveCircle(p, 0.25f, deck, 1.8f, 0.3f);
    MV_CHECK(glm::distance(p, pushed) > 0.5f);
}

MV_TEST("Nobody on the mainland stands inside a wall or building")
{
    std::ifstream in(MV_WORLD_FILE, std::ios::binary);
    MV_CHECK(in.good());
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(bytes));
    for (const game::NpcDef& npc : game::TutorialNpcs()) {
        if (!mainland::Contains(npc.position.x, npc.position.y)) continue;
        const float terrain = tutorial::TerrainHeight(npc.position.x, npc.position.y);
        const glm::vec2 pushed = world.ResolveCircle(npc.position, 0.25f, terrain, 1.8f, 0.3f);
        const float moved = glm::length(pushed - npc.position);
        // A standing NPC has its own 0.4 m blocker, which pushes the probe exactly 0.65 m; a light brush (< 0.25 m) is fine.
        const bool ownBlocker = std::abs(moved - 0.65f) < 0.01f;
        if (moved > 0.25f && !ownBlocker) ::mv::test::ReportFailure(__FILE__, __LINE__, npc.id + " is standing inside something (pushed " + std::to_string(moved) + " m)");
    }
}
