#include "miravelle/shared/game/DevSetup.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/game/QuestProgress.h"

#include <algorithm>
#include <functional>

namespace mv::game {

void ApplyDevSetup(Character& c, const DevSetup& setup)
{
    for (const auto& [id, stage] : setup.quests) {
        // As if everything before it had been done: earlier quests complete, and what accepting it hands over.
        std::vector<std::string> before;
        const std::function<void(const std::string&)> collect = [&](const std::string& q) {
            if (const QuestDef* def = GetContent().FindQuest(q)) {
                for (const std::string& r : def->requiresQuests) {
                    if (std::find(before.begin(), before.end(), r) == before.end()) {
                        collect(r);
                        before.push_back(r);
                    }
                }
            }
        };
        collect(id);
        for (const std::string& r : before) c.quests.SetStage(r, QuestStage::Complete);
        c.quests.SetStage(id, stage);
        // The class a quest is for; failing that, one that was chosen on the way here has to be something.
        if (const QuestDef* def = GetContent().FindQuest(id); def && def->requiresClass != CharacterClass::None) c.characterClass = def->requiresClass;
        for (const QuestDef& def : GetContent().quests) {
            if (c.characterClass == CharacterClass::None && !def.paths.empty() && c.quests.Stage(def.id) == QuestStage::Complete) {
                c.characterClass = def.paths.front().teaches;
            }
        }
        if (const QuestDef* def = GetContent().FindQuest(id); def && stage != QuestStage::NotStarted) {
            for (const Action& a : def->onAccept) {
                if (a.what == Action::Do::UnlockSkill) {
                    if (Skill* s = c.skills.Find(a.skill)) s->unlocked = true;
                } else if (a.what == Action::Do::GiveItem && !c.bag.Has(a.item) && !c.gear.Wearing(a.item)) {
                    c.bag.Add(a.item, a.count);
                }
            }
        }
    }
    for (const auto& [item, count] : setup.items) {
        if (const ItemDef* def = FindItem(item); def && def->currency) {
            c.coins += count; // into the pouch, like every coin
            continue;
        }
        c.bag.Add(item, count);
        if (item == "stone_axe") {
            if (Skill* s = c.skills.Find("lumbering")) s->unlocked = true;
        }
        if (item == "stone_pickaxe") {
            if (Skill* s = c.skills.Find("mining")) s->unlocked = true;
        }
    }
    if (setup.xp > 0) {
        c.experience = Experience(setup.xp);
    }
    // Shortcuts are for testing what comes next, so gear handed over this way goes straight on, where the slot is free.
    for (const auto& [item, count] : setup.items) {
        const ItemDef* def = FindItem(item);
        if (!def || !def->Equippable() || !c.gear.In(def->slot).empty()) continue;
        for (int i = 0; i < Inventory::kSlots; ++i) {
            if (c.bag.Slots()[static_cast<std::size_t>(i)].item == item) {
                Events ignored;
                Equip(c, i, ignored);
                break;
            }
        }
    }
    Events ignored;
    BeltTools(c, ignored); // tools straight onto the belt, if they have one
    UpdateObjectives(c);
}

} // namespace mv::game
