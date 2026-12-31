#include "AntiCheat.h"
#include "GameTestHelpers.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/protocol/Activities.h"
#include "miravelle/shared/net/protocol/Common.h"
#include "miravelle/shared/net/protocol/Movement.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"
#include "miravelle/shared/world/Weather.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

// Quests and the people who give them.
using namespace mv;
using namespace game_tests;

namespace {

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
