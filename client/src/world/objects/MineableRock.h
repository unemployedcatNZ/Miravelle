#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// How a rock that can be mined looks: whole, broken into rubble, then whole again.
class MineableRock {
public:
    // Makes the rock and adds it to the collision world. `size` is roughly its width in metres.
    MineableRock(const glm::vec3& center, float size, unsigned seed, CollisionWorld& collision);

    // Breaks it up (when is up to the game rules: see game::TreeField, which keeps rocks as well as trees).
    void Break();
    // Comes back, rising out of the rubble.
    void Restore();
    // Jumps straight to a state, without animation (on joining a world where it's already broken).
    void SetBroken(bool broken);
    void Update(float deltaSeconds);

    // Distance along a ray to the rock, or a negative number on a miss.
    float RayHit(const glm::vec3& origin, const glm::vec3& direction) const;

    bool CanMine() const { return !m_broken && m_grow >= 1.0f; }
    const glm::vec3& Base() const { return m_base; } // on the ground, under its middle
    float Radius() const { return m_radius; }

    void AppendDrawItems(std::vector<DrawItem>& out) const;

private:
    glm::vec3 m_base;
    float m_radius;
    std::optional<Mesh> m_rock, m_rubble;
    bool m_broken = false;
    float m_grow = 1.0f;  // 0..1 while coming back
    float m_shatter = 1.0f; // 0..1 just after breaking
};

} // namespace mv
