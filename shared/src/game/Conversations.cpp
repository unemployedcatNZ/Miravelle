#include "miravelle/shared/game/Conversations.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/game/QuestProgress.h"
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
};

Talk TalkWith(const Character& c, const std::string& npc)
{
    const Content& content = GetContent();
    if (!NpcPresent(c, npc)) return {};
    // A quest you can hand in to them comes first, then one they can give you, then one you're doing for them.
    for (const QuestDef& q : content.quests) {
        if (q.TurnsInTo(npc) && ReadyToHandIn(c, q)) return {Talk::Then::HandIn, &q, &q.turnInPages};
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
        int needed = 0;
        for (const ItemReward& r : talk.quest->itemRewards) {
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
            for (const ItemReward& r : talk.quest->itemRewards) {
                const ItemDef* item = FindItem(r.item);
                GiveItem(c, r.item, r.count, item ? "Reward: " + item->name + (r.count > 1 ? std::format(" \xC3\x97{}", r.count) : "") : "", events);
            }
            if (talk.quest->id == kNecromancyQuest) {
                // Morrigan dresses you himself: the robes go straight on, and what you wore before goes in the bag.
                for (const ItemReward& r : talk.quest->itemRewards) {
                    for (int slot = 0; slot < Inventory::kSlots; ++slot) {
                        if (c.bag.Slots()[static_cast<std::size_t>(slot)].item == r.item) {
                            Equip(c, slot, events);
                            break;
                        }
                    }
                }
                events.push_back({.type = EventType::Message, .text = "You are now a Necromancer. Your spells are on your action bar: press 1 for Shadow Blast, 2 for Raise Dead."});
            }
        }
    }
    UpdateObjectives(c);
}

} // namespace mv::game
