#include "TestFramework.h"

#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <algorithm>
#include <cmath>

using namespace mv;

namespace {

constexpr float kDt = 1.0f / 60.0f;

CollisionWorld FlatWorld()
{
    return CollisionWorld([](float, float) { return 0.0f; }, {-100.0f, -100.0f}, {100.0f, 100.0f});
}

// Walks in a direction for some seconds.
void Walk(CharacterState& state, const CollisionWorld& world, glm::vec2 direction, float seconds, bool jumpFirst = false)
{
    MoveInput input;
    input.direction = direction;
    input.speed = 6.0f;
    for (int i = 0; i < static_cast<int>(seconds / kDt); ++i) {
        input.jump = jumpFirst && i == 0;
        StepCharacter(state, input, world, kDt);
    }
}

CharacterState StandingAt(float x, float z)
{
    CharacterState s;
    s.position = {x, 0.0f, z};
    s.grounded = true;
    return s;
}

} // namespace

MV_TEST("Walking moves at the requested speed")
{
    CollisionWorld world = FlatWorld();
    CharacterState s = StandingAt(0, 0);
    Walk(s, world, {0, 1}, 2.0f);
    // A little is lost while accelerating, but not much.
    MV_CHECK(s.position.z > 11.0f && s.position.z < 12.1f);
    MV_CHECK(std::abs(s.position.y) < 0.001f);
    MV_CHECK(s.grounded);
}

MV_TEST("A wall stops you")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0, 2.5f, 5}, {10, 5, 1}); // wall from z = 4.5 to 5.5
    CharacterState s = StandingAt(0, 0);
    Walk(s, world, {0, 1}, 3.0f);
    MV_CHECK(s.position.z < 4.5f - 0.3f);
    MV_CHECK(s.position.z > 3.5f);
}

MV_TEST("A rotated wall stops you")
{
    CollisionWorld world = FlatWorld();
    const float yaw = 0.6f;
    world.AddBox({0, 2.5f, 5}, {10, 5, 1}, yaw);
    // Walk straight at the wall's face, along its normal (the box's local Z axis).
    const glm::vec2 normal(std::sin(yaw), std::cos(yaw));
    const glm::vec2 start = glm::vec2(0, 5) - normal * 5.0f;
    CharacterState s = StandingAt(start.x, start.y);
    Walk(s, world, normal, 3.0f);
    const float along = glm::dot(glm::vec2(s.position.x, s.position.z) - glm::vec2(0, 5), normal);
    MV_CHECK(along < -0.5f - 0.3f); // stopped in front of the wall's near face
    MV_CHECK(along > -1.5f);
}

MV_TEST("You slide along a wall when walking into it at an angle")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0, 2.5f, 5}, {40, 5, 1});
    CharacterState s = StandingAt(0, 0);
    Walk(s, world, glm::normalize(glm::vec2(1, 1)), 3.0f);
    MV_CHECK(s.position.z < 4.5f);
    MV_CHECK(s.position.x > 8.0f); // kept moving sideways
}

MV_TEST("Cylinders block, like tree trunks")
{
    CollisionWorld world = FlatWorld();
    world.AddCylinder({0, 5}, 0.5f, 0.0f, 8.0f);
    CharacterState s = StandingAt(0, 0);
    Walk(s, world, {0, 1}, 2.0f);
    MV_CHECK(s.position.z < 5.0f - 0.5f);
}

MV_TEST("Low ledges can be stepped onto")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0, 0.15f, 6}, {10, 0.3f, 4}); // a 30 cm step
    CharacterState s = StandingAt(0, 0);
    Walk(s, world, {0, 1}, 1.4f);
    MV_CHECK(s.position.z > 5.0f);
    MV_CHECK(std::abs(s.position.y - 0.3f) < 0.01f);
}

MV_TEST("Tall ledges need a jump")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0, 0.5f, 6}, {10, 1.0f, 4}); // a 1 m crate
    CharacterState walker = StandingAt(0, 3.0f);
    Walk(walker, world, {0, 1}, 1.0f);
    MV_CHECK(walker.position.z < 4.0f);
    MV_CHECK(walker.position.y < 0.01f);

    CharacterState jumper = StandingAt(0, 3.0f);
    Walk(jumper, world, {0, 1}, 1.0f, true);
    MV_CHECK(jumper.position.z > 4.0f);
    MV_CHECK(std::abs(jumper.position.y - 1.0f) < 0.01f);
}

MV_TEST("Jumping goes up and lands again")
{
    CollisionWorld world = FlatWorld();
    CharacterState s = StandingAt(0, 0);
    MoveInput input;
    input.jump = true;
    float highest = 0.0f;
    for (int i = 0; i < 120; ++i) {
        StepCharacter(s, input, world, kDt);
        input.jump = false;
        highest = std::max(highest, s.position.y);
    }
    MV_CHECK(highest > 1.0f && highest < 1.4f);
    MV_CHECK(s.grounded);
    MV_CHECK(std::abs(s.position.y) < 0.001f);
}

MV_TEST("Steep terrain blocks like a wall, gentle slopes don't")
{
    // A cliff rising 10 m at z = 5, and a gentle ramp elsewhere.
    CollisionWorld cliff([](float, float z) { return z > 5.0f ? 10.0f : 0.0f; }, {-100, -100}, {100, 100});
    CharacterState s = StandingAt(0, 0);
    Walk(s, cliff, {0, 1}, 2.0f);
    MV_CHECK(s.position.z <= 5.0f);
    MV_CHECK(s.position.y < 0.01f);

    CollisionWorld ramp([](float, float z) { return std::max(0.0f, z) * 0.3f; }, {-100, -100}, {100, 100});
    CharacterState r = StandingAt(0, -1);
    Walk(r, ramp, {0, 1}, 2.0f);
    MV_CHECK(r.position.z > 8.0f);
    MV_CHECK(std::abs(r.position.y - r.position.z * 0.3f) < 0.05f);
    MV_CHECK(r.grounded);
}

MV_TEST("Walking off a ledge falls")
{
    CollisionWorld world([](float, float z) { return z > 2.0f ? -20.0f : 0.0f; }, {-100, -100}, {100, 100});
    CharacterState s = StandingAt(0, 0);
    Walk(s, world, {0, 1}, 3.0f);
    MV_CHECK(s.position.y < -19.0f);
}

MV_TEST("Raycast finds the ground and the tops of solid things")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({10, 1.0f, 0}, {2, 2, 2}); // a 2 m crate at x = 10
    glm::vec3 hit;

    // Looking down at the ground from above.
    MV_CHECK(world.Raycast({0, 10, 0}, {0, -1, 0}, 100.0f, hit));
    MV_CHECK(std::abs(hit.y) < 0.01f && std::abs(hit.x) < 0.01f);

    // A slanted ray lands where geometry says it should: y = 10 - t, x = t, so x = 10 at the ground...
    MV_CHECK(world.Raycast({0, 10, 0}, glm::normalize(glm::vec3(1, -1, 0)), 100.0f, hit));
    // ...but the crate (top at y = 2, from x = 9) is hit first, on its top surface.
    MV_CHECK(std::abs(hit.y - 2.0f) < 0.01f);
    MV_CHECK(hit.x > 7.5f && hit.x < 9.5f);

    // Looking up at the sky hits nothing.
    MV_CHECK(!world.Raycast({0, 10, 0}, {0, 1, 0}, 100.0f, hit));
}

MV_TEST("Fast movement can't pass through a thin wall")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0, 1.5f, 5}, {10, 3, 0.1f});
    CharacterState s = StandingAt(0, 0);
    MoveInput input;
    input.direction = {0, 1};
    input.speed = 60.0f;
    for (int i = 0; i < 60; ++i) {
        StepCharacter(s, input, world, kDt);
    }
    MV_CHECK(s.position.z < 5.0f);
}
