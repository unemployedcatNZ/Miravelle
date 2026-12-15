#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// The blue ring that appears on the ground where you click to move.
// It hugs the ground, pops in, then fades away.
class ClickMarker {
public:
    void Show(const glm::vec3& point, const CollisionWorld& world);
    void Update(float deltaSeconds) { m_age += deltaSeconds; }
    void AppendDrawItems(std::vector<DrawItem>& out) const;

    const glm::vec3& Position() const { return m_point; }

private:
    static constexpr float kLifetime = 1.1f;

    std::optional<Mesh> m_mesh;
    glm::vec3 m_point{0.0f};
    float m_age = kLifetime;
};

} // namespace mv
