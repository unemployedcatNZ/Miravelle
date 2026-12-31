#include "miravelle/shared/game/Smelting.h"

#include "miravelle/shared/game/ItemTransfers.h"

namespace mv::game {

namespace {

float DistanceToSmelter(glm::vec2 position) { return glm::distance(position, kSmelterPosition) - kSmelterRadius; }

} // namespace

bool StartSmelting(const Character& c, Smelting& smelt, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    if (!c.bag.Has("stone")) return refuse("You have no stone to smelt.");
    if (DistanceToSmelter(position) > kSmeltReach + 0.75f) return refuse("You're too far away to use the smelter."); // slack for lag
    smelt = {true, 0.0f};
    events.push_back({.type = EventType::Message, .text = "You feed some stone into the smelter."});
    return true;
}

void UpdateSmelting(Character& c, Smelting& smelt, glm::vec2 position, float deltaSeconds, Events& events)
{
    if (!smelt.active) return;
    if (DistanceToSmelter(position) > kSmeltReach + 1.0f || !c.bag.Has("stone")) {
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        return;
    }
    smelt.time += deltaSeconds;
    if (smelt.time < kSmeltSeconds) return;
    smelt.time -= kSmeltSeconds;
    c.bag.Remove("stone", 1);
    if (GiveItem(c, "stone_bar", 1, "You smelt a Stone Bar.", events) == 0) {
        c.bag.Add("stone", 1); // no room for the bar: keep the stone
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        return;
    }
    if (!c.bag.Has("stone")) {
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        events.push_back({.type = EventType::Message, .text = "You've no stone left to smelt."});
    }
}

} // namespace mv::game
