#pragma once

#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

namespace mv {

struct MotorSettings {
    float radius = 0.38f;     // body radius (m)
    float height = 1.8f;      // body height (m)
    float stepHeight = 0.55f; // highest ledge you can walk up without jumping
    float gravity = 22.0f;    // m/s^2
    float jumpSpeed = 7.2f;   // m/s upward
    float groundAcceleration = 40.0f;
    float airAcceleration = 8.0f;
};

struct MoveInput {
    glm::vec2 direction{0.0f}; // desired direction in world XZ, length 0..1
    float speed = 0.0f;        // m/s at full input
    bool jump = false;
};

struct CharacterState {
    glm::vec3 position{0.0f}; // at the feet
    glm::vec3 velocity{0.0f};
    bool grounded = false;
};

// Moves a walking character one step through the world. Deterministic, so the
// server can run the same code to check and correct what clients report.
void StepCharacter(CharacterState& state, const MoveInput& input, const CollisionWorld& world, float deltaSeconds,
    const MotorSettings& settings = {});

} // namespace mv
