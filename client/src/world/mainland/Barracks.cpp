#include "world/mainland/CityBuildings.h"

#include "world/mainland/CityMaterials.h"
#include "world/props/BuildingParts.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// The barracks, its training yard and the royal stables.
namespace mv::city {

namespace {

constexpr float kPi = glm::pi<float>();

using parts::Frame;

} // namespace

void Stables(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.19f, 0.10f));
    const glm::vec4 dark = Lit(glm::vec3(0.16f, 0.10f, 0.06f));
    const glm::vec4 thatch = Lit(glm::vec3(0.36f, 0.29f, 0.14f));
    constexpr float W = 9.0f, D = 3.2f, H = 3.4f;
    f.Solid(0.0f, H * 0.5f, -D + 0.2f, {W * 2.0f, H, 0.4f}, wood); // the back wall
    for (const float side : {-1.0f, 1.0f}) f.Solid(side * (W - 0.2f), H * 0.5f, 0.0f, {0.4f, H, D * 2.0f}, wood);
    f.GableRoof(W, D, H, H + 2.4f, thatch, wood, 0.6f);
    // Stalls: partitions, half doors, a lantern.
    for (float x = -W + 3.0f; x < W - 0.5f; x += 3.0f) f.Box(x, 1.0f, -0.2f, {0.15f, 2.0f, D * 2.0f - 0.8f}, dark);
    for (float x = -W + 1.5f; x < W; x += 3.0f) {
        f.Box(x, 0.6f, D - 0.1f, {2.6f, 1.2f, 0.1f}, wood);
        b.Haystack(f.P(x, 0.0f, -D + 1.2f));
    }
    f.Box(0.0f, H - 0.4f, D, {0.25f, 0.3f, 0.25f}, Glow(kLamp));
    // In front: a trough, more hay, a cart.
    f.Box(-4.0f, 0.4f, D + 1.8f, {3.0f, 0.8f, 0.8f}, dark);
    f.Box(-4.0f, 0.75f, D + 1.8f, {2.7f, 0.05f, 0.55f}, StillWater(kWater * 1.5f));
    b.Haystack(f.P(6.0f, 0.0f, D + 2.2f));
    b.Cart(f.P(W + 3.0f, 0.0f, 1.0f), yaw + 0.4f, 0.0f, false);
}

void TrainingYard(PropBuilder& b, const glm::vec3& g, float yaw, float half)
{
    Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.20f, 0.11f));
    const glm::vec4 straw = Lit(glm::vec3(0.55f, 0.45f, 0.20f));
    b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 0.03f, 0.0f), {half * 2.0f, 0.04f, half * 2.0f}, yaw), Lit(glm::vec3(0.26f, 0.2f, 0.13f)));
    // A fence round three sides; the open side toward the street.
    b.Fence(f.P(-half, 0.0f, -half), f.P(half, 0.0f, -half), 0.0f);
    b.Fence(f.P(-half, 0.0f, -half), f.P(-half, 0.0f, half), 0.0f);
    b.Fence(f.P(half, 0.0f, -half), f.P(half, 0.0f, half), 0.0f);
    // Straw dummies on posts, arms out.
    for (int i = 0; i < 4; ++i) {
        const float x = -half + 2.5f + static_cast<float>(i) * (half * 2.0f - 5.0f) / 3.0f;
        b.Beam(f.P(x, 0.0f, -1.0f), f.P(x, 2.1f, -1.0f), 0.12f, wood);
        f.Box(x, 1.5f, -1.0f, {0.55f, 0.9f, 0.4f}, straw);
        b.Mesh().AddSphere(Transform(f.P(x, 2.2f, -1.0f), glm::vec3(0.4f)), 3, 6, straw);
        f.Box(x, 1.75f, -1.0f, {1.4f, 0.12f, 0.12f}, wood);
    }
    // Archery butts at the back, a rack of spears and shields.
    for (const float x : {-half * 0.5f, half * 0.5f}) {
        b.Mesh().AddCylinder(Transform(f.P(x, 1.2f, -half + 1.0f), {1.6f, 0.4f, 1.6f}, yaw, kPi * 0.5f), 14, straw);
        b.Mesh().AddCylinder(Transform(f.P(x, 1.2f, -half + 1.22f), {0.9f, 0.04f, 0.9f}, yaw, kPi * 0.5f), 14, Lit(glm::vec3(0.6f, 0.08f, 0.06f)));
        b.Mesh().AddCylinder(Transform(f.P(x, 1.2f, -half + 1.25f), {0.35f, 0.04f, 0.35f}, yaw, kPi * 0.5f), 10, Lit(glm::vec3(0.62f, 0.55f, 0.2f)));
    }
    f.Box(-half + 0.8f, 0.9f, half * 0.3f, {0.2f, 0.1f, 3.0f}, wood);
    for (float z = -1.2f; z <= 1.21f; z += 0.6f) b.Spear(f.P(-half + 0.8f, 0.0f, half * 0.3f + z));
}

void Barracks(PropBuilder& b, const glm::vec3& g, float yaw, float len)
{
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(kLimestone * 0.9f);
    const glm::vec4 slate = Lit(kSlate + glm::vec3(0.02f));
    constexpr float D = 3.5f, H = 5.0f;
    f.Solid(0.0f, H * 0.5f - 0.4f, 0.0f, {len * 2.0f, H + 0.8f, D * 2.0f}, stone);
    f.GableRoof(len, D, H, H + 3.0f, slate, stone, 0.4f);
    for (float x = -len + 1.5f; x < len - 1.0f; x += 2.5f) {
        if (std::abs(x) < 1.5f) continue;
        for (const float side : {-1.0f, 1.0f}) f.Box(x, 3.0f, side * (D + 0.04f), {0.5f, 1.1f, 0.08f}, b.Chance(0.7f) ? Glow(kWindow * 0.6f) : Lit(glm::vec3(0.08f)));
    }
    f.Box(0.0f, 1.25f, D + 0.05f, {1.5f, 2.5f, 0.1f}, Lit(glm::vec3(0.18f, 0.1f, 0.05f)));
    f.Box(0.0f, 2.9f, D + 0.2f, {0.25f, 0.3f, 0.25f}, Glow(kLamp));
    for (const float side : {-1.0f, 1.0f}) {
        const float x = side * 3.2f;
        f.Box(x, 1.0f, D + 0.5f, {1.8f, 0.1f, 0.1f}, Lit(glm::vec3(0.25f, 0.16f, 0.08f)));
        for (float k = -0.6f; k <= 0.61f; k += 0.4f) b.Spear(f.P(x + k, 0.0f, D + 0.5f));
        b.Shield(f.P(x + side * 1.4f, 1.0f, D + 0.15f));
    }
    f.Box(-len + 1.0f, H + 2.4f, 0.0f, {0.9f, 2.8f, 0.9f}, stone); // a chimney
}

} // namespace mv::city
