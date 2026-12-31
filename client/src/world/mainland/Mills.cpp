#include "world/mainland/CityBuildings.h"

#include "world/mainland/CityMaterials.h"
#include "world/props/BuildingParts.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// The windmills and the watermill.
namespace mv::city {

namespace {

constexpr float kPi = glm::pi<float>();

using parts::Frame;

} // namespace

void Windmill(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(glm::vec3(0.55f, 0.52f, 0.46f) * b.R(0.9f, 1.05f));
    const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.20f, 0.11f));
    const glm::vec4 sail = Lit(glm::vec3(0.62f, 0.58f, 0.50f));
    // The tower, a little narrower at the top (two stacked cylinders), its cap.
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 3.5f, 0.0f), {7.0f, 7.0f, 7.0f}), 16, stone);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 9.5f, 0.0f), {5.8f, 5.0f, 5.8f}), 16, stone);
    b.Collision().AddCylinder({g.x, g.z}, 3.5f, g.y - 1.0f, g.y + 12.0f);
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 13.6f, 0.0f), {6.6f, 3.4f, 6.6f}), 16, wood);
    f.Box(0.0f, 1.2f, 3.48f, {1.2f, 2.4f, 0.1f}, Lit(glm::vec3(0.2f, 0.11f, 0.06f)));
    f.Box(0.0f, 8.0f, 2.95f, {0.7f, 0.9f, 0.1f}, Glow(kWindow * 0.5f));
    // The sails on their hub, out in front of the cap, a little turned.
    const glm::vec3 hub = f.P(0.0f, 12.0f, 3.6f);
    b.Mesh().AddCylinder(Transform(hub, {0.7f, 1.2f, 0.7f}, yaw, kPi * 0.5f), 8, wood);
    const float turn = b.R(0.0f, kPi * 0.5f);
    for (int i = 0; i < 4; ++i) {
        const float a = turn + kPi * 0.5f * static_cast<float>(i);
        const glm::vec3 out(std::cos(a), std::sin(a), 0.0f);
        const glm::vec3 local = glm::vec3(f.L * glm::vec4(out, 0.0f));
        b.Beam(hub, hub + local * 7.5f, 0.18f, wood);
        b.Mesh().AddBox(Transform(hub + local * 4.6f + glm::vec3(f.L * glm::vec4(0, 0, 0.1f, 0)), {1.5f, 5.6f, 0.05f}, yaw, 0.0f, a - kPi * 0.5f), sail);
    }
}

void Watermill(PropBuilder& b, const glm::vec3& g, float yaw, float waterLevel)
{
    Frame f(b, g, yaw); // the wheel on the house's +X side, in the water
    const glm::vec4 stone = Lit(glm::vec3(0.42f, 0.39f, 0.34f));
    const glm::vec4 wood = Lit(glm::vec3(0.26f, 0.17f, 0.09f));
    const glm::vec4 tiles = Lit(glm::vec3(0.30f, 0.13f, 0.08f));
    f.Solid(0.0f, 2.6f, 0.0f, {8.0f, 6.0f, 6.5f}, stone);
    f.GableRoof(4.0f, 3.25f, 5.6f, 8.6f, tiles, stone, 0.5f);
    f.Box(-1.5f, 1.2f, 3.3f, {1.2f, 2.4f, 0.1f}, Lit(glm::vec3(0.2f, 0.11f, 0.06f)));
    f.Box(1.6f, 3.6f, 3.3f, {1.0f, 1.0f, 0.08f}, Glow(kWindow * 0.6f));
    f.Box(2.2f, 7.4f, -1.4f, {0.8f, 2.2f, 0.8f}, stone);
    // The wheel: a rim, spokes and paddles, half in the water.
    const glm::vec3 axle = f.P(5.0f, waterLevel + 1.4f, 0.0f);
    constexpr float kR = 2.6f;
    b.Mesh().AddCylinder(Transform(axle, {0.4f, 1.6f, 0.4f}, yaw, 0.0f, kPi * 0.5f), 8, wood);
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
        const glm::vec3 out = glm::vec3(f.L * glm::vec4(0.0f, std::sin(a), std::cos(a), 0.0f));
        b.Mesh().AddBox(Transform(axle + out * (kR * 0.5f), {1.2f, 0.12f, kR}, yaw, -a, 0.0f), wood);
        b.Mesh().AddBox(Transform(axle + out * kR, {1.4f, 0.12f, 0.9f}, yaw, -a + kPi * 0.5f, 0.0f), wood);
    }
    // The race: a wooden channel bringing water over the wheel.
    f.Box(5.0f, waterLevel + kR * 2.0f + 0.3f, -3.0f, {1.4f, 0.3f, 6.0f}, wood);
}

} // namespace mv::city
