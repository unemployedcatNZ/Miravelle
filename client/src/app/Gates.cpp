#include "app/MiravelleClient.h"

#include <algorithm>
#include <cmath>

// Opening and closing gates.
namespace mv {

// --- Gates --------------------------------------------------------------------------------------

int MiravelleClient::PickGate(glm::vec2 pixel) const
{
    // Whatever solid thing the cursor is over: is it one of the gates?
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!CursorRaycast(origin, direction, hit)) return -1;
    const glm::vec2 p(hit.x, hit.z);
    for (std::size_t i = 0; i < m_gates.Count(); ++i) {
        const game::GateDef& def = m_gates.Def(i);
        const game::GatePlacement at = game::GateAt(def, m_gates.IsOpen(i));
        const glm::vec2 ab = at.to - at.from;
        const float t = std::clamp(glm::dot(p - at.from, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        if (glm::distance(p, at.from + ab * t) < 0.35f && hit.y > def.ground - 0.1f && hit.y < def.ground + game::kGateHeight + 0.2f) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void MiravelleClient::GoUseGate(int gate)
{
    const game::GateDef& def = m_gates.Def(static_cast<std::size_t>(gate));
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 middle = game::GateMiddle(def);
    if (glm::distance(here, middle) <= game::kGateReach - 0.5f) {
        UseGate(gate);
        return;
    }
    // Walk up to the gate, on whichever side of it we're on.
    m_gateTarget = gate;
    const glm::vec2 across = glm::normalize(def.opensToward);
    const float side = glm::dot(here - middle, across) >= 0.0f ? 1.0f : -1.0f;
    const glm::vec2 spot = middle + across * side * 1.2f; // an arm's length from it
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, def.ground + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::UseGate(int gate)
{
    m_gateTarget = -1;
    const auto g = static_cast<std::size_t>(gate);
    const bool open = !m_gates.IsOpen(g);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 toGate = game::GateMiddle(m_gates.Def(g)) - here;
    if (glm::length(toGate) > 0.01f) m_playerYaw = std::atan2(toGate.x, toGate.y);
    ShowMessage(open ? "You open the gate." : "You close the gate.");
    if (PlayingOffline()) {
        std::vector<std::uint32_t> openGates = m_gates.OpenGates();
        if (open) {
            openGates.push_back(static_cast<std::uint32_t>(g));
        } else {
            std::erase(openGates, static_cast<std::uint32_t>(g));
        }
        SetGates(openGates, false);
    } else {
        m_net.UseGate(static_cast<std::uint8_t>(g), open);
    }
}

void MiravelleClient::SetGates(const std::vector<std::uint32_t>& open, bool snap)
{
    bool changed = false;
    for (std::size_t i = 0; i < m_gates.Count(); ++i) {
        const bool isOpen = std::find(open.begin(), open.end(), static_cast<std::uint32_t>(i)) != open.end();
        changed |= m_gates.Set(i, isOpen);
        if (snap) {
            m_gateModels[i].Snap(isOpen);
        } else {
            m_gateModels[i].SetOpen(isOpen);
        }
    }
    // Routes planned through (or around) a gate are stale now.
    if (changed && m_pathfinder) {
        m_pathfinder->Forget();
        if (m_planning) PlanRoute();
    }
}

void MiravelleClient::UpdateGates(float deltaSeconds)
{
    for (GateModel& gate : m_gateModels) gate.Update(deltaSeconds);
    if (m_gateTarget < 0) return;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, game::GateMiddle(m_gates.Def(static_cast<std::size_t>(m_gateTarget)))) <= game::kGateReach - 0.5f) {
        m_destination.reset();
        m_route.clear();
        UseGate(m_gateTarget);
    } else if (!m_destination) {
        m_gateTarget = -1; // couldn't get there
    }
}

} // namespace mv
