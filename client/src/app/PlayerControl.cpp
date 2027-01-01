#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <SDL3/SDL.h>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Moving the player and the camera.
namespace mv {

namespace {

constexpr float kRunSpeed = 6.0f;   // default movement, m/s
constexpr float kWalkSpeed = 2.4f;  // while holding Shift
constexpr float kFlySpeed = 12.0f;
constexpr float kFlyFastSpeed = 40.0f;
constexpr float kArriveDistance = 0.25f;

} // namespace

void MiravelleClient::Respawn()
{
    m_player = CharacterState{};
    m_player.position = m_scene->spawnPosition;
    m_drawOffset = glm::vec3(0.0f);
    FaceSpawn();
}

void MiravelleClient::FaceSpawn()
{
    InterruptActivities(game::ActivityChange::Reset);
    m_playerYaw = glm::radians(90.0f - m_scene->spawnYawDegrees); // character yaw: 0 faces +Z
    m_orbitCamera.SetYawDegrees(m_scene->spawnYawDegrees);
    m_destination.reset();
    m_route.clear();
}

void MiravelleClient::UpdatePlayer(float deltaSeconds)
{
    if (m_land != WantedLand()) return; // never follow or discard a route on the wrong land
    const bool* keys = SDL_GetKeyboardState(nullptr);

    // Arrow keys orbit the camera: left/right turn, up/down tilt. (They pan the map while it's open, and move the caret while chatting.)
    if (!m_worldMap->IsOpen() && !m_chat->IsTyping()) {
        const float kTurnDegreesPerSecond = 110.0f * m_settings.turnSpeed;
        constexpr float kTiltDegreesPerSecond = 70.0f;
        float turn = 0.0f;
        float tilt = 0.0f;
        if (keys[SDL_SCANCODE_LEFT]) turn -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT]) turn += 1.0f;
        if (keys[SDL_SCANCODE_UP]) tilt += 1.0f;   // raise camera, look further down
        if (keys[SDL_SCANCODE_DOWN]) tilt -= 1.0f;
        if (turn != 0.0f) {
            m_snappingNorth = false; // steering by hand takes over
        }
        if (m_snappingNorth) {
            const float current = m_orbitCamera.YawRadians();
            const float delta = AngleDelta(current, glm::half_pi<float>()); // orbit yaw 90 faces +Z (north)
            if (std::abs(delta) < 0.002f) {
                m_orbitCamera.SetYawDegrees(90.0f);
                m_snappingNorth = false;
            } else {
                m_orbitCamera.SetYawDegrees(glm::degrees(current + delta * std::min(1.0f, deltaSeconds * 10.0f)));
            }
        }
        if (turn != 0.0f || tilt != 0.0f) {
            profile::Mark("first_input");
            const float toPixels = deltaSeconds / m_orbitCamera.mouseSensitivity;
            m_orbitCamera.Look(turn * kTurnDegreesPerSecond * toPixels, tilt * kTiltDegreesPerSecond * toPixels * (m_settings.invertTilt ? -1.0f : 1.0f));
        }
    }

    // Holding the button steers continuously toward the cursor; refresh the ring now and then. Only while it really is
    // held: a release can go unseen (over a window, outside ours), and then we'd chase the cursor wherever it went.
    if (m_holdingMove && !(SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) m_holdingMove = false;
    if (m_holdingMove) {
        m_holdTimer += deltaSeconds;
        if (MoveToCursor(false) && m_holdTimer > 0.35f && glm::distance(*m_destination, m_clickMarker.Position()) > 1.5f) {
            m_clickMarker.Show(*m_destination, *m_scene->collision);
        }
    }

    m_replanTimer += deltaSeconds;
    ContinuePlanning(6.0);
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Follow the planned route one waypoint at a time.
    glm::vec2 direction(0.0f);
    float speedScale = 1.0f;
    while (!m_route.empty()) {
        const bool last = m_route.size() == 1;
        const glm::vec2 toWaypoint = glm::vec2(m_route.front().x, m_route.front().z) - here;
        const float distance = glm::length(toWaypoint);
        if (distance < (last ? kArriveDistance : 0.6f)) {
            m_route.pop_front();
            continue;
        }
        direction = toWaypoint / distance;
        if (last) {
            speedScale = std::min(1.0f, distance / 0.9f + 0.25f); // ease in on arrival
        }
        break;
    }
    if (m_route.empty() && m_destination && !m_holdingMove && !m_planning) {
        const float remaining = glm::distance(here, glm::vec2(m_destination->x, m_destination->z));
        if (!m_routeReachesGoal && remaining < m_planDistance - 3.0f) {
            PlanRoute(); // a long trip planned in stages: carry on from here
        } else {
            m_destination.reset(); // arrived (or as close as we can get)
        }
    }

    // Shoved off course or blocked by something the planner didn't expect: re-plan, then give up.
    if (!m_route.empty()) {
        m_stuckTimer += deltaSeconds;
        if (m_stuckTimer > 0.8f) {
            if (glm::distance(here, m_stuckCheckPosition) < 0.6f) {
                if (m_replans < 2) {
                    ++m_replans;
                    MV_DEBUG("Stuck; re-planning route");
                    PlanRoute();
                } else {
                    MV_DEBUG("Route blocked; stopping");
                    m_route.clear();
                    m_destination.reset();
                    direction = glm::vec2(0.0f);
                }
            }
            m_stuckCheckPosition = here;
            m_stuckTimer = 0.0f;
        }
    }

    MoveInput input;
    input.direction = direction * speedScale;
    input.speed = keys[SDL_SCANCODE_LSHIFT] ? kWalkSpeed : kRunSpeed;
    input.jump = m_jumpQueued;
    MovePlayer(input, deltaSeconds);

    // Turn the character smoothly toward the way it's moving.
    const float speed = glm::length(glm::vec2(m_player.velocity.x, m_player.velocity.z));
    if (glm::length(direction) > 0.1f) {
        const float target = std::atan2(direction.x, direction.y);
        m_playerYaw += AngleDelta(m_playerYaw, target) * std::min(1.0f, deltaSeconds * 12.0f);
    }
    m_playerModel.SetHoldingAxe(game::HoldingAxe(m_character));
    m_playerModel.SetHoldingPickaxe(game::HoldingPickaxe(m_character));
    m_playerModel.SetHoldingSword(m_character.gear.In(EquipSlot::MainHand) == "stone_sword");
    m_playerModel.SetSwingingSword(m_choppingTree < 0 && m_character.gear.In(EquipSlot::MainHand) == "stone_sword"); // fighting with it
    {
        const game::ShownGear gear = game::UnpackGear(game::PackGear(m_character));
        m_playerModel.SetWearing(gear.helmet, gear.platebody, gear.platelegs);
        m_playerModel.SetWearingCloak(gear.cloak);
        m_playerModel.SetNecroGear(gear.robes, gear.hood, gear.boneStaff);
    }
    m_playerModel.SetTalking(m_dialogue->IsOpen() && m_dialogue->Speaking() && m_dialogue->CurrentTag() == "you");
    m_playerModel.Animate(speed, m_player.grounded, deltaSeconds);
    // Each axe or pickaxe blow as it lands.
    if (m_playerModel.ChopsLanded() != m_chopsHeard) {
        if (m_choppingTree >= 0) m_sounds.Play(IsRock(m_choppingTree) ? Sound::Mine : Sound::Chop);
        m_chopsHeard = m_playerModel.ChopsLanded();
    }

    const glm::vec3 lookAt = PlayerDrawPosition() + glm::vec3(0.0f, 1.62f, 0.0f);
    m_orbitCamera.Update(lookAt, deltaSeconds, &tutorial::TerrainHeight);
    // Under a low roof (the mine) the camera stays inside: brought in to just short of the first wall or roof behind us.
    for (const auto& room : Shown().indoors) {
        const glm::vec2 d = glm::abs(glm::vec2(lookAt.x, lookAt.z) - room.center);
        if (!room.lowCeiling || d.x >= room.halfSize.x + 2.0f || d.y >= room.halfSize.y + 2.0f) continue;
        const glm::vec3 back = m_orbitCamera.Position() - lookAt;
        const float length = glm::length(back);
        glm::vec3 hit;
        float distance = 0.0f;
        if (length > 0.05f && m_scene->collision->Raycast(lookAt, back, length, hit, &distance)) {
            m_orbitCamera.PullIn(std::max(0.0f, distance - 0.35f));
        }
        break;
    }
}

void MiravelleClient::UpdateFlyCamera(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);
    glm::vec3 move(0.0f);
    if (keys[SDL_SCANCODE_W]) move.z += 1.0f;
    if (keys[SDL_SCANCODE_S]) move.z -= 1.0f;
    if (keys[SDL_SCANCODE_D]) move.x += 1.0f;
    if (keys[SDL_SCANCODE_A]) move.x -= 1.0f;
    if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) move.y += 1.0f;
    if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_Q]) move.y -= 1.0f;
    m_flyCamera.Move(move, keys[SDL_SCANCODE_LSHIFT] ? kFlyFastSpeed : kFlySpeed, deltaSeconds);
}

} // namespace mv
