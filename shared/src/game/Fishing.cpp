#include "miravelle/shared/game/Fishing.h"

#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>

namespace mv::game {

namespace {

float FromJettyLine(glm::vec2 p)
{
    const glm::vec2 ab = tutorial::kJettyEnd - tutorial::kJettyStart;
    const float t = std::clamp(glm::dot(p - tutorial::kJettyStart, ab) / glm::dot(ab, ab), 0.0f, 1.2f);
    return glm::length(p - (tutorial::kJettyStart + ab * t));
}

} // namespace

// The jetty (and Tobin on it) is his: fishing is from the open bank, clear of the planks.
constexpr float kJettyClearance = 3.0f;

bool AtFishingWater(glm::vec2 position)
{
    const float d = glm::distance(position, tutorial::kLakeCenter);
    return d > tutorial::kLakeRadius - 1.6f && d < tutorial::kLakeRadius + 0.9f && FromJettyLine(position) >= kJettyClearance - 0.5f;
}

glm::vec2 FishingSpotNear(glm::vec2 from)
{
    // On the bank, at the water's edge, toward `from` (where they clicked on the water, or where they are)...
    glm::vec2 out = from - tutorial::kLakeCenter;
    float angle = glm::length(out) > 0.01f ? std::atan2(out.y, out.x) : 0.0f;
    auto at = [](float a) { return tutorial::kLakeCenter + glm::vec2(std::cos(a), std::sin(a)) * (tutorial::kLakeRadius - 0.6f); };
    // ...moved along the bank, whichever way is nearer, until it's clear of the jetty.
    for (int step = 0; step < 60; ++step) {
        const float a = angle + 0.04f * static_cast<float>((step + 1) / 2) * (step % 2 ? 1.0f : -1.0f);
        if (FromJettyLine(at(a)) >= kJettyClearance) return at(a);
    }
    return at(angle);
}

bool StartFishing(const Character& c, Fishing& fish, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        fish = {};
        events.push_back({.type = EventType::FishStopped});
        events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    const Skill* skill = c.skills.Find("fishing");
    if (!skill || !skill->unlocked) return refuse("You don't know how to fish yet. Tobin at the lake could teach you.");
    if (!HasFishingRod(c)) return refuse("You need a fishing rod.");
    if (!AtFishingWater(position)) return refuse("You need to be at the water's edge to fish.");
    fish = {true, 0.0f};
    events.push_back({.type = EventType::Message, .text = "You cast your line into the lake."});
    return true;
}

void UpdateFishing(Character& c, Fishing& fish, glm::vec2 position, float deltaSeconds, std::mt19937& random, Events& events)
{
    if (!fish.active) return;
    if (!AtFishingWater(position) || !HasFishingRod(c)) {
        fish = {};
        events.push_back({.type = EventType::FishStopped});
        return;
    }
    fish.time += deltaSeconds;
    if (fish.time < kFishSeconds) return;
    fish.time -= kFishSeconds;
    const float chance = std::min(0.7f, 0.3f + 0.02f * static_cast<float>(c.skills.Level("fishing") - 1));
    if (std::uniform_real_distribution<float>(0.0f, 1.0f)(random) >= chance) return;
    if (GiveItem(c, "raw_trout", 1, "You catch a Raw Trout.", events) == 0) {
        fish = {};
        events.push_back({.type = EventType::FishStopped});
        events.push_back({.type = EventType::Message, .text = "Your bag is too full to keep another fish.", .warning = true});
        return;
    }
    GainSkillXp(c, "fishing", kXpPerFish, events);
}

} // namespace mv::game
