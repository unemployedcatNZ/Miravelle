#include "app/MiravelleClient.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// What the player carries: wearing it, eating it, dropping it and picking it back up.
namespace mv {

void MiravelleClient::EquipFromBag(int bagSlot)
{
    if (PlayingOffline()) {
        game::Events events;
        game::Equip(m_character, bagSlot, events);
        ApplyGameEvents(events);
    } else {
        m_net.Equip(bagSlot);
    }
}

void MiravelleClient::EatFromBag(int bagSlot)
{
    if (PlayingOffline()) {
        game::Events events;
        game::Eat(m_character, m_fighter, bagSlot, events);
        m_health = m_fighter.health;
        ApplyGameEvents(events);
    } else {
        m_net.Eat(bagSlot);
    }
}

void MiravelleClient::DropFromBag(int bagSlot)
{
    if (PlayingOffline()) {
        game::Events events;
        // Beside our feet (on the right), as the server does it.
        const glm::vec3 at = m_player.position + glm::vec3(-std::cos(m_playerYaw), 0.0f, std::sin(m_playerYaw)) * 0.7f;
        game::DropItem(m_character, bagSlot, {at.x, m_scene->collision->GroundHeight(at.x, at.z, m_player.position.y + 1.0f, 0.0f), at.z}, m_ground, events);
        ApplyGameEvents(events);
    } else {
        m_net.Drop(bagSlot);
    }
}

// --- Items on the ground ---------------------------------------------------------------------

std::uint32_t MiravelleClient::PickGroundItem(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    std::uint32_t best = 0;
    float bestDistance = blocked;
    for (const game::GroundItem& g : m_ground.items) {
        // A small sphere around it, a bit bigger than the item so it's easy to click.
        const glm::vec3 o = origin - (g.position + glm::vec3(0.0f, 0.2f, 0.0f));
        const float b = glm::dot(o, direction), c = glm::dot(o, o) - 0.5f * 0.5f;
        if (b * b - c < 0.0f) continue;
        const float t = -b - std::sqrt(b * b - c);
        if (t > 0.0f && t < bestDistance) {
            best = g.id;
            bestDistance = t;
        }
    }
    return best;
}

void MiravelleClient::GoPickUp(std::uint32_t id)
{
    InterruptActivities(game::ActivityChange::Navigate);
    const game::GroundItem* g = m_ground.Find(id);
    if (!g) return;
    m_pickUpTarget = id;
    const glm::vec2 here(m_player.position.x, m_player.position.z), at(g->position.x, g->position.z);
    if (glm::distance(here, at) > game::kPickUpReach - 0.3f) {
        const glm::vec2 dir = glm::length(here - at) > 0.01f ? glm::normalize(here - at) : glm::vec2(0.0f, 1.0f);
        const glm::vec2 spot = at + dir * 0.7f;
        SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, g->position.y + 1.0f, 0.6f), spot.y), false);
    }
}

void MiravelleClient::UpdateGroundItems(float deltaSeconds)
{
    if (PlayingOffline()) m_ground.Update(deltaSeconds); // online the server says when they go
    if (m_pickUpTarget == 0) return;
    const game::GroundItem* g = m_ground.Find(m_pickUpTarget);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (!g) {
        m_pickUpTarget = 0;
    } else if (glm::distance(here, glm::vec2(g->position.x, g->position.z)) <= game::kPickUpReach) {
        const std::uint32_t id = m_pickUpTarget;
        m_pickUpTarget = 0;
        m_destination.reset();
        m_route.clear();
        const glm::vec2 to = glm::vec2(g->position.x, g->position.z) - here;
        if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
        if (PlayingOffline()) {
            game::Events events;
            game::PickUp(m_character, m_ground, id, here, events);
            ApplyGameEvents(events);
        } else {
            m_net.PickUp(id);
        }
    } else if (!m_destination) {
        m_pickUpTarget = 0; // couldn't get there
    }
}

void MiravelleClient::AppendGroundDrawItems(std::vector<DrawItem>& out)
{
    for (const game::GroundItem& g : m_ground.items) {
        auto it = m_groundMeshes.find(g.item);
        if (it == m_groundMeshes.end()) {
            // Each kind of item, built once, lying on the ground.
            MeshBuilder b;
            const glm::vec4 wood{0.42f, 0.27f, 0.13f, 1.0f}, stone{0.55f, 0.54f, 0.51f, 1.0f}, pale{0.66f, 0.65f, 0.61f, 1.0f};
            if (g.item == "stone") {
                b.AddBox({-0.08f, 0.09f, 0.0f}, {0.24f, 0.18f, 0.2f}, stone, 0.4f);
                b.AddBox({0.12f, 0.07f, 0.08f}, {0.16f, 0.14f, 0.15f}, pale, 1.1f);
            } else if (g.item == "logs") {
                for (int i = 0; i < 3; ++i) b.AddBox({0.0f, 0.07f + (i == 2 ? 0.12f : 0.0f), (i == 2 ? 0.0f : (i == 0 ? -0.08f : 0.08f))}, {0.55f, 0.14f, 0.14f}, wood, 0.0f);
            } else if (g.item == "stone_axe" || g.item == "stone_pickaxe") {
                b.AddBox({0.0f, 0.03f, 0.0f}, {0.7f, 0.05f, 0.05f}, wood, 0.0f);
                b.AddBox({0.3f, 0.05f, 0.0f}, g.item == "stone_axe" ? glm::vec3(0.17f, 0.08f, 0.22f) : glm::vec3(0.09f, 0.07f, 0.5f), stone, 0.0f);
            } else if (g.item == "coins") {
                for (int i = 0; i < 4; ++i) b.AddBox({0.05f * static_cast<float>(i % 2), 0.015f + 0.03f * static_cast<float>(i), 0.0f}, {0.12f, 0.025f, 0.12f}, {0.82f, 0.52f, 0.22f, 1.0f}, 0.0f);
            } else if (g.item == "bread") {
                b.AddBox({0.0f, 0.07f, 0.0f}, {0.3f, 0.14f, 0.2f}, {0.66f, 0.42f, 0.2f, 1.0f}, 0.4f);
            } else if (g.item == "cheese") {
                b.AddBox({0.0f, 0.06f, 0.0f}, {0.24f, 0.12f, 0.16f}, {0.96f, 0.82f, 0.38f, 1.0f}, 0.0f);
            } else if (g.item == "carrot") {
                b.AddBox({0.0f, 0.04f, 0.0f}, {0.3f, 0.07f, 0.07f}, {0.93f, 0.5f, 0.14f, 1.0f}, 0.0f);
                b.AddBox({0.18f, 0.05f, 0.0f}, {0.08f, 0.05f, 0.1f}, {0.33f, 0.62f, 0.2f, 1.0f}, 0.0f);
            } else if (g.item == "cabbage") {
                b.AddBox({0.0f, 0.1f, 0.0f}, {0.22f, 0.2f, 0.22f}, {0.38f, 0.64f, 0.3f, 1.0f}, 0.8f);
            } else if (g.item == "raw_potato") {
                b.AddBox({0.0f, 0.06f, 0.0f}, {0.18f, 0.12f, 0.14f}, {0.66f, 0.5f, 0.3f, 1.0f}, 0.5f);
            } else if (g.item == "copper_ore" || g.item == "tin_ore") {
                b.AddBox({0.0f, 0.09f, 0.0f}, {0.24f, 0.18f, 0.2f}, {0.36f, 0.33f, 0.32f, 1.0f}, 0.4f);
                b.AddBox({0.06f, 0.15f, 0.06f}, {0.08f, 0.08f, 0.08f}, g.item == "copper_ore" ? glm::vec4(0.86f, 0.5f, 0.24f, 1.0f) : glm::vec4(0.78f, 0.8f, 0.82f, 1.0f), 0.0f);
            } else if (g.item == "raw_pork") {
                b.AddBox({0.0f, 0.08f, 0.0f}, {0.3f, 0.16f, 0.24f}, {0.86f, 0.45f, 0.44f, 1.0f}, 0.3f);
            } else {
                b.AddBox({0.0f, 0.12f, 0.0f}, {0.3f, 0.24f, 0.3f}, {0.5f, 0.38f, 0.22f, 1.0f}, 0.2f); // a sack
            }
            it = m_groundMeshes.emplace(g.item, b.Build()).first;
        }
        // Turned by its id so a pile doesn't line up; a gentle bob so it catches the eye.
        glm::mat4 at = glm::translate(glm::mat4(1.0f), g.position + glm::vec3(0.0f, 0.02f + 0.03f * std::sin(m_time * 2.0f + static_cast<float>(g.id)), 0.0f));
        out.push_back({&it->second, glm::rotate(at, static_cast<float>(g.id) * 1.7f, glm::vec3(0, 1, 0))});
    }
}

void MiravelleClient::UnequipSlot(EquipSlot slot)
{
    if (PlayingOffline()) {
        game::Events events;
        game::Unequip(m_character, slot, events);
        ApplyGameEvents(events);
    } else {
        m_net.Unequip(slot);
    }
}

void MiravelleClient::TakeToolFromBelt(ToolKind kind)
{
    if (PlayingOffline()) {
        game::Events events;
        game::TakeFromBelt(m_character, kind, events);
        ApplyGameEvents(events);
    } else {
        m_net.TakeTool(kind);
    }
}

} // namespace mv
