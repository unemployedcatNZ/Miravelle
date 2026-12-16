#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"

#include <glm/glm.hpp>

#include <functional>
#include <optional>
#include <random>
#include <vector>

namespace mv {

// A few pigs pottering about inside a pen: they amble to a spot, stop, root about in the mud, and wander on.
// Scenery only, so each client moves its own (they aren't part of the game's rules).
class PigHerd {
public:
    // `ground` gives the height of the ground at a point.
    PigHerd(glm::vec2 penCenter, glm::vec2 penHalfSize, int count, std::function<float(float, float)> ground);

    void Update(float deltaSeconds);
    void AppendDrawItems(std::vector<DrawItem>& out) const;

private:
    struct Pig {
        glm::vec2 position;
        float yaw = 0.0f;
        glm::vec2 target;
        float wait = 0.0f;    // seconds left standing still
        bool rooting = false; // nose down in the mud while standing
        float phase = 0.0f;   // through the walk cycle
        float stride = 0.0f;  // 0 standing, 1 walking
        float size = 1.0f;
        float tailPhase = 0.0f;
    };
    glm::vec2 PickSpot();

    glm::vec2 m_center, m_half;
    std::function<float(float, float)> m_ground;
    std::mt19937 m_random{1337u};
    std::vector<Pig> m_pigs;
    std::optional<Mesh> m_body, m_head, m_leg, m_tail;
};

} // namespace mv
