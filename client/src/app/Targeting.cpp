#include "app/MiravelleClient.h"

#include "app/CombatTargeting.h"
#include "app/CreatureLooks.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// Who is selected: creatures, players and NPCs, and the ring at their feet.
namespace mv {

std::uint32_t MiravelleClient::PickPlayer(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    direction = glm::normalize(direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    std::uint32_t best = 0;
    float bestT = blocked;
    for (const auto& [id, r] : m_remoteCharacters) {
        if (!r.model) continue;
        // A capsule-ish sphere about their middle.
        const glm::vec3 c = r.shown.position + glm::vec3(0.0f, 0.75f, 0.0f);
        const glm::vec3 oc = origin - c;
        const float b = glm::dot(oc, direction);
        const float disc = b * b - (glm::dot(oc, oc) - 0.65f * 0.65f);
        if (disc < 0.0f) continue;
        const float t = -b - std::sqrt(disc);
        if (t > 0.0f && t < bestT) {
            bestT = t;
            best = id;
        }
    }
    return best;
}

void MiravelleClient::AppendSelectionRing(std::vector<DrawItem>& items) const
{
    // A glowing ring on the ground at the feet of whatever is selected: red for a creature (a foe), green for a
    // friendly NPC, yellow for another player. It breathes a little.
    const auto groundBelow = [this](glm::vec3 position) {
        position.y = m_scene->collision->GroundHeight(position.x, position.z, position.y + 2.0f, position.y);
        return position;
    };
    glm::vec3 feet;
    float radius = 0.0f;
    const Mesh* ring = nullptr;
    if (const auto it = m_creatureViews.find(m_selected); m_selected != 0 && it != m_creatureViews.end()) {
        const CreatureView& v = it->second;
        if (v.flags & net::kCreatureDead) return; // dead: nothing left to fight (still selected, to loot)
        feet = groundBelow(CreatureFeet(v));
        radius = IsGoblin(v) ? 0.6f * GoblinScale(v.kind) / kGoblinScale : game::kCreatureRadius * v.size * 1.5f;
        ring = &*m_ringRed;
    } else if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size())) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_selectedNpc)];
        // NPC positions are already at their feet. A ground query here can hit their own collision cylinder.
        feet = n.position;
        radius = 0.6f * n.scale;
        ring = &*m_ringGreen;
    } else if (const auto p = m_remoteCharacters.find(m_selectedPlayer); m_selectedPlayer != 0 && p != m_remoteCharacters.end()) {
        feet = groundBelow(p->second.shown.position);
        radius = 0.6f;
        ring = &*m_ringYellow;
    } else {
        return;
    }
    feet.y += 0.05f;
    const float pulse = 1.0f + 0.05f * std::sin(m_time * 4.0f);
    DrawItem d{ring, glm::scale(glm::translate(glm::mat4(1.0f), feet), glm::vec3(radius * pulse, 1.0f, radius * pulse))};
    d.castsShadow = false;
    d.alpha = 0.9f;
    items.push_back(d);
}

void MiravelleClient::SelectCreature(std::uint32_t id)
{
    m_selected = id;
    m_selectedNpc = -1;
    m_selectedPlayer = 0;
}

void MiravelleClient::SelectPlayer(std::uint32_t id)
{
    m_selectedPlayer = id;
    m_selected = 0;
    m_selectedNpc = -1;
}

void MiravelleClient::CycleTarget(bool backwards)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec3 eye = m_orbitCamera.Position();
    glm::vec2 facing = here - glm::vec2(eye.x, eye.z);
    facing = glm::length(facing) > 0.01f ? glm::normalize(facing) : glm::vec2(std::sin(m_playerYaw), std::cos(m_playerYaw));
    std::vector<targeting::Candidate> candidates;
    for (const auto& [id, view] : m_creatureViews) {
        targeting::Consider(candidates, id, view.flags, view.shown - here, facing);
    }
    if (const auto next = targeting::Cycle(candidates, m_selected, backwards)) SelectCreature(next);
}

void MiravelleClient::SelectNpc(int npc)
{
    m_selectedNpc = npc;
    m_selected = 0;
    m_selectedPlayer = 0;
}

} // namespace mv
