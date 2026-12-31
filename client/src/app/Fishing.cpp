#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

// Fishing in the lake.
namespace mv {

// --- Fishing ----------------------------------------------------------------------------------

std::optional<glm::vec2> MiravelleClient::PickWater(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // The water has no collision of its own: find where the ray crosses its surface, unless land is in the way.
    if (std::abs(direction.y) < 1e-4f) return std::nullopt;
    const float level = tutorial::LakeWaterLevel();
    const float t = (level - origin.y) / direction.y;
    if (t <= 0.0f) return std::nullopt;
    const glm::vec3 onWater = origin + direction * t;
    if (glm::distance(glm::vec2(onWater.x, onWater.z), tutorial::kLakeCenter) > tutorial::kLakeRadius - 0.6f) return std::nullopt;
    if (CursorRaycast(origin, direction, hit) && glm::distance(origin, hit) < t - 0.3f) return std::nullopt;
    return glm::vec2(onWater.x, onWater.z);
}

void MiravelleClient::GoFish(glm::vec2 water)
{
    InterruptActivities(game::ActivityChange::Navigate);
    if (!m_character.skills.Find("fishing") || !m_character.skills.Find("fishing")->unlocked) {
        ShowMessage("You don't know how to fish yet. Tobin at the lake could teach you.", kWarningColor);
        return;
    }
    if (!game::HasFishingRod(m_character)) {
        ShowMessage("You need a fishing rod.", kWarningColor);
        return;
    }
    // Over to the bank by where they clicked (unless they're already standing there), then cast.
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 spot = game::FishingSpotNear(water);
    if (game::AtFishingWater(here) && glm::distance(here, spot) < 2.0f) {
        StartFishing();
        return;
    }
    m_fishTarget = true;
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 2.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartFishing()
{
    InterruptActivities(game::ActivityChange::BeginWork);
    m_fishTarget = false;
    m_fishing = true;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = tutorial::kLakeCenter - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    m_playerModel.SetFishing(true);
    m_sounds.Play(Sound::Cast);
    if (PlayingOffline()) {
        game::Events events;
        game::StartFishing(m_character, m_fish, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartFish();
    }
}

void MiravelleClient::StopFishing(bool tellServer)
{
    const bool was = m_fishing;
    m_fishTarget = false;
    m_fishing = false;
    m_fish = {};
    m_playerModel.SetFishing(false);
    if (was && tellServer && !PlayingOffline()) m_net.StopFish();
}

void MiravelleClient::UpdateFishing(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_fishTarget) {
        if (game::AtFishingWater(here) && !m_destination) {
            StartFishing();
        } else if (!m_destination) {
            m_fishTarget = false; // couldn't get there
        }
    }
    if (PlayingOffline() && m_fish.active) {
        game::Events events;
        game::UpdateFishing(m_character, m_fish, here, deltaSeconds, m_random, events);
        ApplyGameEvents(events);
    }
}

} // namespace mv
