#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// The siege camp and wreckage before the gate.
namespace mv::island {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void BuildBattlefield(PropBuilder& b)
{
    // Siege ladders still against the south wall.
    b.Ladder({-18.0f, 0.0f, -34.5f}, {-18.5f, 9.8f, -31.4f}, 0.9f, 0.3f);
    b.Ladder({20.0f, 0.0f, -34.8f}, {19.6f, 9.6f, -31.4f}, 0.9f, 0.7f);
    b.Ladder({-10.5f, 0.0f, -36.0f}, {-13.0f, 0.4f, -42.0f}, 0.9f, 0.5f); // knocked down

    // Arrows in the ground before the gate and stuck in the wall.
    for (int i = 0; i < 90; ++i) {
        const float x = b.R(-22.0f, 22.0f);
        const float z = b.R(-58.0f, -33.0f);
        b.Arrow({x, Ground(x, z) - 0.15f, z}, glm::vec3(b.R(-0.3f, 0.3f), -1.0f, b.R(0.3f, 0.9f)));
    }
    for (int i = 0; i < 40; ++i) {
        const glm::vec3 tip(b.R(-25.0f, 25.0f), b.R(1.0f, 8.5f), -31.4f);
        if (std::abs(tip.x) < 5.0f) {
            continue;
        }
        b.Arrow(tip, glm::vec3(b.R(-0.3f, 0.3f), b.R(-0.4f, 0.1f), 1.0f));
    }

    // Banners hanging on the outer face of the gatehouse.
    b.Banner({-7.5f, 12.5f, -34.1f}, 5.5f, 0.0f, 0.15f);
    b.Banner({7.5f, 12.5f, -34.1f}, 3.0f, 0.0f, 0.5f);

    // Siege line of sharpened stakes across the approach, broken where roads pass.
    for (float x = -70.0f; x <= 70.0f; x += 1.3f) {
        const float z = -72.0f + 0.004f * x * x + b.R(-0.4f, 0.4f);
        if (RoadDistance(x, z) < 6.0f || b.Chance(0.15f)) {
            continue;
        }
        b.Stake({x, Ground(x, z), z}, glm::vec3(b.R(-0.15f, 0.15f), 0.0f, b.R(0.45f, 0.7f)), b.R(1.8f, 2.6f), b.R(0.35f, 1.0f));
    }

    // Wrecked catapult.
    {
        const glm::vec3 p(-26.0f, Ground(-26.0f, -86.0f), -86.0f);
        const glm::vec4 wood = b.WoodColor(0.85f);
        b.Mesh().AddBox(Transform(p + glm::vec3(-1.4f, 0.8f, 0.0f), glm::vec3(0.4f, 0.4f, 6.0f), 0.0f, 0.0f, 0.1f), wood);
        b.Mesh().AddBox(Transform(p + glm::vec3(1.4f, 0.6f, 0.0f), glm::vec3(0.4f, 0.4f, 6.0f), 0.0f, 0.0f, 0.1f), wood);
        for (float z : {-2.6f, 0.0f, 2.6f}) {
            b.Mesh().AddBox(p + glm::vec3(0.0f, 0.75f, z), glm::vec3(3.2f, 0.3f, 0.3f), wood);
        }
        b.Beam(p + glm::vec3(-1.4f, 0.8f, -1.0f), p + glm::vec3(-0.2f, 4.0f, 0.2f), 0.35f, wood);
        b.Beam(p + glm::vec3(1.4f, 0.6f, -1.0f), p + glm::vec3(0.2f, 3.1f, 0.0f), 0.35f, wood); // snapped
        b.Beam(p + glm::vec3(0.0f, 0.3f, 3.0f), p + glm::vec3(0.8f, 1.6f, -5.0f), 0.4f, wood);  // fallen throwing arm
        for (int i = 0; i < 3; ++i) {
            const float zx = i < 2 ? -2.0f : 2.0f;
            const float side = i == 1 ? 1.0f : -1.0f;
            b.Mesh().AddCylinder(Transform(p + glm::vec3(1.75f * side, 0.6f, zx), glm::vec3(1.3f, 0.2f, 1.3f), 0.0f, 0.0f, kPi * 0.5f), 12, wood);
        }
        b.Collision().AddBox(p + glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(3.6f, 2.0f, 6.2f));
        b.Fire(p + glm::vec3(0.3f, 0.6f, 0.5f), 1.2f, 16.0f);
        b.Rock(p + glm::vec3(4.0f, 0.5f, 3.0f), 1.3f, 0.0f, true); // unused shot
        b.Rock(p + glm::vec3(4.8f, 0.4f, 1.6f), 1.1f, 0.0f, true);
    }

    // Ruined siege camp along the road further south.
    for (int i = 0; i < 11; ++i) {
        const float z = b.R(-140.0f, -100.0f);
        const float side = b.Chance(0.5f) ? -1.0f : 1.0f;
        const float x = RoadCenterX(z) + side * b.R(8.0f, 30.0f);
        if (RoadDistance(x, z) < 5.0f) {
            continue;
        }
        b.Tent({x, Ground(x, z), z}, b.Chance(0.45f), b.Chance(0.4f) ? b.R(0.5f, 0.9f) : 0.0f);
    }
    {
        const float x = RoadCenterX(-108.0f) + 12.0f;
        b.Fire({x, Ground(x, -108.0f) + 0.05f, -108.0f}, 0.9f, 14.0f);
    }

    // Dead, burnt trees on the battlefield.
    for (int i = 0; i < 40; ++i) {
        const float x = b.R(-90.0f, 90.0f);
        const float z = b.R(-150.0f, 40.0f);
        if (std::max(std::abs(x), std::abs(z)) < 48.0f || RoadDistance(x, z) < 7.0f || IslandCliffDistance(x, z) < 8.0f) {
            continue;
        }
        b.DeadTree({x, Ground(x, z), z});
    }

    // Loose rocks along the cliff edge.
    for (int i = 0; i < 120; ++i) {
        const float x = b.R(-150.0f, 140.0f);
        const float z = b.R(-150.0f, 90.0f);
        const float e = IslandCliffDistance(x, z);
        if (e > 1.0f && e < 7.0f) {
            const float size = b.R(0.5f, 2.0f);
            b.Rock({x, Ground(x, z) + 0.2f, z}, size, 0.0f, size > 1.2f);
        }
    }

    for (const Crater& c : kCraters) {
        b.RubblePile({c.x, Ground(c.x, c.z) - 0.6f, c.z}, c.radius * 0.6f, 8, 0.6f);
    }
}

} // namespace mv::island
