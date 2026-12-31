#include "world/mainland/CityBuildings.h"

#include "world/mainland/CityMaterials.h"
#include "world/props/BuildingParts.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// Kingsreach Cathedral.
namespace mv::city {

namespace {

constexpr float kPi = glm::pi<float>();

using parts::Frame;

// A tall window of coloured glass in a stone frame, in a wall facing local ±Z (across = false) or ±X (across = true).
void Stained(const Frame& f, float x, float y, float z, float w, float h, bool across)
{
    static const glm::vec3 kGlass[] = {{0.2f, 0.35f, 1.3f}, {1.2f, 0.25f, 0.2f}, {1.1f, 0.85f, 0.2f}, {0.3f, 0.9f, 0.35f}, {0.8f, 0.3f, 1.1f}};
    const glm::vec3 frame(across ? 0.1f : w + 0.3f, h + 0.3f, across ? w + 0.3f : 0.1f);
    f.Box(x, y, z, frame, Lit(glm::vec3(0.4f, 0.38f, 0.33f)));
    for (int i = 0; i < 3; ++i) {
        const float off = (static_cast<float>(i) - 1.0f) * w / 3.0f;
        const glm::vec3 pane(across ? 0.12f : w / 3.0f - 0.06f, h, across ? w / 3.0f - 0.06f : 0.12f);
        f.Box(x + (across ? 0.0f : off), y, z + (across ? off : 0.0f), pane, Glow(kGlass[static_cast<int>(f.b.R(0.0f, 4.99f))] * 0.7f));
    }
}

} // namespace

void Cathedral(PropBuilder& b, const glm::vec3& g, float yaw)
{
    // Local frame: the nave runs along X (west front at -X, the apse at +X), the main door in the west front.
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(glm::vec3(0.58f, 0.55f, 0.48f));
    const glm::vec4 dark = Lit(glm::vec3(0.46f, 0.43f, 0.37f));
    const glm::vec4 lead = Lit(glm::vec3(0.16f, 0.18f, 0.22f));
    const glm::vec4 gold = Lit(kGold);
    constexpr float L = 21.0f, W = 6.5f, H = 17.0f, A = 4.0f, AH = 8.0f; // nave half length, half width, height; aisle width, height

    // The nave, its aisles either side, the roofs.
    f.Solid(0.0f, H * 0.5f - 0.5f, 0.0f, {L * 2.0f, H + 1.0f, W * 2.0f}, stone);
    for (const float side : {-1.0f, 1.0f}) {
        f.Solid(0.0f, AH * 0.5f - 0.5f, side * (W + A * 0.5f), {L * 2.0f - 2.0f, AH + 1.0f, A}, dark);
        f.Box(0.0f, AH + 0.9f, side * (W + A * 0.5f), {L * 2.0f - 1.6f, 0.25f, A + 0.8f}, lead, 0.0f, side * -0.42f);
    }
    f.GableRoof(L, W, H, H + 7.5f, lead, stone, 0.4f);
    // The transept across the middle, as tall as the nave.
    {
        Frame t = f;
        t.L = glm::rotate(glm::translate(f.L, glm::vec3(4.0f, 0.0f, 0.0f)), kPi * 0.5f, glm::vec3(0, 1, 0));
        t.yaw = yaw + kPi * 0.5f;
        t.Solid(0.0f, H * 0.5f - 0.5f, 0.0f, {(W + A + 3.0f) * 2.0f, H + 1.0f, 9.0f}, stone);
        t.GableRoof(W + A + 3.0f, 4.5f, H, H + 6.0f, lead, stone, 0.4f);
        for (const float side : {-1.0f, 1.0f}) Stained(t, side * (W + A + 3.06f), H * 0.6f, 0.0f, 3.2f, 6.0f, true);
    }
    // The apse: a half-round end, its own conical roof.
    b.Mesh().AddCylinder(Transform(f.P(L, H * 0.42f - 0.5f, 0.0f), {W * 2.0f, H * 0.84f + 1.0f, W * 2.0f}), 18, stone);
    b.Collision().AddCylinder({f.P(L, 0.0f, 0.0f).x, f.P(L, 0.0f, 0.0f).z}, W, g.y - 1.0f, g.y + H);
    b.Mesh().AddCone(Transform(f.P(L, H * 0.84f + 3.0f, 0.0f), {W * 2.2f, 6.0f, W * 2.2f}), 18, lead);
    // Stained glass down the clerestory and the aisles; flying buttresses over the aisles.
    for (float x = -L + 4.0f; x < L - 1.0f; x += 5.0f) {
        if (std::abs(x - 4.0f) < 5.0f) continue;
        for (const float side : {-1.0f, 1.0f}) {
            Stained(f, x, H - 4.5f, side * (W + 0.06f), 1.6f, 4.5f, false);
            Stained(f, x, 3.8f, side * (W + A + 0.06f), 1.3f, 3.6f, false);
            const glm::vec3 pier = f.P(x + 2.5f, 0.0f, side * (W + A + 1.2f));
            b.Mesh().AddBox(Transform(pier + glm::vec3(0.0f, 5.5f, 0.0f), {1.0f, 11.0f, 1.4f}, yaw), dark);
            b.Collision().AddBox(pier + glm::vec3(0.0f, 5.5f, 0.0f), {1.0f, 11.0f, 1.4f}, yaw);
            b.Mesh().AddCone(Transform(pier + glm::vec3(0.0f, 12.2f, 0.0f), {1.0f, 2.4f, 1.0f}, yaw), 4, dark);
            b.Beam(f.P(x + 2.5f, 10.2f, side * (W + A + 0.8f)), f.P(x + 2.5f, H - 2.5f, side * (W + 0.1f)), 0.5f, dark);
        }
    }
    // The west front: two square towers, a tall spire between them on the crossing, the rose window, the great door.
    for (const float side : {-1.0f, 1.0f}) {
        const float tz = side * (W + 1.6f);
        f.Solid(-L - 1.0f, 13.0f, tz, {6.0f, 26.0f, 6.0f}, stone);
        f.Box(-L - 1.0f, 26.4f, tz, {6.6f, 0.8f, 6.6f}, dark);
        for (const float cx : {-1.0f, 1.0f}) {
            for (const float cz : {-1.0f, 1.0f}) {
                b.Mesh().AddCone(Transform(f.P(-L - 1.0f + cx * 2.6f, 28.4f, tz + cz * 2.6f), {0.9f, 3.2f, 0.9f}), 6, dark);
            }
        }
        b.Mesh().AddCone(Transform(f.P(-L - 1.0f, 30.5f, tz), {5.8f, 7.5f, 5.8f}, yaw + kPi * 0.25f), 4, lead);
        for (const float y : {9.0f, 16.0f, 22.5f}) f.Box(-L - 4.05f, y, tz, {0.1f, 3.0f, 1.2f}, Glow(kWindow * 0.5f));
    }
    {
        const glm::vec3 base = f.P(4.0f, H + 4.0f, 0.0f);
        b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 3.0f, 0.0f), {5.0f, 6.0f, 5.0f}, yaw), stone);
        b.Mesh().AddCone(Transform(base + glm::vec3(0.0f, 6.0f + 12.0f, 0.0f), {5.4f, 24.0f, 5.4f}, yaw + kPi * 0.125f), 8, lead);
        b.Beam(base + glm::vec3(0.0f, 29.5f, 0.0f), base + glm::vec3(0.0f, 33.0f, 0.0f), 0.18f, gold);
        b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 32.0f, 0.0f), {1.6f, 0.18f, 0.18f}, yaw + kPi * 0.5f), gold);
    }
    b.Mesh().AddCylinder(Transform(f.P(-L - 0.05f, H - 5.5f, 0.0f), {5.0f, 0.2f, 5.0f}, yaw, 0.0f, kPi * 0.5f), 20, Glow(glm::vec3(0.9f, 0.4f, 1.2f) * 0.9f));
    b.Mesh().AddCylinder(Transform(f.P(-L - 0.12f, H - 5.5f, 0.0f), {5.6f, 0.15f, 5.6f}, yaw, 0.0f, kPi * 0.5f), 20, dark);
    f.Box(-L - 0.1f, 3.0f, 0.0f, {0.2f, 6.0f, 3.4f}, Lit(glm::vec3(0.16f, 0.09f, 0.05f)));
    f.Box(-L - 0.25f, 6.4f, 0.0f, {0.3f, 0.6f, 4.4f}, gold);
    for (const float side : {-1.0f, 1.0f}) {
        b.Mesh().AddCylinder(Transform(f.P(-L - 0.5f, 3.2f, side * 2.3f), {0.6f, 6.4f, 0.6f}), 10, dark);
        b.WarmLight(f.P(-L - 1.5f, 3.0f, side * 2.6f), 0.8f, 9.0f);
        f.Box(-L - 0.45f, 3.0f, side * 3.0f, {0.3f, 0.45f, 0.3f}, Glow(kLamp));
    }
}

} // namespace mv::city
