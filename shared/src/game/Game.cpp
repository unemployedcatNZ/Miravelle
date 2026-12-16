#include "miravelle/shared/game/Game.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <numbers>

namespace mv::game {

// ---- Characters ----

Character NewCharacter()
{
    Character c;
    {
        Quest duty;
        duty.id = "report_for_duty";
        duty.title = "Report for Duty";
        duty.giver = "Kyron";
        duty.location = "The Castle";
        duty.description = "Kyron, who commands what remains of the garrison, met me at the castle gate. The defenders are short of every hand "
                           "they had, and he has asked me to report to Lieutenant Kylia in the courtyard beyond the gate.";
        duty.completedText = "I reported to Lieutenant Kylia in the courtyard. My first orders: help Carla, a maid who stayed behind in the village to the east.";
        duty.objectives = {{"Report to Lieutenant Kylia in the castle courtyard."}};
        duty.xpReward = 100;
        c.quests.Add(std::move(duty));
    }
    {
        Quest logs;
        logs.id = "logs_for_carla";
        logs.title = "Logs for Carla";
        logs.giver = "Carla the Maid";
        logs.location = "Abandoned Village";
        logs.description = "Carla, a maid who stayed behind when the village emptied, keeps the fires going for the garrison. "
                           "She gave me a stone axe and asked me to cut down a tree and bring her the logs.";
        logs.completedText = "I felled my first tree and brought the logs to Carla. She told me to keep the axe; I'll need it.";
        logs.objectives = {{"Cut down a tree with your Stone Axe."}, {"Bring the logs to Carla the Maid."}};
        logs.xpReward = 150;
        c.quests.Add(std::move(logs));
    }
    return c;
}

// ---- Rewards ----

int GiveItem(Character& c, const std::string& item, int count, const std::string& message, Events& events)
{
    const int added = c.bag.Add(item, count);
    if (added == 0) {
        events.push_back({.type = EventType::Message, .text = "Your bag is too full to hold any more.", .warning = true});
        return 0;
    }
    events.push_back({.type = EventType::ItemReceived, .id = item, .text = message, .count = added});
    UpdateObjectives(c);
    return added;
}

void GainExperience(Character& c, std::int64_t amount, const std::string& reason, Events& events)
{
    if (amount <= 0) {
        return;
    }
    const int gained = c.experience.Add(amount);
    events.push_back({.type = EventType::Experience, .text = reason, .amount = amount, .count = gained});
}

void UnlockSkill(Character& c, const std::string& id, Events& events)
{
    Skill* skill = c.skills.Find(id);
    if (!skill || skill->unlocked) {
        return;
    }
    skill->unlocked = true;
    events.push_back({.type = EventType::SkillUnlocked, .id = id});
}

void GainSkillXp(Character& c, const std::string& id, std::int64_t amount, Events& events)
{
    Skill* skill = c.skills.Find(id);
    if (!skill || amount <= 0) {
        return;
    }
    const int gained = skill->xp.Add(amount);
    events.push_back({.type = EventType::SkillExperience, .id = id, .amount = amount, .count = gained});
}

void UpdateObjectives(Character& c)
{
    // Logs for Carla: the first step is done while you're carrying logs.
    if (c.quests.Stage("logs_for_carla") == QuestStage::Active) {
        c.quests.SetObjectiveDone("logs_for_carla", 0, c.bag.Has("logs"));
    }
}

// ---- NPCs and quests ----

const std::vector<NpcDef>& TutorialNpcs()
{
    static const std::vector<NpcDef> npcs = [] {
        constexpr float kPi = std::numbers::pi_v<float>;
        const float kyronZ = -47.0f;
        return std::vector<NpcDef>{
            // Kyron stands on the road just outside the castle gate, facing the way travellers arrive.
            {"kyron", "Kyron", {tutorial::RoadCenterX(kyronZ) + 3.0f, kyronZ}, kPi},
            // Lieutenant Kylia holds the courtyard inside the gate, watching the way in.
            {"kylia", "Lieutenant Kylia", {3.0f, -12.0f}, kPi},
            // Carla the Maid keeps house in the village square, looking out toward the lane from the castle.
            {"carla", "Carla the Maid", tutorial::kVillageCenter + glm::vec2(10.0f, -1.0f), kPi * 0.5f},
        };
    }();
    return npcs;
}

const NpcDef* FindNpc(const std::string& id)
{
    for (const NpcDef& npc : TutorialNpcs()) {
        if (npc.id == id) {
            return &npc;
        }
    }
    return nullptr;
}

std::vector<std::string> DialogueFor(const Character& c, const std::string& npc)
{
    // Placeholder words for the opening quest; the real script comes later.
    const QuestStage duty = c.quests.Stage("report_for_duty");
    if (npc == "kyron") {
        switch (duty) {
        case QuestStage::NotStarted:
            return {
                "Easy there, traveller. You have the look of someone who has walked a long, hard road to reach these gates.",
                "I am Kyron. What remains of the garrison answers to me now. Velthymyr has known kinder days than these.",
                "We are short of every hand we had. If you can hold a blade, you can earn your bread here.",
                "Go through the gate and report to Lieutenant Kylia in the courtyard. Tell the lieutenant I sent you.",
            };
        case QuestStage::Active:
            return {"Lieutenant Kylia is in the courtyard, just past the gate. Go on, report for duty."};
        case QuestStage::Complete:
            return {"So the lieutenant has put you to work. Good. Do as Kylia says and you may yet live to see the mainland."};
        }
    }
    if (npc == "kylia") {
        switch (duty) {
        case QuestStage::NotStarted:
            return {"I have no time for strangers. If you mean to be of use, speak with Kyron at the gate first."};
        case QuestStage::Active:
            return {
                "Kyron sent you? Then stand straight when you speak to me.",
                "Lieutenant Kylia, of what is left of the castle guard. We held these walls for nine days. Most of my soldiers are still out there.",
                "You are under my command now, recruit, and here are your first orders.",
                "Carla, a maid, stayed behind when the village to the east emptied. She keeps our fires going, and she needs a strong back. Go and help her.",
            };
        case QuestStage::Complete:
            if (c.quests.Stage("logs_for_carla") == QuestStage::Complete) {
                return {"Carla says you swing an axe well enough. Good. Rest while you can, recruit."};
            }
            return {"Carla is waiting for you in the village to the east, recruit. Off you go."};
        }
    }
    if (npc == "carla") {
        if (duty != QuestStage::Complete) {
            return {"Oh! A new face. You'll want to see the soldiers up at the castle first, dear. They'll not thank me for keeping you."};
        }
        switch (c.quests.Stage("logs_for_carla")) {
        case QuestStage::NotStarted:
            return {
                "The lieutenant sent you? Bless her. I'm Carla. I kept house for the families here, before the siege came and they all fled.",
                "Somebody has to keep the fires going for the soldiers, and every woodpile in the village is burned or buried.",
                "Here, take this. It's only a stone axe, but it'll bite. There are good trees just past the houses, on the castle side of the village.",
                "Take it in hand first (open your Bag and click it), then cut one down and bring me the logs. And mind your fingers, dear.",
            };
        case QuestStage::Active:
            if (c.bag.Has("logs")) {
                return {
                    "Oh, lovely! Those will keep the fires burning a good while.",
                    "You've a knack for it. Keep that axe, you'll want it again before long.",
                };
            }
            return {"The trees are just past the houses, on the castle side of the village. Click on one to start chopping, then bring me the logs."};
        case QuestStage::Complete:
            return {"Thank you again, dear. Those logs are already crackling away."};
        }
    }
    return {"..."};
}

std::string QuestMarkerFor(const Character& c, const std::string& npc)
{
    const QuestStage duty = c.quests.Stage("report_for_duty");
    if (npc == "kyron" && duty == QuestStage::NotStarted) {
        return "!";
    }
    if (npc == "kylia" && duty == QuestStage::Active) {
        return "?";
    }
    if (npc == "carla" && duty == QuestStage::Complete) {
        const QuestStage logs = c.quests.Stage("logs_for_carla");
        if (logs == QuestStage::NotStarted) {
            return "!";
        }
        if (logs == QuestStage::Active && c.bag.Has("logs")) {
            return "?";
        }
    }
    return {};
}

namespace {

void StartQuest(Character& c, const std::string& id, Events& events)
{
    if (c.quests.SetStage(id, QuestStage::Active)) {
        events.push_back({.type = EventType::QuestStarted, .id = id});
    }
}

void CompleteQuest(Character& c, const std::string& id, Events& events)
{
    const Quest* quest = c.quests.Find(id);
    if (quest && c.quests.SetStage(id, QuestStage::Complete)) {
        events.push_back({.type = EventType::QuestCompleted, .id = id});
        GainExperience(c, quest->xpReward, quest->title, events);
    }
}

} // namespace

bool Equip(Character& c, int bagSlot, Events& events)
{
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots) return false;
    const Inventory::Slot from = c.bag.Slots()[static_cast<std::size_t>(bagSlot)];
    const ItemDef* def = from.item.empty() ? nullptr : FindItem(from.item);
    if (!def || !def->Equippable()) {
        if (def) events.push_back({.type = EventType::Message, .text = "You can't equip " + def->name + ".", .warning = true});
        return false;
    }
    // A swap: what was in the slot takes the item's place in the bag.
    const std::string previous = c.gear.In(def->slot);
    c.bag.SetSlot(bagSlot, previous.empty() ? Inventory::Slot{} : Inventory::Slot{previous, 1});
    c.gear.Set(def->slot, def->id);
    if (!previous.empty()) {
        events.push_back({.type = EventType::Unequipped, .id = previous, .count = static_cast<std::int32_t>(def->slot)});
    }
    events.push_back({.type = EventType::Equipped, .id = def->id, .count = static_cast<std::int32_t>(def->slot)});
    return true;
}

bool Unequip(Character& c, EquipSlot slot, Events& events)
{
    if (slot >= EquipSlot::Count) return false;
    const std::string item = c.gear.In(slot);
    if (item.empty()) return false;
    if (c.bag.FreeSlots() == 0) {
        events.push_back({.type = EventType::Message, .text = "Your bag is full.", .warning = true});
        return false;
    }
    c.bag.Add(item, 1);
    c.gear.Set(slot, {});
    events.push_back({.type = EventType::Unequipped, .id = item, .count = static_cast<std::int32_t>(slot)});
    return true;
}

bool HoldingAxe(const Character& c) { return c.gear.In(EquipSlot::MainHand) == "stone_axe"; }

void FinishConversation(Character& c, const std::string& npc, Events& events)
{
    const QuestStage duty = c.quests.Stage("report_for_duty");
    if (npc == "kyron" && duty == QuestStage::NotStarted) {
        StartQuest(c, "report_for_duty", events);
    } else if (npc == "kylia" && duty == QuestStage::Active) {
        CompleteQuest(c, "report_for_duty", events);
    } else if (npc == "carla" && duty == QuestStage::Complete) {
        const QuestStage logs = c.quests.Stage("logs_for_carla");
        if (logs == QuestStage::NotStarted) {
            StartQuest(c, "logs_for_carla", events);
            GiveItem(c, "stone_axe", 1, "Carla hands you a Stone Axe.", events);
            UnlockSkill(c, "lumbering", events);
        } else if (logs == QuestStage::Active && c.bag.Has("logs")) {
            const int given = c.bag.Remove("logs", c.bag.Count("logs"));
            events.push_back({.type = EventType::Message, .text = given == 1 ? "You give Carla the logs." : std::format("You give Carla {} logs.", given)});
            CompleteQuest(c, "logs_for_carla", events);
        }
    }
    UpdateObjectives(c);
}

// ---- Trees ----

namespace {
constexpr char kTreeMagic[8] = {'M', 'V', 'T', 'R', 'E', '1', 0, 0};
}

std::vector<std::uint8_t> SaveTrees(const std::vector<TreeInfo>& trees)
{
    std::vector<std::uint8_t> out(kTreeMagic, kTreeMagic + 8);
    const auto count = static_cast<std::uint32_t>(trees.size());
    out.resize(12 + trees.size() * 16);
    std::memcpy(out.data() + 8, &count, 4);
    for (std::size_t i = 0; i < trees.size(); ++i) {
        const float f[4] = {trees[i].base.x, trees[i].base.y, trees[i].base.z, trees[i].trunkRadius};
        std::memcpy(out.data() + 12 + i * 16, f, 16);
    }
    return out;
}

bool LoadTrees(std::span<const std::uint8_t> data, std::vector<TreeInfo>& trees)
{
    if (data.size() < 12 || !std::equal(kTreeMagic, kTreeMagic + 8, data.begin())) {
        return false;
    }
    std::uint32_t count = 0;
    std::memcpy(&count, data.data() + 8, 4);
    if (data.size() != 12 + static_cast<std::size_t>(count) * 16) {
        return false;
    }
    trees.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        float f[4];
        std::memcpy(f, data.data() + 12 + static_cast<std::size_t>(i) * 16, 16);
        trees[i] = {{f[0], f[1], f[2]}, f[3]};
    }
    return true;
}

TreeField::TreeField(std::vector<TreeInfo> trees)
    : m_trees(std::move(trees))
    , m_downFor(m_trees.size(), -1.0f)
{
}

void TreeField::Fell(std::uint32_t tree)
{
    if (Standing(tree)) {
        m_downFor[tree] = 0.0f;
    }
}

void TreeField::SetStanding(std::uint32_t tree)
{
    if (tree < m_trees.size()) {
        m_downFor[tree] = -1.0f;
    }
}

void TreeField::Update(float deltaSeconds, Events& events)
{
    for (std::uint32_t i = 0; i < m_downFor.size(); ++i) {
        if (m_downFor[i] >= 0.0f && (m_downFor[i] += deltaSeconds) >= kRegrowSeconds) {
            m_downFor[i] = -1.0f;
            events.push_back({.type = EventType::TreeRegrown, .tree = i});
        }
    }
}

std::vector<std::uint32_t> TreeField::Felled() const
{
    std::vector<std::uint32_t> felled;
    for (std::uint32_t i = 0; i < m_downFor.size(); ++i) {
        if (m_downFor[i] >= 0.0f) felled.push_back(i);
    }
    return felled;
}

namespace {

float DistanceToTree(const TreeField& trees, std::uint32_t tree, glm::vec2 position)
{
    const TreeInfo& t = trees.Info(tree);
    return glm::distance(position, glm::vec2(t.base.x, t.base.z)) - t.trunkRadius;
}

} // namespace

bool StartChopping(const Character& c, Chopping& chop, const TreeField& trees, std::uint32_t tree, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        chop = {};
        events.push_back({.type = EventType::ChopStopped, .tree = tree});
        if (why) events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    if (tree >= trees.Count()) {
        return refuse(nullptr);
    }
    if (!HoldingAxe(c)) {
        return refuse(c.bag.Has("stone_axe") ? "Equip your Stone Axe first: open your Bag (B) and click it."
                                             : "You need an axe to chop down this tree.");
    }
    if (!trees.Standing(tree)) {
        return refuse("That tree has already been cut down.");
    }
    if (DistanceToTree(trees, tree, position) > kChopReach + 0.75f) { // a little slack for lag
        return refuse("You're too far away to reach that tree.");
    }
    chop = {static_cast<int>(tree), 0.0f, 0};
    return true;
}

void UpdateChopping(Character& c, Chopping& chop, TreeField& trees, glm::vec2 position, float deltaSeconds, std::mt19937& random,
    Events& own, Events& world)
{
    if (chop.tree < 0) {
        return;
    }
    const auto tree = static_cast<std::uint32_t>(chop.tree);
    // Walking off, losing the axe, or someone else felling it stops the work.
    if (!trees.Standing(tree) || DistanceToTree(trees, tree, position) > kChopLeaveReach + 0.5f || !HoldingAxe(c)) {
        own.push_back({.type = EventType::ChopStopped, .tree = tree});
        chop = {};
        return;
    }
    const float before = chop.time;
    chop.time += deltaSeconds;
    // A blow lands kBlowFraction of the way through each swing.
    const int blowsBefore = static_cast<int>(std::floor(before / kChopSeconds + (1.0f - kBlowFraction)));
    const int blowsNow = static_cast<int>(std::floor(chop.time / kChopSeconds + (1.0f - kBlowFraction)));
    for (int blow = blowsBefore; blow < blowsNow; ++blow) {
        ++chop.blows;
        // Each blow has a chance of felling the tree, better with a higher Lumbering level.
        const int level = c.skills.Level("lumbering");
        const float chance = std::min(0.9f, 0.28f + 0.02f * static_cast<float>(level - 1));
        if (std::uniform_real_distribution<float>(0.0f, 1.0f)(random) < chance || chop.blows >= kMaxBlows) {
            trees.Fell(tree);
            world.push_back({.type = EventType::TreeFelled, .tree = tree, .position = position});
            own.push_back({.type = EventType::ChopStopped, .tree = tree});
            chop = {};
            if (GiveItem(c, "logs", 1, "You get some logs.", own) > 0) {
                GainSkillXp(c, "lumbering", kXpPerLog, own);
            }
            return;
        }
    }
}

// ---- Developer shortcuts ----

void ApplyDevSetup(Character& c, const DevSetup& setup)
{
    for (const auto& [id, stage] : setup.quests) {
        c.quests.SetStage(id, stage);
        if (id == "logs_for_carla") { // as if Carla had given us the axe
            c.quests.SetStage("report_for_duty", QuestStage::Complete);
            if (Skill* s = c.skills.Find("lumbering")) s->unlocked = true;
            if (!c.bag.Has("stone_axe") && !c.gear.Wearing("stone_axe")) c.bag.Add("stone_axe");
        }
    }
    for (const auto& [item, count] : setup.items) {
        c.bag.Add(item, count);
        if (item == "stone_axe") {
            if (Skill* s = c.skills.Find("lumbering")) s->unlocked = true;
        }
    }
    if (setup.xp > 0) {
        c.experience = Experience(setup.xp);
    }
    // Shortcuts are for testing what comes next, so an axe handed over this way goes straight into your hand.
    if (c.gear.In(EquipSlot::MainHand).empty()) {
        for (int i = 0; i < Inventory::kSlots; ++i) {
            if (c.bag.Slots()[static_cast<std::size_t>(i)].item == "stone_axe") {
                Events ignored;
                Equip(c, i, ignored);
                break;
            }
        }
    }
    UpdateObjectives(c);
}

} // namespace mv::game
