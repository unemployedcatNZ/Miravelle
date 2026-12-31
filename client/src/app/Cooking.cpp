#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

// Cooking over the fisherman's fire.
namespace mv {

// --- Cooking ----------------------------------------------------------------------------------

bool MiravelleClient::PickFire(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!CursorRaycast(origin, direction, hit)) return false;
    const glm::vec2 fire = tutorial::FishermansFire();
    return glm::distance(glm::vec2(hit.x, hit.z), fire) < 1.0f && hit.y < m_scene->collision->GroundHeight(fire.x, fire.y, 50.0f, 0.0f) + 1.5f;
}

void MiravelleClient::GoCook()
{
    InterruptActivities(game::ActivityChange::Navigate);
    const auto* skill = m_character.skills.Find("cooking");
    if (!skill || !skill->unlocked) {
        ShowMessage("You don't know how to cook yet. Rona by the fire could teach you.", kWarningColor);
        return;
    }
    if (!game::HasCookable(m_character)) {
        ShowMessage("You have nothing to cook.", kWarningColor);
        return;
    }
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, tutorial::FishermansFire()) <= game::kCookReach) {
        StartCooking();
        return;
    }
    m_cookTarget = true;
    const glm::vec2 spot = game::CookingSpot();
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 2.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartCooking()
{
    InterruptActivities(game::ActivityChange::BeginWork);
    m_cookTarget = false;
    m_cooking = true;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = tutorial::FishermansFire() - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    m_playerModel.SetCooking(true);
    m_cookSoundTimer = 0.0f;
    if (PlayingOffline()) {
        game::Events events;
        game::StartCooking(m_character, m_cook, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartCook();
    }
}

void MiravelleClient::StopCooking(bool tellServer)
{
    const bool was = m_cooking;
    m_cookTarget = false;
    m_cooking = false;
    m_cook = {};
    m_playerModel.SetCooking(false);
    if (was && tellServer && !PlayingOffline()) m_net.StopCook();
}

void MiravelleClient::UpdateCooking(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_cookTarget) {
        if (glm::distance(here, tutorial::FishermansFire()) <= game::kCookReach && !m_destination) {
            StartCooking();
        } else if (!m_destination) {
            m_cookTarget = false; // couldn't get there
        }
    }
    // The fire crackling and the fish spitting, all the while it's over the flames.
    if (m_cooking) {
        m_cookSoundTimer -= deltaSeconds;
        if (m_cookSoundTimer <= 0.0f) {
            m_sounds.Play(Sound::Crackle, 0.8f);
            m_cookSoundTimer = 0.9f;
        }
    }
    if (PlayingOffline() && m_cook.active) {
        game::Events events;
        game::UpdateCooking(m_character, m_cook, here, deltaSeconds, events);
        ApplyGameEvents(events);
    }
}

} // namespace mv
