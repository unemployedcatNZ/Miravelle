#pragma once

// What the networking tests share.

#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/world/CollisionWorld.h"

namespace net_tests {

using namespace mv;

inline std::unique_ptr<CollisionWorld> FlatWorld()
{
    auto world = std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
    world->AddBox({10.0f, 1.0f, 0.0f}, {2.0f, 2.0f, 6.0f}); // a wall to bump into
    world->AddCylinder({-5.0f, 5.0f}, 1.0f, 0.0f, 0.3f);    // a low step to climb
    return world;
}

inline net::MoveCommand Walk(glm::vec2 direction, float dt = 1.0f / 60.0f)
{
    net::MoveCommand c;
    c.deltaSeconds = dt;
    c.direction = direction;
    c.speed = 6.0f;
    return c;
}

inline net::WorldRules Rules()
{
    net::WorldRules rules;
    rules.spawn = {0.0f, 0.0f, 0.0f};
    rules.killHeight = -20.0f;
    return rules;
}

} // namespace net_tests
