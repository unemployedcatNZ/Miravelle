#include "world/mainland/MainlandParts.h"

#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// The wall around Kingsreach, its towers and gates.
namespace mv::miravelle {

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void CityWall(PropBuilder& b)
{
    using namespace mainland;
    constexpr float kHeight = 11.0f, kThick = 3.2f, kGateHalf = 4.5f;
    auto stone = [&] { return Lit(kLimestone * b.R(0.82f, 0.98f)); };
    auto nearGate = [&](glm::vec2 p, float margin) {
        for (const glm::vec2 g : kGates) {
            if (glm::distance(p, g) < margin) return true;
        }
        return false;
    };
    auto tower = [&](glm::vec2 at, float radius, float height) {
        const float y = Ground(at.x, at.y);
        b.Mesh().AddCylinder(Transform({at.x, y + height * 0.5f - 1.0f, at.y}, {radius * 2.0f, height + 2.0f, radius * 2.0f}), 16, stone());
        parts::TowerStonework(b, {at.x, y, at.y}, radius, height, kLimestone * 0.92f);
        b.Collision().AddCylinder(at, radius, y - 2.0f, y + height);
        b.Mesh().AddCylinder(Transform({at.x, y + height + 0.4f, at.y}, {radius * 2.3f, 0.8f, radius * 2.3f}), 16, stone());
        const float roof = radius * 2.0f;
        parts::ConeRoof(b, {at.x, y + height + 0.8f, at.y}, radius * 1.2f, roof, Lit(kRoof * b.R(0.9f, 1.1f)));
        const float top = y + height + 0.8f + roof;
        b.Beam({at.x, top, at.y}, {at.x, top + 2.4f, at.y}, 0.08f, Lit(kGold));
        b.Mesh().AddBox(Transform({at.x + 0.7f, top + 2.0f, at.y}, {1.4f, 0.6f, 0.05f}, b.R(-0.4f, 0.4f)), Lit(kRoyalBlue));
        for (int i = 0; i < 2; ++i) {
            const float a = b.R(0.0f, 2.0f * kPi);
            b.Mesh().AddBox(Transform({at.x + std::cos(a) * (radius - 0.02f), y + height * b.R(0.45f, 0.8f), at.y + std::sin(a) * (radius - 0.02f)}, {0.25f, 0.9f, 0.1f},
                std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f), Glow(kWindow * 0.6f));
        }
    };

    constexpr int kSegments = 132;
    for (int i = 0; i < kSegments; ++i) {
        const float a0 = 2.0f * kPi * static_cast<float>(i) / kSegments, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kSegments;
        const glm::vec2 p0 = kCity + glm::vec2(std::cos(a0), std::sin(a0)) * kWallRadius, p1 = kCity + glm::vec2(std::cos(a1), std::sin(a1)) * kWallRadius;
        const glm::vec2 mid = (p0 + p1) * 0.5f;
        if (nearGate(mid, kGateHalf + 4.5f)) continue;
        const glm::vec2 out = glm::normalize(mid - kCity);
        const float len = glm::distance(p0, p1) + 0.3f;
        const float yaw = std::atan2(-(p1 - p0).y, (p1 - p0).x);
        const float y = Ground(mid.x, mid.y);
        b.SolidBox({mid.x, y + kHeight * 0.5f - 1.5f, mid.y}, {len, kHeight + 3.0f, kThick}, stone(), yaw);
        b.Mesh().AddBox(Transform({mid.x + out.x * 0.15f, y + kHeight - 2.4f, mid.y + out.y * 0.15f}, {len, 0.35f, kThick + 0.3f}, yaw), stone());
        // A sloping footing, courses of stone up the face, corbels under the walk.
        const glm::vec3 shade = kLimestone * (0.74f + 0.04f * static_cast<float>(i % 3));
        b.Mesh().AddBox(Transform({mid.x, y + 0.3f, mid.y}, {len, 2.2f, kThick + 1.0f}, yaw), Lit(shade));
        for (int k = 1; k <= 3; ++k) b.Mesh().AddBox(Transform({mid.x, y + 2.2f * static_cast<float>(k), mid.y}, {len, 0.12f, kThick + 0.06f}, yaw), Lit(shade));
        for (const float t : {0.15f, 0.5f, 0.85f}) {
            const glm::vec2 p = glm::mix(p0, p1, t) + out * (kThick * 0.5f + 0.2f);
            b.Mesh().AddBox(Transform({p.x, y + kHeight - 2.95f, p.y}, {0.45f, 0.75f, 0.4f}, yaw), Lit(shade * 1.08f));
        }
        for (const float t : {0.25f, 0.75f}) {
            const glm::vec2 p = glm::mix(p0, p1, t) + out * (kThick * 0.5f - 0.3f);
            b.Mesh().AddBox(Transform({p.x, y + kHeight + 0.6f, p.y}, {1.1f, 1.2f, 0.6f}, yaw), stone());
            const glm::vec2 slit = glm::mix(p0, p1, t) + out * (kThick * 0.5f + 0.01f);
            b.Mesh().AddBox(Transform({slit.x, y + kHeight + 0.6f, slit.y}, {0.14f, 0.7f, 0.04f}, yaw), Lit(glm::vec3(0.03f, 0.03f, 0.035f)));
            b.Mesh().AddBox(Transform({p.x, y + kHeight + 1.25f, p.y}, {1.2f, 0.12f, 0.7f}, yaw), Lit(shade * 1.1f)); // a capstone
        }
        if (i % 11 == 5 && !nearGate(mid, 30.0f)) tower(mid, 4.4f, 16.0f);
    }
    for (const glm::vec2 g : kGates) {
        const glm::vec2 out = glm::normalize(g - kCity), along(-out.y, out.x);
        const float y = Ground(g.x, g.y);
        const float yaw = std::atan2(-along.y, along.x);
        for (const float side : {-1.0f, 1.0f}) {
            tower(g + along * (side * (kGateHalf + 3.4f)), 3.6f, 14.0f);
            const glm::vec3 top(g.x + along.x * side * (kGateHalf + 0.9f) + out.x * (kThick * 0.5f + 0.1f), y + 9.6f, g.y + along.y * side * (kGateHalf + 0.9f) + out.y * (kThick * 0.5f + 0.1f));
            b.Mesh().AddBox(Transform(top - glm::vec3(0.0f, 2.4f, 0.0f), {1.5f, 4.8f, 0.06f}, yaw), Lit(kRoyalBlue));
            b.Mesh().AddBox(Transform(top - glm::vec3(0.0f, 1.8f, 0.0f), {0.6f, 0.6f, 0.07f}, yaw, 0.0f, kPi * 0.25f), Lit(kGold));
            const glm::vec3 lamp(g.x + along.x * side * (kGateHalf + 0.6f) - out.x * 2.0f, y + 3.4f, g.y + along.y * side * (kGateHalf + 0.6f) - out.y * 2.0f);
            b.Mesh().AddBox(lamp, {0.3f, 0.45f, 0.3f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
            b.WarmLight(lamp, 0.9f, 10.0f);
        }
        // Over the gate: the passage between the towers, and the portcullis drawn up into it.
        b.SolidBox({g.x, y + 10.0f, g.y}, {kGateHalf * 2.0f + 1.0f, 5.0f, kThick + 0.6f}, stone(), yaw);
        for (float t = -kGateHalf + 0.5f; t < kGateHalf; t += 0.7f) {
            b.Mesh().AddBox(Transform({g.x + along.x * t + out.x * 0.4f, y + 8.2f, g.y + along.y * t + out.y * 0.4f}, {0.09f, 1.8f, 0.09f}, yaw), Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
        }
        for (float t = -kGateHalf + 1.0f; t < kGateHalf; t += 2.0f) {
            const glm::vec2 p = g + along * t + out * (kThick * 0.5f);
            b.Mesh().AddBox(Transform({p.x, y + 13.1f, p.y}, {1.1f, 1.2f, 0.6f}, yaw), stone());
        }
    }
}

} // namespace mv::miravelle
