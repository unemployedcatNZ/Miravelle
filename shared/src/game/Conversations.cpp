#include "miravelle/shared/game/Conversations.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/game/QuestProgress.h"
#include "miravelle/shared/game/Spells.h"
#include "miravelle/shared/game/StorageAccess.h"
#include "miravelle/shared/game/StoryPhases.h"

#include <algorithm>
#include <format>

namespace mv::game {

namespace {

bool Holds(const Character& c, const Condition& cond)
{
    const QuestStage stage = c.quests.Stage(cond.quest);
    switch (cond.is) {
    case Condition::Is::NotStarted: return stage == QuestStage::NotStarted;
    case Condition::Is::Active: return stage == QuestStage::Active;
    case Condition::Is::Complete: return stage == QuestStage::Complete;
    case Condition::Is::Started: return stage != QuestStage::NotStarted;
    case Condition::Is::NotComplete: return stage != QuestStage::Complete;
    }
    return false;
}

// Offered to this character now: not started, and the level and earlier quests it needs are done.
bool OnOffer(const Character& c, const QuestDef& q)
{
    if (c.quests.Stage(q.id) != QuestStage::NotStarted || c.experience.Level() < q.requiresLevel) return false;
    if (q.requiresClass != CharacterClass::None && q.requiresClass != c.characterClass) return false;
    return std::all_of(q.requiresQuests.begin(), q.requiresQuests.end(), [&](const std::string& r) { return c.quests.Stage(r) == QuestStage::Complete; });
}

// Under way with every objective but handing it in done.
bool ReadyToHandIn(const Character& c, const QuestDef& q)
{
    const Quest* quest = c.quests.Find(q.id);
    if (!quest || quest->stage != QuestStage::Active) return false;
    for (std::size_t i = 0; i < q.objectives.size(); ++i) {
        if (q.objectives[i].type != ObjectiveDef::Type::TurnIn && (i >= quest->objectives.size() || !quest->objectives[i].done)) return false;
    }
    return true;
}

// What talking to an NPC comes to: the words, and what hearing them out does.
struct Talk {
    enum class Then { Nothing, Accept, HandIn } then = Then::Nothing;
    const QuestDef* quest = nullptr;
    const std::vector<std::string>* pages = nullptr;
    const QuestPath* path = nullptr; // HandIn: the class this would make you
};

Talk TalkWith(const Character& c, const std::string& npc)
{
    const Content& content = GetContent();
    if (!NpcPresent(c, npc)) return {};
    // A quest you can hand in to them comes first, then one they can give you, then one you're doing for them.
    for (const QuestDef& q : content.quests) {
        if (!q.TurnsInTo(npc) || !ReadyToHandIn(c, q)) continue;
        const QuestPath* path = q.PathWith(npc);
        return {Talk::Then::HandIn, &q, path ? &path->pages : &q.turnInPages, path};
    }
    for (const QuestDef& q : content.quests) {
        if (q.giver == npc && OnOffer(c, q)) return {Talk::Then::Accept, &q, &q.offer};
    }
    for (const QuestDef& q : content.quests) {
        if (q.giver == npc && c.quests.Stage(q.id) == QuestStage::Active && !q.active.empty()) return {Talk::Then::Nothing, &q, &q.active};
    }
    // Then their everyday lines, the first that applies.
    if (const NpcDialogue* n = content.FindNpc(npc)) {
        for (const NpcLine& line : n->lines) {
            if (std::all_of(line.when.begin(), line.when.end(), [&](const Condition& cond) { return Holds(c, cond); })) {
                return {Talk::Then::Nothing, nullptr, &line.pages};
            }
        }
    }
    // Last, a word about the most recent quest done for them.
    for (auto it = content.quests.rbegin(); it != content.quests.rend(); ++it) {
        if (it->giver == npc && c.quests.Stage(it->id) == QuestStage::Complete && !it->complete.empty()) return {Talk::Then::Nothing, &*it, &it->complete};
    }
    return {};
}

// Takes up a class: its skills are yours, and the trainer dresses you themselves. Their order's things go straight on,
// and what you wore before goes in the bag.
void TakeUpPath(Character& c, const QuestPath& path, Events& events)
{
    c.characterClass = path.teaches;
    for (const ItemReward& r : path.itemRewards) {
        for (int slot = 0; slot < Inventory::kSlots; ++slot) {
            if (c.bag.Slots()[static_cast<std::size_t>(slot)].item != r.item) continue;
            Equip(c, slot, events);
            break;
        }
    }
    std::string text = std::format("You are now a {}. Your skills are on your action bar:", ClassName(path.teaches));
    int key = 0;
    for (const Spell s : KnownSpells(c)) text += std::format("{} {} for {}", key++ ? "," : " press", key, GetSpell(s).name);
    events.push_back({.type = EventType::Message, .text = text + "."});
}

void Run(Character& c, const Action& a, Events& events)
{
    switch (a.what) {
    case Action::Do::GiveItem:
        GiveItem(c, a.item, a.count, a.message, events);
        break;
    case Action::Do::TakeItem: {
        const int taken = c.bag.Remove(a.item, a.count == 0 ? c.bag.Count(a.item) : a.count);
        if (taken > 0 && !a.message.empty()) {
            std::string text = taken > 1 && !a.messageMany.empty() ? a.messageMany : a.message;
            if (const auto at = text.find("{count}"); at != std::string::npos) text.replace(at, 7, std::to_string(taken));
            events.push_back({.type = EventType::Message, .text = std::move(text)});
        }
        break;
    }
    case Action::Do::UnlockSkill:
        UnlockSkill(c, a.skill, events);
        if (!a.message.empty()) events.push_back({.type = EventType::Message, .text = a.message});
        break;
    }
}

} // namespace

std::vector<std::string> DialogueFor(const Character& c, const std::string& npc)
{
    const Talk talk = TalkWith(c, npc);
    return talk.pages ? *talk.pages : std::vector<std::string>{"..."};
}

std::vector<QuestQuestion> QuestionsFor(const Character& c, const std::string& npc)
{
    const Talk talk = TalkWith(c, npc);
    return talk.then == Talk::Then::Accept && talk.quest ? talk.quest->questions : std::vector<QuestQuestion>{};
}

CharacterClass ClassOffered(const Character& c, const std::string& npc)
{
    const Talk talk = TalkWith(c, npc);
    return talk.path ? talk.path->teaches : CharacterClass::None;
}

CharacterClass TrainerOf(const std::string& npc)
{
    for (const QuestDef& q : GetContent().quests) {
        if (const QuestPath* path = q.PathWith(npc)) return path->teaches;
    }
    return CharacterClass::None;
}

std::string QuestMarkerFor(const Character& c, const std::string& npc)
{
    const Content& content = GetContent();
    if (!NpcPresent(c, npc)) return {};
    for (const QuestDef& q : content.quests) {
        if (q.TurnsInTo(npc) && ReadyToHandIn(c, q)) return "?";
    }
    for (const QuestDef& q : content.quests) {
        if (q.giver == npc && OnOffer(c, q)) return "!";
    }
    return {};
}

void FinishConversation(Character& c, const std::string& npc, Events& events)
{
    const Talk talk = TalkWith(c, npc);
    if (talk.then == Talk::Then::Accept && c.quests.SetStage(talk.quest->id, QuestStage::Active)) {
        events.push_back({.type = EventType::QuestStarted, .id = talk.quest->id});
        for (const Action& a : talk.quest->onAccept) Run(c, a, events);
    } else if (talk.then == Talk::Then::HandIn) {
        // Room for what you're given first, or it would be lost.
        std::vector<ItemReward> rewards = talk.quest->itemRewards;
        if (talk.path) rewards.insert(rewards.end(), talk.path->itemRewards.begin(), talk.path->itemRewards.end());
        int needed = 0;
        for (const ItemReward& r : rewards) {
            if (const ItemDef* item = FindItem(r.item); item && !item->currency && !(item->stackable && c.bag.Has(r.item))) ++needed;
        }
        if (needed > c.bag.FreeSlots()) {
            events.push_back({.type = EventType::Message,
                .text = std::format("Make room in your bag first: you need {} free spaces for what you're being given.", needed), .warning = true});
            return;
        }
        for (const Action& a : talk.quest->onComplete) Run(c, a, events);
        if (c.quests.SetStage(talk.quest->id, QuestStage::Complete)) {
            events.push_back({.type = EventType::QuestCompleted, .id = talk.quest->id});
            GainExperience(c, talk.quest->xpReward, talk.quest->title, events);
            if (talk.quest->id == kToolbeltQuest) {
                events.push_back({.type = EventType::Message, .text = "You can now carry your tools on your toolbelt. See it in your Character window."});
                BeltTools(c, events); // every tool you have, straight on
            }
            if (talk.quest->id == kBankQuest) {
                events.push_back({.type = EventType::Message, .text = "You now have an account at the Bank of Brightwater. Speak to any teller to use it."});
                events.push_back({.type = EventType::BankOpened, .id = npc});
            }
            for (const ItemReward& r : rewards) {
                const ItemDef* item = FindItem(r.item);
                GiveItem(c, r.item, r.count, item ? "Reward: " + item->name + (r.count > 1 ? std::format(" \xC3\x97{}", r.count) : "") : "", events);
            }
            if (talk.path) TakeUpPath(c, *talk.path, events);
        }
    }
    UpdateObjectives(c);
}

} // namespace mv::game
