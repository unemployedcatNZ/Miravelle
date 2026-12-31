#include "miravelle/shared/game/Chopping.h"

#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Progression.h"

#include <algorithm>
#include <cmath>

namespace mv::game {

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
    const bool rock = trees.Info(tree).rock;
    if (rock ? !HasPickaxe(c) : !HasAxe(c)) {
        return refuse(rock ? "You need a pickaxe to mine this rock." : "You need an axe to chop down this tree.");
    }
    if (!trees.Standing(tree)) {
        return refuse(rock ? "That rock has already been mined." : "That tree has already been cut down.");
    }
    if (DistanceToTree(trees, tree, position) > kChopReach + 0.75f) { // a little slack for lag
        return refuse(rock ? "You're too far away to reach that rock." : "You're too far away to reach that tree.");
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
    // Walking off, losing the tool, or someone else getting there first stops the work.
    const bool rock = trees.Info(tree).rock;
    if (!trees.Standing(tree) || DistanceToTree(trees, tree, position) > kChopLeaveReach + 0.5f || !(rock ? HasPickaxe(c) : HasAxe(c))) {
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
        const char* skill = rock ? "mining" : "lumbering";
        const int level = c.skills.Level(skill);
        const float chance = std::min(0.9f, 0.28f + 0.02f * static_cast<float>(level - 1));
        if (std::uniform_real_distribution<float>(0.0f, 1.0f)(random) < chance || chop.blows >= kMaxBlows) {
            trees.Fell(tree);
            world.push_back({.type = EventType::TreeFelled, .tree = tree, .position = position});
            own.push_back({.type = EventType::ChopStopped, .tree = tree});
            chop = {};
            if (rock) {
                if (GiveItem(c, "stone", 1, "You break off some stone.", own) > 0) GainSkillXp(c, skill, kXpPerStone, own);
            } else if (GiveItem(c, "logs", 1, "You get some logs.", own) > 0) {
                GainSkillXp(c, skill, kXpPerLog, own);
            }
            return;
        }
    }
}

} // namespace mv::game
