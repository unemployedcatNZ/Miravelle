#include "ContentHash.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/world/TutorialTerrain.h"

// A fingerprint of the rules, so a client and server with different ones refuse to play together.
namespace mv::game {

std::uint64_t GameplayHash(const Content& data)
{
    RulesHash h;
    const auto id = [&](const std::string& s) { h.Add(s); };
    const auto action = [&](const Action& a) { h.Fields(a.what, a.item, a.count, a.skill); };
    h.List(data.quests, [&](const QuestDef& q) {
        h.Fields(q.id, q.giver, q.requiresLevel, q.requiresClass, q.xpReward);
        h.List(q.turnIns, id);
        h.List(q.requiresQuests, id);
        h.List(q.objectives, [&](const ObjectiveDef& o) {
            h.Fields(o.id, o.type, o.item, o.creature, o.thing, o.count, o.withSkills, o.areaCenter.x, o.areaCenter.y, o.areaRadius);
        });
        h.List(q.onAccept, action);
        h.List(q.onComplete, action);
        const auto reward = [&](const ItemReward& r) { h.Fields(r.item, r.count); };
        h.List(q.itemRewards, reward);
        h.List(q.paths, [&](const QuestPath& p) {
            h.Fields(p.trainer, p.teaches);
            h.List(p.itemRewards, reward);
        });
    });
    h.List(data.Items(), [&](const ItemDef& i) {
        h.Fields(i.id, i.stackable, i.slot, i.damageMin, i.damageMax, i.armour, i.heals, i.currency, i.tool, i.toolTier, i.value);
        for (const int v : i.stats.values) h.Add(v);
        h.List(i.legacyIds, id);
    });
    h.List(data.creatures, [&](const CreatureDef& c) {
        h.Fields(c.id, c.level, c.health, c.damageMin, c.damageMax, c.attackSeconds, c.temper, c.aggroRange,
            c.walkSpeed, c.runSpeed, c.xp, c.respawnSeconds, c.spares, c.oneAtATime);
        h.List(c.loot, [&](const LootDrop& d) { h.Fields(d.item, d.count, d.countMax, d.chance); });
    });
    h.List(data.npcs, [&](const NpcDialogue& npc) {
        h.Add(npc.id);
        h.List(npc.lines, [&](const NpcLine& line) {
            h.List(line.when, [&](const Condition& condition) { h.Fields(condition.quest, condition.is); });
        });
    });
    // Where people are has to be worked out alike on both sides.
    h.List(*data.settlements, [&](const Settlement& s) {
        h.Add(s.id);
        h.List(s.places, [&](const RoutinePlace& p) { h.Fields(p.name, p.at.x, p.at.y, p.yaw, p.doing); });
        h.List(s.people, [&](const Routine& r) {
            h.Fields(r.npc, r.pace);
            h.List(r.day, [&](const RoutinePart& part) {
                h.Fields(part.from, part.stayMin, part.stayMax, part.anyOrder);
                h.List(part.visit, [&](int place) { h.Add(place); });
            });
        });
    });
    h.List(*data.routes, [&](const SettlementRoutes& r) {
        h.Add(r.id);
        h.Number(r.ground.size());
        for (const auto& [name, height] : r.ground) h.Fields(name, height);
        h.Number(r.legs.size());
        for (const auto& [name, route] : r.legs) {
            h.Add(name);
            h.List(route.points, [&](const glm::vec3& p) { h.Fields(p.x, p.y, p.z); });
        }
    });
    return h.value;
}

std::uint64_t CompatibilityId(std::uint64_t worldHash)
{
    RulesHash hash{worldHash};
    hash.Number(GetContent().gameplayHash);
    hash.Number(tutorial::kTerrainVersion); // the ground is code, so the world's own fingerprint doesn't cover it
    return hash.value;
}

} // namespace mv::game
