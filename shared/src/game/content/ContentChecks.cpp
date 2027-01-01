#include "miravelle/shared/game/Content.h"

#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/game/Skills.h"
#include "miravelle/shared/game/StorageAccess.h"

#include <format>
#include <set>

// Checks every reference between files: does this quest's giver exist? Does that reward item?
namespace mv::game {

// The checks that need everything loaded at once: ids unique, and every reference between files (quest givers,
// required quests, reward and drop items, dialogue conditions) pointing at something that exists.
void CheckContent(const Content& content, std::vector<std::string>& errors)
{
    const SkillBook skills;
    const auto npcKnown = [](const std::string& id) { return id.empty() || FindNpc(id) != nullptr; };
    // Items: the ones being loaded with this content, or those already in use (tests set content without items).
    const auto findItem = [&](const std::string& id) -> const ItemDef* {
        if (content.Items().empty()) return FindItem(id);
        for (const ItemDef& item : content.Items()) {
            if (item.id == id) return &item;
        }
        return nullptr;
    };
    const auto itemKnown = [&](const std::string& id) { return id.empty() || findItem(id) != nullptr; };
    std::set<std::string> itemIds;
    for (const ItemDef& item : content.Items()) {
        if (!itemIds.insert(item.id).second) errors.push_back("items/" + item.id + ".json: id: another item already uses \"" + item.id + "\"");
    }

    // Reserve canonical IDs first so neither file ordering nor a rename chain can change the result.
    for (const ItemDef& item : content.Items()) {
        for (const auto& old : item.legacyIds) {
            if (old.empty() || !itemIds.insert(old).second) {
                errors.push_back("items/" + item.id + ".json: legacyIds: empty, repeated or already in use: " + old);
            }
        }
    }

    std::set<std::string> ids;
    for (const QuestDef& q : content.quests) {
        const std::string file = "quests/" + q.id + ".json";
        const auto error = [&](const std::string& field, const std::string& what) { errors.push_back(file + ": " + field + ": " + what); };
        if (!ids.insert(q.id).second) error("id", "another quest already uses \"" + q.id + "\"");
        if (!npcKnown(q.giver)) error("giver", "there's no NPC called \"" + q.giver + "\"");
        for (const std::string& t : q.turnIns) {
            if (!npcKnown(t)) error("turnIn", "there's no NPC called \"" + t + "\"");
        }
        for (const std::string& r : q.requiresQuests) {
            if (r == q.id) error("requires.quests", "a quest can't require itself");
            else if (!content.FindQuest(r)) error("requires.quests", "there's no quest called \"" + r + "\"");
        }
        for (std::size_t i = 0; i < q.objectives.size(); ++i) {
            if (q.objectives[i].type == ObjectiveDef::Type::WearItem) {
                const ItemDef* worn = findItem(q.objectives[i].item);
                if (!worn || !worn->Equippable()) error(std::format("objectives[{}].item", i), "\"" + q.objectives[i].item + "\" isn't something you can wear or hold");
            }
            const std::string& creature = q.objectives[i].creature;
            if (!creature.empty() && !content.FindCreature(creature)) {
                error("objectives[" + std::to_string(i) + "].creature", "there's no creature called \"" + creature + "\"");
            }
            if (!itemKnown(q.objectives[i].item)) error("objectives[" + std::to_string(i) + "].item", "there's no item called \"" + q.objectives[i].item + "\"");
        }
        const auto checkActions = [&](const std::vector<Action>& actions, const std::string& key) {
            for (std::size_t i = 0; i < actions.size(); ++i) {
                const std::string p = key + "[" + std::to_string(i) + "]";
                if (!itemKnown(actions[i].item)) error(p + ".item", "there's no item called \"" + actions[i].item + "\"");
                if (!actions[i].skill.empty() && !skills.Find(actions[i].skill)) error(p + ".skill", "there's no skill called \"" + actions[i].skill + "\"");
            }
        };
        checkActions(q.onAccept, "onAccept");
        checkActions(q.onComplete, "onComplete");
        const auto checkItems = [&](const std::vector<ItemReward>& items, const std::string& key) {
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (!itemKnown(items[i].item)) error(key + "[" + std::to_string(i) + "].item", "there's no item called \"" + items[i].item + "\"");
            }
        };
        checkItems(q.itemRewards, "rewards.items");
        for (std::size_t i = 0; i < q.paths.size(); ++i) checkItems(q.paths[i].itemRewards, "paths[" + std::to_string(i) + "].items");
    }
    // A chain of requirements that loops back on itself means none of its quests can ever be offered.
    for (const QuestDef& q : content.quests) {
        std::vector<std::string> stack(q.requiresQuests.begin(), q.requiresQuests.end());
        std::set<std::string> seen;
        while (!stack.empty()) {
            const std::string id = stack.back();
            stack.pop_back();
            if (id == q.id) {
                errors.push_back("quests/" + q.id + ".json: requires.quests: the requirements loop back to this quest, so it can never be offered");
                break;
            }
            if (!seen.insert(id).second) continue;
            if (const QuestDef* d = content.FindQuest(id)) stack.insert(stack.end(), d->requiresQuests.begin(), d->requiresQuests.end());
        }
    }

    std::set<std::string> creatureIds;
    for (const CreatureDef& c : content.creatures) {
        const std::string file = "creatures/" + c.id + ".json";
        if (!creatureIds.insert(c.id).second) errors.push_back(file + ": id: another creature already uses \"" + c.id + "\"");
        for (std::size_t i = 0; i < c.loot.size(); ++i) {
            if (!itemKnown(c.loot[i].item)) errors.push_back(file + ": loot[" + std::to_string(i) + "].item: there's no item called \"" + c.loot[i].item + "\"");
        }
    }

    std::set<std::string> npcIds;
    for (const NpcDialogue& n : content.npcs) {
        const std::string file = "npcs/" + n.id + ".json";
        if (!FindNpc(n.id)) errors.push_back(file + ": id: there's no NPC called \"" + n.id + "\" in the world");
        if (!npcIds.insert(n.id).second) errors.push_back(file + ": id: another file already has lines for \"" + n.id + "\"");
        for (std::size_t i = 0; i < n.lines.size(); ++i) {
            for (std::size_t k = 0; k < n.lines[i].when.size(); ++k) {
                const std::string& quest = n.lines[i].when[k].quest;
                if (!quest.empty() && !content.FindQuest(quest)) {
                    errors.push_back(file + ": lines[" + std::to_string(i) + "].when[" + std::to_string(k) + "].quest: there's no quest called \"" + quest + "\"");
                }
            }
        }
    }

    // Daily lives: people who exist, one routine each, and nobody a quest needs shut away where they can't be reached.
    std::set<std::string> needed, living;
    for (const QuestDef& q : content.quests) {
        needed.insert(q.giver);
        needed.insert(q.turnIns.begin(), q.turnIns.end());
    }
    for (const Settlement& s : *content.settlements) {
        const std::string file = "routines/" + s.id + ".json";
        for (const Routine& r : s.people) {
            const std::string at = file + ": people." + r.npc + ": ";
            if (!FindNpc(r.npc)) errors.push_back(at + "there's no NPC called \"" + r.npc + "\"");
            if (!living.insert(r.npc).second) errors.push_back(at + "they already have a routine");
            if (IsTeller(r.npc)) errors.push_back(at + "a teller has to stay at the counter");
            for (const RoutinePart& part : r.day) {
                for (const int place : part.visit) {
                    if (needed.contains(r.npc) && s.places[static_cast<std::size_t>(place)].doing == Doing::Indoors) {
                        errors.push_back(at + "a quest needs them, so they can't go indoors (\"" + s.places[static_cast<std::size_t>(place)].name + "\")");
                    }
                }
            }
        }
        for (const Exchange& chat : s.chats) {
            for (const std::string& who : {chat.first, chat.second}) {
                if (!FindNpc(who)) errors.push_back(file + ": chats: there's no NPC called \"" + who + "\"");
            }
        }
    }
}

} // namespace mv::game
