#include "app/MiravelleClient.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>
#include <string>

// Looking closely at things.
namespace mv {

// --- Examining things ---------------------------------------------------------------------------

const game::Examinable* MiravelleClient::PickExaminable(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // Walk the ray up to whatever solid it hits first, looking for one of them (they're taller than their collision).
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.3f : 400.0f;
    for (const game::Examinable& e : game::Examinables()) {
        if (!game::CanExamine(m_character, e)) continue;
        const float ground = m_scene->collision->TerrainHeight(e.position.x, e.position.y);
        for (float t = 0.0f; t < blocked; t += 0.2f) {
            const glm::vec3 p = origin + direction * t;
            if (p.y >= ground && p.y <= ground + e.height && glm::distance(glm::vec2(p.x, p.z), e.position) < e.radius) return &e;
        }
    }
    return nullptr;
}

void MiravelleClient::GoExamine(const std::string& id)
{
    InterruptActivities(game::ActivityChange::Navigate);
    const game::Examinable* e = game::FindExaminable(id);
    if (!e) return;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, e->position) <= game::kExamineReach) {
        ExamineNow(id);
        return;
    }
    m_examineTarget = id;
    SetDestination(glm::vec3(e->standAt.x, m_scene->collision->GroundHeight(e->standAt.x, e->standAt.y, m_player.position.y + 2.0f, 0.6f), e->standAt.y), false);
}

void MiravelleClient::ExamineNow(const std::string& id)
{
    const game::Examinable* e = game::FindExaminable(id);
    if (!e) return;
    m_examineTarget.clear();
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = e->position - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    if (PlayingOffline()) {
        game::Events events;
        game::Examine(m_character, id, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.Examine(id);
    }
}

void MiravelleClient::UpdateExamining()
{
    if (m_examineTarget.empty()) return;
    const game::Examinable* e = game::FindExaminable(m_examineTarget);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (e && glm::distance(here, e->position) <= game::kExamineReach) {
        ExamineNow(m_examineTarget);
    } else if (!m_destination) {
        m_examineTarget.clear(); // couldn't get there
    }
}

} // namespace mv
