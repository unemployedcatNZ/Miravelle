#pragma once

#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mv::game {

// A gate in a fence that anyone can open and close. It hangs from a post at `hinge` and, closed,
// reaches across the gap to `latch`; it swings open by a quarter turn toward `opensToward`.
// The server owns whether each gate is open, so everyone sees (and bumps into) the same thing.
struct GateDef {
    glm::vec2 hinge;
    glm::vec2 latch;
    glm::vec2 opensToward; // a direction: which side it swings to
    float ground = 0.0f;   // height of the ground under it
};

inline constexpr float kGateReach = 3.0f;   // how close you must be to open or close one
inline constexpr float kGateHeight = 1.2f;

// The gates on Velthymyr, in a fixed order shared by client and server (the order is their id).
const std::vector<GateDef>& TutorialGates();

// Where an open or closed gate stands, for its solid shape.
struct GatePlacement {
    glm::vec2 from, to;
};
GatePlacement GateAt(const GateDef& gate, bool open);
glm::vec2 GateMiddle(const GateDef& gate); // the middle of the gateway, where you work the latch

// The gates' solid shapes in a collision world, and which are open. All start closed.
class Gates {
public:
    Gates() = default;
    Gates(CollisionWorld& world, std::vector<GateDef> defs);

    std::size_t Count() const { return m_defs.size(); }
    const GateDef& Def(std::size_t gate) const { return m_defs[gate]; }
    bool IsOpen(std::size_t gate) const { return gate < m_open.size() && m_open[gate]; }
    // Returns false if there's no such gate or it's already that way.
    bool Set(std::size_t gate, bool open);
    std::vector<std::uint32_t> OpenGates() const;

private:
    CollisionWorld* m_world = nullptr;
    std::vector<GateDef> m_defs;
    std::vector<bool> m_open;
    std::vector<std::size_t> m_closedShape, m_openShape;
};

} // namespace mv::game
