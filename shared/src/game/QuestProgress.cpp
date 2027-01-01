#include "miravelle/shared/game/QuestProgress.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/StoryPhases.h"

#include <algorithm>
#include <format>

namespace mv::game {

void UpdateObjectives(Character& c)
{
    // "Have an item" objectives are done while you carry enough of it; "wear an item" ones while it's on.
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            const ObjectiveDef& o = def.objectives[i];
            if (o.type == ObjectiveDef::Type::HaveItem) c.quests.SetObjectiveDone(def.id, i, c.bag.Count(o.item) >= o.count);
            if (o.type == ObjectiveDef::Type::WearItem) c.quests.SetObjectiveDone(def.id, i, c.gear.Wearing(o.item));
        }
    }
}

std::string TrackedObjective(const Character& c, const std::string& quest)
{
    const Quest* q = c.quests.Find(quest);
    if (!q) return {};
    const QuestDef* def = GetContent().FindQuest(quest);
    for (std::size_t i = 0; i < q->objectives.size(); ++i) {
        if (q->objectives[i].done) continue;
        if (def && i < def->objectives.size() && def->objectives[i].type == ObjectiveDef::Type::HaveItem && def->objectives[i].count > 1) {
            const ObjectiveDef& o = def->objectives[i];
            return std::format("{} ({}/{})", q->objectives[i].text, std::min(c.bag.Count(o.item), o.count), o.count);
        }
        if (def && i < def->objectives.size() && def->objectives[i].type == ObjectiveDef::Type::Kill && def->objectives[i].count > 1) {
            const ObjectiveDef& o = def->objectives[i];
            return std::format("{} ({}/{})", q->objectives[i].text, std::min(q->objectives[i].progress, o.count), o.count);
        }
        return q->objectives[i].text;
    }
    return {};
}

std::string CompletedStory(const Character& c, const std::string& quest)
{
    const Quest* q = c.quests.Find(quest);
    if (!q) return {};
    if (const QuestDef* def = GetContent().FindQuest(quest)) {
        for (const QuestPath& path : def->paths) {
            if (path.teaches == c.characterClass) return path.completedText;
        }
    }
    return q->completedText;
}

bool AbandonQuest(Character& c, const std::string& quest, Events& events)
{
    const QuestDef* def = GetContent().FindQuest(quest);
    if (!def || c.quests.Stage(quest) != QuestStage::Active) return false;
    if (quest == kMainlandQuest) {
        events.push_back({.type = EventType::Message, .text = "There's no way back to Velthymyr now.", .warning = true});
        return false;
    }
    for (const Action& a : def->onAccept) {
        if (a.what != Action::Do::GiveItem) continue;
        int left = a.count - c.bag.Remove(a.item, a.count);
        if (const ItemDef* tool = FindItem(a.item); left > 0 && tool && tool->Tool() && c.belt.In(tool->tool) == a.item) { // on the belt
            c.belt.Set(tool->tool, {});
            --left;
        }
        // What's still owed may be in hand or worn.
        for (int s = 0; s < kEquipSlots && left > 0; ++s) {
            const auto slot = static_cast<EquipSlot>(s);
            if (c.gear.In(slot) == a.item) {
                c.gear.Set(slot, {});
                --left;
            }
        }
        if (left < a.count) {
            const ItemDef* item = FindItem(a.item);
            events.push_back({.type = EventType::Message, .text = "You hand back the " + (item ? item->name : a.item) + "."});
        }
    }
    c.quests.SetStage(quest, QuestStage::NotStarted);
    events.push_back({.type = EventType::QuestAbandoned, .id = quest});
    events.push_back({.type = EventType::Message, .text = "Quest abandoned: " + def->title});
    UpdateObjectives(c);
    return true;
}

} // namespace mv::game
