#include "world/mainland/MainlandParts.h"

#include "world/mainland/CityBuildings.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// Kingsreach Graveyard.
namespace mv::miravelle {

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void Graveyard(PropBuilder& b)
{
    using namespace mainland;
    const glm::vec2 out(std::cos(kCathedralAngle), std::sin(kCathedralAngle)), along(-out.y, out.x);
    const float face = std::atan2(out.x, out.y); // local +Z, towards the gate
    constexpr float HX = 17.0f, HZ = 9.0f;
    auto xz = [&](float x, float z) { return kGraveyard + along * x + out * z; };
    auto P = [&](float x, float z, float up = 0.0f) {
        const glm::vec2 p = xz(x, z);
        return glm::vec3(p.x, Ground(p.x, p.y) + up, p.y);
    };
    const glm::vec4 stone = Lit(glm::vec3(0.52f, 0.5f, 0.45f));
    const glm::vec4 coping = Lit(glm::vec3(0.62f, 0.6f, 0.54f));
    const glm::vec4 moss = Lit(glm::vec3(0.36f, 0.4f, 0.3f));
    const glm::vec4 gravel = Lit(glm::vec3(0.5f, 0.46f, 0.4f));
    const glm::vec4 wood = b.WoodColor();

    // The wall, in short lengths that step with the ground; a gap at the gate.
    auto wallRun = [&](glm::vec2 a, glm::vec2 c, bool gate) {
        const int n = static_cast<int>(std::ceil(glm::length(c - a) / 2.0f));
        for (int i = 0; i < n; ++i) {
            const glm::vec2 m = a + (c - a) * ((i + 0.5f) / n);
            if (gate && std::abs(m.x) < 2.0f) continue;
            const float len = glm::length(c - a) / n + 0.08f;
            const bool runsX = std::abs(c.x - a.x) > 0.1f;
            const float yaw = face + (runsX ? kPi * 0.5f : 0.0f);
            const glm::vec3 base = P(m.x, m.y);
            b.SolidBox(base + glm::vec3(0.0f, 0.45f, 0.0f), {0.55f, 1.3f, len}, b.Chance(0.25f) ? moss : stone, yaw);
            b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 1.15f, 0.0f), {0.75f, 0.12f, len}, yaw), coping);
        }
    };
    wallRun({-HX, HZ}, {HX, HZ}, true);
    wallRun({-HX, -HZ}, {HX, -HZ}, false);
    wallRun({-HX, -HZ}, {-HX, HZ}, false);
    wallRun({HX, -HZ}, {HX, HZ}, false);
    for (const float x : {-HX, HX}) for (const float z : {-HZ, HZ}) b.SolidBox(P(x, z, 0.6f), {0.9f, 1.6f, 0.9f}, coping, face);

    // The lychgate: four posts and a little pitched roof over the way in, lanterns either side.
    for (const float x : {-1.6f, 1.6f}) {
        for (const float z : {HZ - 0.7f, HZ + 0.7f}) b.Beam(P(x, z, -0.2f), P(x, z, 2.6f), 0.2f, wood);
        b.Lantern(P(x * 1.9f, HZ + 1.6f), 2.6f, true);
    }
    const glm::vec3 gate = P(0.0f, HZ);
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec2 o = out * (side * 0.75f);
        b.Mesh().AddBox(Transform(gate + glm::vec3(o.x, 3.0f, o.y), {4.4f, 0.14f, 1.9f}, face, side * 0.55f),
            Lit(glm::vec3(0.22f, 0.2f, 0.2f)));
    }
    b.Mesh().AddBox(Transform(gate + glm::vec3(0.0f, 2.55f, 0.0f), {3.6f, 0.2f, 0.25f}, face), wood);

    // The gravel path from the street up through the gate to the tomb, and a cross path.
    for (float z = -5.0f; z < 15.0f; z += 0.9f) b.Mesh().AddBox(Transform(P(0.0f, z, 0.04f), {2.2f, 0.08f, 1.0f}, face), gravel);
    for (float x = -HX + 1.5f; x < HX - 1.0f; x += 0.9f) {
        if (std::abs(x) > 1.0f) b.Mesh().AddBox(Transform(P(x, 1.0f, 0.04f), {1.0f, 0.08f, 1.6f}, face), gravel);
    }

    // The family tomb at the top: a stone house with a pitched roof, columns at its door.
    {
        const glm::vec3 t = P(0.0f, -6.2f);
        b.SolidBox(t + glm::vec3(0.0f, 1.6f, 0.0f), {5.0f, 3.6f, 3.6f}, stone, face);
        b.SolidBox(t + glm::vec3(0.0f, 0.2f, 0.0f), {5.8f, 0.6f, 4.4f}, coping, face);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec2 o = out * (side * 1.0f);
            b.Mesh().AddBox(Transform(t + glm::vec3(o.x, 4.05f, o.y), {5.6f, 0.25f, 2.4f}, face, side * 0.5f), coping);
        }
        const glm::vec2 front = out * 1.85f;
        b.Mesh().AddBox(Transform(t + glm::vec3(front.x, 1.3f, front.y), {1.4f, 2.4f, 0.1f}, face), Lit(glm::vec3(0.12f, 0.1f, 0.09f)));
        for (const float x : {-1.6f, 1.6f}) {
            const glm::vec2 c = along * x + out * 2.1f;
            b.Mesh().AddCylinder(Transform(t + glm::vec3(c.x, 1.7f, c.y), {0.45f, 3.4f, 0.45f}), 8, coping);
        }
        b.Statue(P(0.0f, -3.4f), face, 1.6f);
    }

    // The graves in rows, facing the gate; older and more crooked towards the back.
    for (float z = -3.0f; z <= HZ - 2.2f; z += 2.4f) {
        if (std::abs(z - 1.0f) < 1.3f) continue; // the cross path
        for (float x = -HX + 1.6f; x <= HX - 1.4f; x += 2.0f) {
            if (std::abs(x) < 2.0f || (z < -1.0f && std::abs(x) < 4.5f) || !b.Chance(0.86f)) continue;
            const float jx = x + b.R(-0.25f, 0.25f), jz = z + b.R(-0.2f, 0.2f);
            const glm::vec3 g = P(jx, jz);
            const float yaw = face + b.R(-0.08f, 0.08f);
            const float kind = b.R(0.0f, 1.0f);
            if (kind < 0.55f) {
                b.Gravestone(g, yaw);
            } else if (kind < 0.75f) { // a stone cross
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 0.75f, 0.0f), {0.18f, 1.5f, 0.18f}, yaw, 0.0f, b.R(-0.06f, 0.06f)), coping);
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.1f, 0.0f), {0.8f, 0.16f, 0.18f}, yaw), coping);
                b.Collision().AddBox(g + glm::vec3(0.0f, 0.75f, 0.0f), {0.4f, 1.5f, 0.4f}, yaw);
                const glm::vec2 m = out * 0.9f;
                b.Mesh().AddBox(Transform(g + glm::vec3(m.x, 0.05f, m.y), {0.8f, 0.2f, 1.6f}, yaw), Lit(glm::vec3(0.09f, 0.08f, 0.06f)));
            } else if (kind < 0.92f) { // a tomb chest
                const glm::vec2 m = out * 0.6f;
                const glm::vec3 c = g + glm::vec3(m.x, 0.0f, m.y);
                b.SolidBox(c + glm::vec3(0.0f, 0.35f, 0.0f), {0.9f, 0.8f, 1.9f}, b.Chance(0.4f) ? moss : stone, yaw);
                b.Mesh().AddBox(Transform(c + glm::vec3(0.0f, 0.8f, 0.0f), {1.05f, 0.12f, 2.05f}, yaw), coping);
            } else { // an obelisk
                b.SolidBox(g + glm::vec3(0.0f, 0.25f, 0.0f), {0.8f, 0.5f, 0.8f}, coping, yaw);
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.4f, 0.0f), {0.4f, 1.9f, 0.4f}, yaw), stone);
                b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 2.6f, 0.0f), {0.5f, 0.5f, 0.5f}), 4, stone);
                b.Collision().AddBox(g + glm::vec3(0.0f, 1.2f, 0.0f), {0.5f, 2.4f, 0.5f}, yaw);
            }
            if (b.Chance(0.25f)) b.Bush(P(jx + 0.6f, jz + 0.3f), 0.35f);
        }
    }

    // Yews in the corners, a bench by the cross path.
    for (const float x : {-HX + 2.0f, HX - 2.0f}) for (const float z : {-HZ + 2.0f, HZ - 2.0f}) b.PineTree(P(x, z), b.R(6.0f, 8.0f));
    city::Bench(b, P(-3.5f, 1.0f), face + kPi * 0.5f);
    city::Bench(b, P(3.5f, 1.0f), face - kPi * 0.5f);
}

} // namespace mv::miravelle
