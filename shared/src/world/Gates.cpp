#include "miravelle/shared/world/Gates.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

namespace mv::game {

namespace {

constexpr float kThickness = 0.18f;

// A thin box from a to b, standing on the ground.
std::size_t AddPanel(CollisionWorld& world, glm::vec2 a, glm::vec2 b, float ground)
{
    const glm::vec2 mid = (a + b) * 0.5f;
    const glm::vec2 d = b - a;
    // Box local X runs along (cos yaw, -sin yaw) in world XZ.
    const float yaw = std::atan2(-d.y, d.x);
    return world.AddSwitchableBox({mid.x, ground + kGateHeight * 0.5f, mid.y}, {glm::length(d), kGateHeight, kThickness}, yaw);
}

} // namespace

const std::vector<GateDef>& TutorialGates()
{
    static const std::vector<GateDef> gates = [] {
        using namespace tutorial;
        // Chum's pig pen: the gate in the middle of the south fence, swinging in toward the pigs.
        const float z = kPigPenCenter.y - kPigPenHalfSize.y;
        GateDef pen;
        pen.hinge = {kPigPenCenter.x - 0.8f, z};
        pen.latch = {kPigPenCenter.x + 0.8f, z};
        pen.opensToward = {0.0f, 1.0f};
        pen.ground = TerrainHeight(kPigPenCenter.x, z);
        return std::vector<GateDef>{pen};
    }();
    return gates;
}

GatePlacement GateAt(const GateDef& gate, bool open)
{
    if (!open) return {gate.hinge, gate.latch};
    const float length = glm::distance(gate.hinge, gate.latch);
    return {gate.hinge, gate.hinge + glm::normalize(gate.opensToward) * length};
}

glm::vec2 GateMiddle(const GateDef& gate)
{
    return (gate.hinge + gate.latch) * 0.5f;
}

Gates::Gates(CollisionWorld& world, std::vector<GateDef> defs) : m_world(&world), m_defs(std::move(defs))
{
    for (const GateDef& g : m_defs) {
        const GatePlacement closed = GateAt(g, false), open = GateAt(g, true);
        m_closedShape.push_back(AddPanel(world, closed.from, closed.to, g.ground));
        m_openShape.push_back(AddPanel(world, open.from, open.to, g.ground));
        world.SetSolid(m_openShape.back(), false);
        m_open.push_back(false);
    }
}

bool Gates::Set(std::size_t gate, bool open)
{
    if (gate >= m_defs.size() || m_open[gate] == open) return false;
    m_open[gate] = open;
    m_world->SetSolid(m_closedShape[gate], !open);
    m_world->SetSolid(m_openShape[gate], open);
    return true;
}

std::vector<std::uint32_t> Gates::OpenGates() const
{
    std::vector<std::uint32_t> out;
    for (std::size_t i = 0; i < m_open.size(); ++i) {
        if (m_open[i]) out.push_back(static_cast<std::uint32_t>(i));
    }
    return out;
}

} // namespace mv::game
