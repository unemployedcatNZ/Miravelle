#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include <cmath>

// Feeding the castle smelter.
namespace mv {

// --- The smelter ------------------------------------------------------------------------------

bool MiravelleClient::PickSmelter(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!CursorRaycast(origin, direction, hit)) return false;
    return glm::distance(glm::vec2(hit.x, hit.z), game::kSmelterPosition) < game::kSmelterRadius + 0.5f && hit.y < 5.0f;
}

void MiravelleClient::GoSmelt()
{
    InterruptActivities(game::ActivityChange::Navigate);
    if (!m_character.bag.Has("stone")) {
        ShowMessage("You have no stone to smelt.", kWarningColor);
        return;
    }
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, game::kSmelterPosition) - game::kSmelterRadius <= game::kSmeltReach) {
        StartSmelting();
        return;
    }
    // Up to its mouth, which faces the middle of the courtyard.
    m_smeltTarget = true;
    const glm::vec2 spot = game::kSmelterPosition + glm::normalize(glm::vec2(-1.0f, 1.0f)) * (game::kSmelterRadius + 0.9f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartSmelting()
{
    InterruptActivities(game::ActivityChange::BeginWork);
    m_smeltTarget = false;
    m_smelting = true;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = game::kSmelterPosition - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    if (PlayingOffline()) {
        game::Events events;
        game::StartSmelting(m_character, m_smelt, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartSmelt();
    }
}

void MiravelleClient::StopSmelting(bool tellServer)
{
    const bool was = m_smelting;
    m_smeltTarget = false;
    m_smelting = false;
    m_smelt = {};
    if (was && tellServer && !PlayingOffline()) m_net.StopSmelt();
}

void MiravelleClient::UpdateSmelting(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_smeltTarget) {
        if (glm::distance(here, game::kSmelterPosition) - game::kSmelterRadius <= game::kSmeltReach) {
            StartSmelting();
        } else if (!m_destination) {
            m_smeltTarget = false; // couldn't get there
        }
    }
    if (PlayingOffline() && m_smelt.active) {
        game::Events events;
        game::UpdateSmelting(m_character, m_smelt, here, deltaSeconds, events);
        ApplyGameEvents(events);
    }
}

} // namespace mv
