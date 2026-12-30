#include "TestFramework.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/game/Market.h"
#include "miravelle/shared/net/Protocol.h"

#include <algorithm>

using namespace mv;

namespace {

bool Mentions(const std::vector<std::string>& errors, const std::string& text)
{
    return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) { return e.find(text) != std::string::npos; });
}

const char* kMinimalQuest = R"({
    "id": "q", "title": "Q", "location": "Here", "giver": "kyron",
    "description": "d", "completedText": "c",
    "objectives": [{ "id": "step_2", "type": "turn_in", "text": "Talk to Kyron." }],
    "dialogue": { "offer": ["Hello."], "turnIn": ["Thanks."] }
})";

} // namespace

MV_TEST("Every shipped quest and NPC file loads without problems")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    for (const std::string& e : errors) ::mv::test::ReportFailure(__FILE__, __LINE__, e);
    MV_CHECK(game::GetContent().FindQuest("report_for_duty") && game::GetContent().FindQuest("logs_for_carla"));
}

MV_TEST("Quest files: mistakes are reported with the file and field")
{
    game::QuestDef q;
    std::vector<std::string> errors;
    MV_CHECK(game::ParseQuest(kMinimalQuest, "quests/q.json", q, errors) && errors.empty());
    MV_CHECK(q.turnIn == "kyron"); // the giver, when not given

    errors.clear();
    MV_CHECK(!game::ParseQuest(R"({ "id": "q", )", "quests/q.json", q, errors));
    MV_CHECK(Mentions(errors, "quests/q.json: isn't valid JSON near line 1"));

    errors.clear();
    std::string typo = kMinimalQuest;
    typo.replace(typo.find("\"title\""), 7, "\"tilte\"");
    MV_CHECK(!game::ParseQuest(typo, "quests/q.json", q, errors));
    MV_CHECK(Mentions(errors, "tilte: isn't a field here"));
    MV_CHECK(Mentions(errors, "title: is missing"));

    errors.clear();
    std::string duplicate = kMinimalQuest;
    const auto first = duplicate.find('{', duplicate.find("objectives"));
    duplicate.insert(first, duplicate.substr(first, duplicate.find('}', first) - first + 1) + ",");
    MV_CHECK(!game::ParseQuest(duplicate, "quests/q.json", q, errors));
    MV_CHECK(Mentions(errors, "duplicate objective id"));
    errors.clear();
    std::string badType = kMinimalQuest;
    badType.replace(badType.find("turn_in"), 7, "slay");
    MV_CHECK(!game::ParseQuest(badType, "quests/q.json", q, errors));
    MV_CHECK(Mentions(errors, "objectives[0].type: \"slay\" isn't an objective type"));
}

MV_TEST("Quest files: references to unknown NPCs, items and quests are caught")
{
    game::Content content;
    game::QuestDef q;
    std::vector<std::string> errors;
    MV_CHECK(game::ParseQuest(kMinimalQuest, "quests/q.json", q, errors));
    q.giver = "nobody";
    q.requiresQuests = {"missing"};
    q.itemRewards = {{"gold_crown", 1}};
    content.quests.push_back(q);
    game::CheckContent(content, errors);
    MV_CHECK(Mentions(errors, "giver: there's no NPC called \"nobody\""));
    MV_CHECK(Mentions(errors, "requires.quests: there's no quest called \"missing\""));
    MV_CHECK(Mentions(errors, "rewards.items[0].item: there's no item called \"gold_crown\""));

    // Requirements that loop back mean the quest can never be offered.
    game::Content loop;
    game::QuestDef a = q, b = q;
    a.id = "a", a.giver = "kyron", a.requiresQuests = {"b"}, a.itemRewards.clear();
    b.id = "b", b.giver = "kyron", b.requiresQuests = {"a"}, b.itemRewards.clear();
    loop.quests = {a, b};
    errors.clear();
    game::CheckContent(loop, errors);
    MV_CHECK(Mentions(errors, "loop back"));
}

MV_TEST("A quest written as data runs: offer, item rewards, and hand-in to another NPC")
{
    const game::Content shipped = game::GetContent();
    game::Content content;
    game::QuestDef q;
    std::vector<std::string> errors;
    MV_CHECK(game::ParseQuest(R"({
        "id": "errand", "title": "An Errand", "location": "Gate", "giver": "kyron", "turnIn": "carla",
        "requires": { "level": 1 },
        "description": "d", "completedText": "c",
        "objectives": [
            { "id": "step_1", "type": "have_item", "text": "Get two logs.", "item": "logs", "count": 2 },
            { "id": "step_2", "type": "turn_in", "text": "Take them to Carla." }
        ],
        "onComplete": [{ "do": "take_item", "item": "logs", "count": 2, "message": "You hand over the logs." }],
        "rewards": { "xp": 40, "items": [{ "item": "stone_axe" }] },
        "dialogue": { "offer": ["Fetch logs."], "active": ["Still waiting."], "turnIn": ["Thank you."], "complete": ["Done, then."] }
    })", "quests/errand.json", q, errors));
    content.quests.push_back(q);
    game::CheckContent(content, errors);
    MV_CHECK(errors.empty());
    game::SetContent(content);

    game::Character c = game::NewCharacter();
    MV_CHECK(game::QuestMarkerFor(c, "kyron") == "!" && game::DialogueFor(c, "kyron").front() == "Fetch logs.");
    game::Events events;
    game::FinishConversation(c, "kyron", events);
    MV_CHECK(c.quests.Stage("errand") == QuestStage::Active && game::DialogueFor(c, "kyron").front() == "Still waiting.");

    c.bag.Add("logs", 1);
    game::UpdateObjectives(c);
    MV_CHECK(game::QuestMarkerFor(c, "carla").empty()); // one log isn't enough
    c.bag.Add("logs", 1);
    game::UpdateObjectives(c);
    MV_CHECK(game::QuestMarkerFor(c, "carla") == "?" && game::DialogueFor(c, "carla").front() == "Thank you.");

    events.clear();
    const std::int64_t xp = c.experience.Total();
    game::FinishConversation(c, "carla", events);
    MV_CHECK(c.quests.Stage("errand") == QuestStage::Complete);
    MV_CHECK(!c.bag.Has("logs") && c.bag.Has("stone_axe"));
    MV_CHECK(c.experience.Total() == xp + 40);
    MV_CHECK(game::DialogueFor(c, "kyron").front() == "Done, then.");

    // A reload can move an objective or insert one ahead of it.
    QuestLog active = c.quests;
    active.Restore("errand", QuestStage::Active, {true, false}, {2, 0});
    auto& steps = content.quests[0].objectives;
    std::swap(steps[0], steps[1]);
    steps.insert(steps.begin(), steps.back());
    steps.front().id = "new_step";
    game::SetContent(content);
    game::RefreshQuests(active);
    const auto& restored = active.Find("errand")->objectives;
    MV_CHECK(!restored[0].done && !restored[1].done && restored[2].done && restored[2].progress == 2);

    // Changing the words keeps the progress.
    content.quests[0].title = "A Better Name";
    game::SetContent(content);
    game::RefreshQuests(c.quests);
    MV_CHECK(c.quests.Find("errand")->title == "A Better Name" && c.quests.Stage("errand") == QuestStage::Complete);

    game::SetContent(shipped);
}

MV_TEST("A character already past a newly added quest isn't sent back for it")
{
    // Made before "A Strong Back" existed: reported for duty and already working on the logs.
    game::Character c = game::NewCharacter();
    c.quests.Restore("report_for_duty", QuestStage::Complete, {true});
    c.quests.Restore("logs_for_carla", QuestStage::Active, {false, false});
    c.quests.Restore("help_carla", QuestStage::NotStarted, {});
    game::RefreshQuests(c.quests);
    MV_CHECK(c.quests.Stage("help_carla") == QuestStage::Complete);
    MV_CHECK(game::QuestMarkerFor(c, "kylia").empty());
}

MV_TEST("Quest objectives can say where they're done, for the maps")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    const game::QuestDef* q = game::GetContent().FindQuest("holding_the_gate");
    MV_CHECK(q && q->objectives[0].areaRadius == 12.0f && q->objectives[0].areaCenter == glm::vec2(-34.0f, -68.0f));
    MV_CHECK(q->objectives[1].areaRadius == 0.0f); // the hand-in: nowhere in particular
}

MV_TEST("Quests remember the order they were finished in, for the Quest Log")
{
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    game::Character c = game::NewCharacter();
    c.quests.SetStage("help_carla", QuestStage::Complete);
    c.quests.SetStage("report_for_duty", QuestStage::Complete);
    MV_CHECK(c.quests.Find("help_carla")->completedOrder == 1 && c.quests.Find("report_for_duty")->completedOrder == 2);
    c.quests.SetStage("kill_pig", QuestStage::Active);
    MV_CHECK(c.quests.Find("kill_pig")->completedOrder == 0);

    // Kept through the trip to the client and a content reload.
    net::Progress got;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), got) && got.character.quests.Find("report_for_duty")->completedOrder == 2);
    game::RefreshQuests(c.quests);
    MV_CHECK(c.quests.Find("help_carla")->completedOrder == 1);
}

MV_TEST("Items come from their data files, each with a value")
{
    MV_CHECK(AllItems().size() >= 21);
    for (const ItemDef& item : AllItems()) MV_CHECK(item.value > 0);
    const ItemDef* axe = FindItem("stone_axe");
    MV_CHECK(axe && axe->tool == ToolKind::Axe && axe->toolTier == 1 && axe->slot == EquipSlot::MainHand && axe->damageMax == 4);
    const ItemDef* coins = FindItem("coins");
    MV_CHECK(coins && coins->currency && coins->stackable);
    MV_CHECK(FindItem("cooked_trout") && FindItem("cooked_trout")->heals == 8);
}

MV_TEST("Dialogue reloads reuse the catalogue and changed items retire after the last reader")
{
    const auto original = game::GetContent();
    auto character = game::NewCharacter();
    MV_CHECK(character.bag.Add("logs", 3) == 3);
    character.gear.Set(EquipSlot::Head, "stone_helmet");
    const auto originalRules = game::CompatibilityId(1);
    for (int i = 0; i < 32; ++i) {
        auto next = game::GetContent();
        next.npcs.front().lines.front().pages = {std::to_string(i)};
        next.ReplaceItems(AllItems()); // Simulate parsing unchanged item files again.
        game::SetContent(std::move(next));
        MV_CHECK(game::GetContent().ItemSnapshot() == original.ItemSnapshot());
    }
    for (int i = 1; i <= 32; ++i) {
        std::weak_ptr retired = game::GetContent().ItemSnapshot();
        auto items = AllItems();
        const auto name = "Logs " + std::to_string(i);
        for (auto& item : items) {
            if (item.id == "logs") item.name = name;
            if (item.id == "stone_helmet" && i > 1) item.armour = i;
        }
        SetItems(std::move(items));
        if (i == 1) MV_CHECK(game::CompatibilityId(1) == originalRules); // Display-only edit.
        else MV_CHECK(retired.expired() && game::Armour(character) == i);
        MV_CHECK(character.bag.Count("logs") == 3 && FindItem("logs")->name == name);
        MV_CHECK(character.gear.In(EquipSlot::Head) == "stone_helmet");
    }
    game::SetContent(original);
}

MV_TEST("Retired item IDs must map directly to one current definition")
{
    std::vector<std::string> errors;
    ItemDef item;
    MV_CHECK(game::ParseItem(R"({"id":"logs","legacyIds":["old_logs"],"name":"Logs","description":"Wood","icon":"logs","value":4})",
        "items/logs.json", item, errors));
    MV_CHECK(item.legacyIds == std::vector<std::string>{"old_logs"});
    game::Content content;
    auto first = item;
    content.ReplaceItems({first});
    game::CheckContent(content, errors);
    MV_CHECK(errors.empty());
    item.id = "other";
    content.ReplaceItems({first, item});
    game::CheckContent(content, errors);
    MV_CHECK(Mentions(errors, "legacyIds"));
    errors.clear();
    item.legacyIds = {"logs"};
    content.ReplaceItems({first, item});
    game::CheckContent(content, errors);
    MV_CHECK(Mentions(errors, "legacyIds"));
    errors.clear();
    item.legacyIds = {"a", "a"};
    content.ReplaceItems({first, item});
    game::CheckContent(content, errors);
    MV_CHECK(Mentions(errors, "legacyIds"));
}

MV_TEST("An item file with a mistake is reported")
{
    std::vector<std::string> errors;
    ItemDef item;
    MV_CHECK(!game::ParseItem(R"({"id": "x", "name": "X", "description": "d", "icon": "nope", "slot": "tail", "value": 3, "colour": 1})",
        "items/x.json", item, errors));
    MV_CHECK(Mentions(errors, "icon") && Mentions(errors, "slot") && Mentions(errors, "colour"));
    errors.clear();
    MV_CHECK(!game::ParseItem(R"({"id": "x", "name": "X", "description": "d", "icon": "logs"})", "items/x.json", item, errors));
    MV_CHECK(Mentions(errors, "value"));
}

MV_TEST("The market starts every item at its value, and a price can move and come back")
{
    game::Market market;
    MV_CHECK(market.Price("stone_sword") == FindItem("stone_sword")->value);
    market.SetPrice("stone_sword", 55);
    MV_CHECK(market.Price("stone_sword") == 55);
    market.SetPrice("logs", -4);
    MV_CHECK(market.Price("logs") == 0);
    market.ClearPrice("stone_sword");
    MV_CHECK(market.Price("stone_sword") == FindItem("stone_sword")->value);
    MV_CHECK(market.Price("no_such_thing") == 0);

    game::CurrentMarket().SetPrices({});
    MV_CHECK(game::WorthText("logs", 1) == "Worth 4 coins");
    MV_CHECK(game::WorthText("logs", 300) == "Worth 4 coins each (1,200 in all)");
    MV_CHECK(game::WorthText("coins", 10).empty());
}

MV_TEST("Market prices go across the network")
{
    net::MarketPrices out;
    out.prices = {{"logs", 7}, {"stone_sword", 52}};
    const auto bytes = net::Encode(out);
    net::MarketPrices in;
    MV_CHECK(net::Decode(bytes, in));
    MV_CHECK(in.prices == out.prices);
    MV_CHECK(net::PeekType(bytes) && *net::PeekType(bytes) == net::MessageType::MarketPrices);
}
