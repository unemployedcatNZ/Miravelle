#include "miravelle/shared/game/Combat.h"

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/QuestProgress.h"

#include <algorithm>
#include <format>

// What a kill leaves behind: loot, quest credit, and food to eat afterwards.
namespace mv::game {

void CreditKill(Character& c, const std::string& creature, Events* own, bool skilled)
{
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        const Quest* quest = c.quests.Find(def.id);
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            const ObjectiveDef& o = def.objectives[i];
            if (o.type != ObjectiveDef::Type::Kill || o.creature != creature) continue;
            if (!quest || i >= quest->objectives.size() || quest->objectives[i].done) continue;
            if (o.withSkills && !skilled) {
                if (own) own->push_back({.type = EventType::Message, .text = "That one doesn't count: use the skills you were taught on them.", .warning = true});
                continue;
            }
            const int count = c.quests.CountUp(def.id, i);
            if (count >= o.count) c.quests.SetObjectiveDone(def.id, i, true);
            if (own && o.count > 1) {
                const CreatureDef* kind = GetContent().FindCreature(creature);
                const std::string name = kind ? kind->name : creature;
                own->push_back({.type = EventType::QuestProgress, .text = std::format("Killed {}/{} {}s", std::min(count, o.count), o.count, name)});
            }
        }
    }
}

bool CreatureWorld::CanLoot(std::uint32_t who, const Creature& c)
{
    return c.state == Creature::State::Dead && c.looter == who && !c.loot.empty();
}

CreatureWorld::LootResult CreatureWorld::Loot(std::uint32_t who, glm::vec2 at, Character& ch, std::uint32_t creature,
    std::optional<int> index, Events& events)
{
    Creature* c = FindMutable(creature);
    if (!c || !CanLoot(who, *c) || !CanSee(ch, *c)) {
        events.push_back({.type = EventType::Message, .text = "There's nothing there to loot.", .warning = true});
        return {};
    }
    if (glm::distance(at, c->position) > kLootReach + 0.5f) { // a little slack for lag
        events.push_back({.type = EventType::Message, .text = "You're too far away to loot that.", .warning = true});
        return {};
    }
    if (!index) return {0, c->loot};
    int taken = 0;
    for (int i = static_cast<int>(c->loot.size()) - 1; i >= 0; --i) {
        if (*index != -1 && i != *index) continue;
        LootItem& item = c->loot[static_cast<std::size_t>(i)];
        const ItemDef* def = FindItem(item.item);
        const std::string name = def ? def->name : item.item;
        const std::string text = def && def->currency ? std::format("You take {} coin{}.", item.count, item.count == 1 ? "" : "s")
                                 : item.count > 1     ? std::format("You take {} {}.", item.count, name)
                                                      : "You take the " + name + ".";
        const int got = GiveItem(ch, item.item, item.count, text, events); // a full bag says so, and it stays on the corpse
        taken += got;
        item.count -= got;
        if (item.count <= 0) c->loot.erase(c->loot.begin() + i);
    }
    return {taken, c->loot};
}

bool Eat(Character& c, Fighter& f, int bagSlot, Events& events)
{
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots) return false;
    const std::string item = c.bag.Slots()[static_cast<std::size_t>(bagSlot)].item;
    const ItemDef* def = FindItem(item);
    if (!def) return false;
    if (def->Raw()) {
        events.push_back({.type = EventType::Message, .text = "You can't eat that raw. It'll need cooking first.", .warning = true});
        return false;
    }
    if (!def->Edible()) {
        events.push_back({.type = EventType::Message, .text = "You can't eat that.", .warning = true});
        return false;
    }
    CreatureWorld::Prepare(c, f);
    if (f.health >= f.maxHealth) {
        events.push_back({.type = EventType::Message, .text = "You're not hungry: your health is already full.", .warning = true});
        return false;
    }
    if (c.bag.Remove(item, 1) != 1) return false;
    const int before = f.health;
    f.health = std::min(f.maxHealth, f.health + def->heals);
    events.push_back({.type = EventType::Ate, .id = item});
    events.push_back({.type = EventType::Message, .text = std::format("You eat the {}. (+{} health)", def->name, f.health - before)});
    UpdateObjectives(c);
    return true;
}

} // namespace mv::game
