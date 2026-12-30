#include "miravelle/shared/world/CharacterMotor.h"

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

glm::vec2 MoveToward(glm::vec2 current, glm::vec2 target, float maxDelta)
{
    const glm::vec2 diff = target - current;
    const float len = glm::length(diff);
    if (len <= maxDelta || len < 1e-6f) {
        return target;
    }
    return current + diff / len * maxDelta;
}

} // namespace

void StepCharacter(CharacterState& state, const MoveInput& input, const CollisionWorld& world, float dt, const MotorSettings& s)
{
    // Horizontal velocity eases toward what the player asks for (snappy on the ground, floaty in the air).
    glm::vec2 wish = input.direction;
    if (glm::length(wish) > 1.0f) {
        wish = glm::normalize(wish);
    }
    const glm::vec2 targetVelocity = wish * input.speed;
    const float accel = state.grounded ? s.groundAcceleration : s.airAcceleration;
    const glm::vec2 horizontal = MoveToward({state.velocity.x, state.velocity.z}, targetVelocity, accel * dt);
    state.velocity.x = horizontal.x;
    state.velocity.z = horizontal.y;

    if (state.grounded && input.jump) {
        state.velocity.y = s.jumpSpeed;
        state.grounded = false;
    }
    state.velocity.y -= s.gravity * dt;

    // Move horizontally in small sub-steps so fast movement can't tunnel through thin walls.
    const glm::vec2 delta = horizontal * dt;
    const int steps = std::max(1, static_cast<int>(std::ceil(glm::length(delta) / (s.radius * 0.5f))));
    glm::vec2 pos{state.position.x, state.position.z};
    for (int i = 0; i < steps; ++i) {
        glm::vec2 next = pos + delta / static_cast<float>(steps);
        next = world.ResolveCircle(next, s.radius, state.position.y, s.height, s.stepHeight);

        // Terrain that rises more than a step (cliffs, steep banks) blocks like a wall.
        if (world.TerrainHeight(next.x, next.y) > state.position.y + s.stepHeight) {
            next = pos;
        }

        // Wading out, the water gets too deep to go on: slide along the shallows instead. (Not when dropping in from a
        // height, and never in the way of coming back out.)
        const auto tooDeep = [&](glm::vec2 p) {
            const float bottom = world.TerrainHeight(p.x, p.y);
            return bottom < world.WadeFloor() && bottom < state.position.y && state.position.y < world.WadeFloor() + 2.0f;
        };
        if (tooDeep(next)) {
            const glm::vec2 alongX(next.x, pos.y), alongZ(pos.x, next.y);
            next = !tooDeep(alongX) ? alongX : !tooDeep(alongZ) ? alongZ : pos;
        }

        // Step up onto low ledges and stairs as we walk.
        if (state.grounded) {
            const float ground = world.GroundHeight(next.x, next.y, state.position.y, s.stepHeight);
            if (ground > state.position.y) {
                state.position.y = ground;
            }
        }
        pos = next;
    }

    const glm::vec2 actual = (pos - glm::vec2(state.position.x, state.position.z)) / std::max(dt, 1e-6f);
    state.position.x = pos.x;
    state.position.z = pos.y;
    // If a wall stopped us, don't keep pushing into it.
    state.velocity.x = actual.x;
    state.velocity.z = actual.y;

    // Vertical movement and landing.
    const float ground = world.GroundHeight(pos.x, pos.y, state.position.y, s.stepHeight);
    float y = state.position.y + state.velocity.y * dt;

    // While walking downhill, stick to the ground instead of launching off small bumps.
    const float snap = state.grounded ? s.stepHeight : 0.0f;
    if (y <= ground + 0.001f || (state.velocity.y <= 0.0f && y - ground <= snap)) {
        y = ground;
        state.velocity.y = 0.0f;
        state.grounded = true;
    } else {
        state.grounded = false;
    }
    state.position.y = y;

    // Stay inside the world.
    state.position.x = std::clamp(state.position.x, world.MinBounds().x + 1.0f, world.MaxBounds().x - 1.0f);
    state.position.z = std::clamp(state.position.z, world.MinBounds().y + 1.0f, world.MaxBounds().y - 1.0f);
}

} // namespace mv
