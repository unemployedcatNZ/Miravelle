#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// Colours and kit for a character, so players and NPCs can look different.
struct CharacterAppearance {
    glm::vec4 skin{0.42f, 0.28f, 0.20f, 1.0f};
    glm::vec4 tunic{0.11f, 0.15f, 0.22f, 1.0f}; // travel-worn blue
    glm::vec4 leather{0.17f, 0.10f, 0.06f, 1.0f};
    glm::vec4 trousers{0.12f, 0.10f, 0.08f, 1.0f};
    glm::vec4 hair{0.07f, 0.045f, 0.03f, 1.0f};
    glm::vec4 metal{0.20f, 0.20f, 0.22f, 1.0f};
    bool travelPack = true;  // pack and quiver strap on the back
    bool armour = false;     // steel pauldrons and a tabard over the tunic
    glm::vec4 tabard{0.32f, 0.06f, 0.05f, 1.0f};
    bool beard = false;
    bool female = false; // narrower frame, long braided hair
};

// A simple placeholder character built from boxes, with a procedural walk cycle.
// It will be replaced by real character models once we have an asset pipeline.
class CharacterModel {
public:
    explicit CharacterModel(const CharacterAppearance& look = {});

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
