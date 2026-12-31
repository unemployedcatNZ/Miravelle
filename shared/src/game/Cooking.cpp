#include "miravelle/shared/game/Cooking.h"

#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>

namespace mv::game {

namespace {

// What cooks into what.
struct Recipe {
    const char* raw;
    const char* cooked;
    const char* message;
};

constexpr Recipe kRecipes[] = {
    {"raw_trout", "cooked_trout", "You cook a Raw Trout."},
};

const Recipe* NextRecipe(const Character& c)
{
    for (const Recipe& r : kRecipes) {
        if (c.bag.Has(r.raw)) return &r;
    }
    return nullptr;
}

} // namespace

glm::vec2 CookingSpot()
{
    const glm::vec2 fire = tutorial::FishermansFire();
    const glm::vec2 toLake = glm::normalize(tutorial::kLakeCenter - tutorial::FishermansHut());
    return fire + toLake * 1.15f - glm::vec2(toLake.y, -toLake.x) * 0.9f; // Rona's spot, mirrored
}

bool HasCookable(const Character& c) { return NextRecipe(c) != nullptr; }

bool StartCooking(const Character& c, Cooking& cook, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    const Skill* skill = c.skills.Find("cooking");
    if (!skill || !skill->unlocked) return refuse("You don't know how to cook yet. Rona by the fire could teach you.");
    if (!HasCookable(c)) return refuse("You have nothing to cook.");
    if (glm::distance(position, tutorial::FishermansFire()) > kCookReach + 0.75f) return refuse("You're too far away from the fire."); // slack for lag
    cook = {true, 0.0f};
    events.push_back({.type = EventType::Message, .text = "You set some fish over the fire."});
    return true;
}

void UpdateCooking(Character& c, Cooking& cook, glm::vec2 position, float deltaSeconds, Events& events)
{
    if (!cook.active) return;
    const Recipe* recipe = NextRecipe(c);
    if (glm::distance(position, tutorial::FishermansFire()) > kCookReach + 1.0f || !recipe) {
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        return;
    }
    cook.time += deltaSeconds;
    const float seconds = std::max(1.2f, kCookSeconds - 0.05f * static_cast<float>(c.skills.Level("cooking") - 1));
    if (cook.time < seconds) return;
    cook.time -= seconds;
    c.bag.Remove(recipe->raw, 1);
    if (GiveItem(c, recipe->cooked, 1, recipe->message, events) == 0) {
        c.bag.Add(recipe->raw, 1); // no room: keep it raw
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        return;
    }
    GainSkillXp(c, "cooking", kXpPerCook, events);
    if (!HasCookable(c)) {
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        events.push_back({.type = EventType::Message, .text = "You've nothing left to cook."});
    }
}

} // namespace mv::game
