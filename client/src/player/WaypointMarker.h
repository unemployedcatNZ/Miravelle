#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// Marks the player's waypoint in the world: a gold ring draped on the ground, a small flag
// standing in it, and a faint beam of light so it can be found from a distance.
class WaypointMarker {
public:
    // Moves the marker to a new spot (world XZ), or hides it.
    void Set(std::optional<glm::vec2> position, const CollisionWorld& world);
    void Update(float deltaSeconds) { m_time += deltaSeconds; }
    void AppendDrawItems(std::vector<DrawItem>& out, const glm::vec3& playerPosition) const;

private:
    std::optional<glm::vec2> m_position;
    glm::vec3 m_ground{0.0f};
    std::optional<Mesh> m_ring;   // see-through glow on the ground
    std::optional<Mesh> m_flag;   // solid pole and pennant
    std::optional<Mesh> m_beam;   // see-through column of light
    float m_time = 0.0f;
};

} // namespace mv
