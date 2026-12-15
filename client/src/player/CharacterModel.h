#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// A simple placeholder adventurer built from boxes, with a procedural walk cycle.
// It will be replaced by real character models once we have an asset pipeline.
class CharacterModel {
public:
    CharacterModel();

    // speed: horizontal speed in m/s. grounded: false while jumping or falling.
    void Animate(float speed, bool grounded, float deltaSeconds);

    // Adds this character's parts, placed at `feet` and turned to `yaw` (radians, 0 faces +Z).
    void AppendDrawItems(const glm::vec3& feet, float yaw, std::vector<DrawItem>& out) const;

private:
    std::optional<Mesh> m_torso;
    std::optional<Mesh> m_head;
    std::optional<Mesh> m_arm;
    std::optional<Mesh> m_leg;
    float m_phase = 0.0f;
    float m_stride = 0.0f;  // 0 = standing still, 1 = full stride
    float m_airborne = 0.0f;
};

} // namespace mv
