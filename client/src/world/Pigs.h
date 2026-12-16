#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// How to draw one pig this frame.
struct PigPose {
    glm::vec3 feet{0.0f};
    float yaw = 0.0f;
    float size = 1.0f;
    float stride = 0.0f;   // 0 standing, 1 walking (legs swing, body bobs)
    float phase = 0.0f;    // through the walk cycle
    float rooting = 0.0f;  // 0..1: nose down in the mud
    float tail = 0.0f;     // tail wag phase
    float attack = 0.0f;   // 0..1: lunging forward to bite
    float dead = 0.0f;     // 0..1: rolled over onto its side
};

// A pig's meshes, drawn in any pose.
class PigModel {
public:
    PigModel();
    void AppendDrawItems(const PigPose& pose, std::vector<DrawItem>& out) const;
    // Height of its back, for health bars and floating numbers.
    static constexpr float kHeight = 0.85f;

private:
    std::optional<Mesh> m_body, m_head, m_leg, m_tail;
};

} // namespace mv
