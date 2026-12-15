#include "TestFramework.h"

#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"
#include "miravelle/shared/world/Pathfinder.h"

#include <cmath>

using namespace mv;

namespace {

CollisionWorld FlatWorld()
{
    return CollisionWorld([](float, float) { return 0.0f; }, {-50.0f, -50.0f}, {50.0f, 50.0f});
}

// Follows waypoints with the real motor; returns where the character ends up.
glm::vec3 FollowRoute(const CollisionWorld& world, glm::vec3 start, const Pathfinder::Result& route)
{
    CharacterState state;
    state.position = start;
    state.grounded = true;
    MoveInput input;
    input.speed = 6.0f;
    for (const glm::vec3& waypoint : route.waypoints) {
        for (int i = 0; i < 60 * 20; ++i) {
            const glm::vec2 to = glm::vec2(waypoint.x, waypoint.z) - glm::vec2(state.position.x, state.position.z);
            if (glm::length(to) < 0.3f) {
                break;
            }
            input.direction = glm::normalize(to);
            StepCharacter(state, input, world, 1.0f / 60.0f);
        }
    }
    return state.position;
}

} // namespace

MV_TEST("A clear route is one straight line")
{
    CollisionWorld world = FlatWorld();
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {10, 0, 5});
    MV_CHECK(result.reachedGoal);
    MV_CHECK(result.waypoints.size() == 1);
}

MV_TEST("Routes walk around a wall")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.5f, 5.0f}, {12.0f, 3.0f, 0.6f}); // a wall across the way
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {0, 0, 10});
    MV_CHECK(result.reachedGoal);
    MV_CHECK(result.waypoints.size() >= 2);
    const glm::vec3 end = FollowRoute(world, {0, 0, 0}, result);
    MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(0.0f, 10.0f)) < 0.5f);
}

MV_TEST("A closed room is unreachable but you walk up to it")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.5f, 15.0f}, {10.0f, 3.0f, 0.6f});
    world.AddBox({0.0f, 1.5f, 25.0f}, {10.0f, 3.0f, 0.6f});
    world.AddBox({5.0f, 1.5f, 20.0f}, {0.6f, 3.0f, 10.6f});
    world.AddBox({-5.0f, 1.5f, 20.0f}, {0.6f, 3.0f, 10.6f});
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {0, 0, 20}, 50000);
    MV_CHECK(!result.reachedGoal);
    MV_CHECK(!result.waypoints.empty()); // still walks up to the wall
}

MV_TEST("Clicking a solid block walks beside it")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.0f, 10.0f}, {2.0f, 2.0f, 2.0f}); // a big crate
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {0, 2, 10});
    MV_CHECK(result.reachedGoal);
    const glm::vec3 end = result.waypoints.back();
    MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(0.0f, 10.0f)) < 2.5f);
}
