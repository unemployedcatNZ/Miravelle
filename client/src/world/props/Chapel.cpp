#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// The village chapel and its gravestones.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void PropBuilder::Chapel(const glm::vec3& g, float yaw)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), g), yaw, glm::vec3(0, 1, 0));
    auto box = [&](glm::vec3 c, glm::vec3 s, const glm::vec4& color, bool solid) {
        m_mb.AddBox(L * Transform(c, s), color);
        if (solid) m_collision.AddBox(Apply(L, c), s, yaw);
    };
    constexpr float w = 8.0f, d = 15.0f, H = 6.5f, T = 0.7f, floorY = 0.15f;
    const float hx = w * 0.5f - T * 0.5f, hz = d * 0.5f - T * 0.5f;

    box({0, floorY - 0.5f, 0}, {w + 0.6f, 1.0f, d + 0.6f}, StoneColor(0.1f), true);
    // Steps to the door.
    box({0, floorY - 0.15f, d * 0.5f + 0.8f}, {3.0f, 0.3f, 1.2f}, StoneColor(0.1f), true);

    auto stoneWall = [&](float from, float to, float fixed, bool alongZ) {
        const float len = to - from;
        const int n = std::max(1, static_cast<int>(std::round(len / 1.6f)));
        const float seg = len / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            const float mid = from + seg * (static_cast<float>(i) + 0.5f);
            const glm::vec3 c = alongZ ? glm::vec3(fixed, floorY + H * 0.5f, mid) : glm::vec3(mid, floorY + H * 0.5f, fixed);
            const glm::vec3 s = alongZ ? glm::vec3(T, H, seg * 1.01f) : glm::vec3(seg * 1.01f, H, T);
            box(c, s, StoneColor(0.15f), true);
            // Tall narrow windows along the sides.
            if (alongZ && i % 2 == 1) {
                box({c.x, floorY + 3.6f, c.z}, {T + 0.06f, 2.2f, 0.6f}, Lit(glm::vec3(0.03f, 0.03f, 0.05f)), false);
            }
        }
    };
    stoneWall(-hz, hz, -hx, true);
    stoneWall(-hz, hz, hx, true);
    stoneWall(-hx, hx, -hz, false);
    stoneWall(-hx, -1.0f, hz, false);
    stoneWall(1.0f, hx, hz, false);
    box({0, floorY + (3.0f + H) * 0.5f, hz}, {2.1f, H - 3.0f, T}, StoneColor(0.15f), false);
    // Round window over the door.
    m_mb.AddCylinder(L * Transform({0, floorY + H + 1.4f, hz + 0.1f}, {1.4f, T + 0.1f, 1.4f}, 0.0f, kPi * 0.5f), 12, Lit(glm::vec3(0.05f, 0.04f, 0.06f)));

    // Steep slate roof with a hole burned through one side.
    const float pitch = 0.85f;
    const float rise = (w * 0.5f) * std::tan(pitch);
    const float slant = (w * 0.5f) / std::cos(pitch) + 0.5f;
    for (float side : {-1.0f, 1.0f}) {
        const float roll = -side * pitch;
        if (side > 0.0f) {
            // Two pieces, leaving a gap.
            m_mb.AddBox(L * Transform({side * (w * 0.25f + 0.15f), floorY + H + rise * 0.5f, -d * 0.25f - 0.5f}, {slant, 0.25f, d * 0.5f - 0.6f}, 0, 0, roll), Lit(kSlate));
            m_mb.AddBox(L * Transform({side * (w * 0.25f + 0.15f), floorY + H + rise * 0.5f, d * 0.4f}, {slant, 0.25f, d * 0.2f + 0.6f}, 0, 0, roll), Lit(kSlate));
            for (float z = -0.2f; z < d * 0.25f; z += 0.9f) {
                Beam(Apply(L, {w * 0.5f, floorY + H, z}), Apply(L, {0.0f, floorY + H + rise, z}), 0.16f, WoodColor(0.9f));
            }
        } else {
            m_mb.AddBox(L * Transform({side * (w * 0.25f + 0.15f), floorY + H + rise * 0.5f, 0}, {slant, 0.25f, d + 0.8f}, 0, 0, roll), Lit(kSlate));
        }
    }
    for (float sz : {-1.0f, 1.0f}) {
        const float z = sz * (d * 0.5f - T * 0.5f);
        const glm::vec3 a = Apply(L, {-w * 0.5f, floorY + H, z});
        const glm::vec3 b = Apply(L, {w * 0.5f, floorY + H, z});
        const glm::vec3 c = Apply(L, {0.0f, floorY + H + rise, z});
        const glm::vec4 col = StoneColor(0.1f);
        m_mb.AddTriangle(a, b, c, col);
        m_mb.AddTriangle(a, c, b, col);
    }

    // Bell tower at the back.
    const glm::vec3 tower(0.0f, 0.0f, -d * 0.5f - 1.8f);
    box(tower + glm::vec3(0, floorY + 6.0f, 0), {3.6f, 12.0f, 3.6f}, StoneColor(0.1f), true);
    for (float sx : {-1.0f, 1.0f}) {
        for (float sz : {-1.0f, 1.0f}) {
            box(tower + glm::vec3(sx * 1.5f, floorY + 13.2f, sz * 1.5f), {0.6f, 2.4f, 0.6f}, StoneColor(0.1f), false);
        }
    }
    box(tower + glm::vec3(0, floorY + 14.5f, 0), {4.0f, 0.3f, 4.0f}, StoneColor(0.1f), false);
    m_mb.AddCone(L * Transform(tower + glm::vec3(0, floorY + 16.6f, 0), {4.6f, 4.0f, 4.6f}, kPi * 0.25f), 4, Lit(kSlate));
    m_mb.AddCone(L * Transform(tower + glm::vec3(0, floorY + 12.9f, 0), {1.1f, 1.2f, 1.1f}), 10, Lit(glm::vec3(0.22f, 0.16f, 0.07f))); // the bell

    // Pews inside, some overturned.
    for (int row = 0; row < 5; ++row) {
        for (float side : {-1.0f, 1.0f}) {
            const glm::vec3 c(side * 1.8f, floorY + 0.25f, -d * 0.5f + 3.0f + static_cast<float>(row) * 2.0f);
            if (Chance(0.3f)) {
                m_mb.AddBox(L * Transform(c + glm::vec3(0, -0.05f, 0.3f), {2.2f, 0.12f, 0.45f}, R(-0.3f, 0.3f), 1.4f), WoodColor(0.1f));
            } else {
                box(c, {2.2f, 0.5f, 0.45f}, WoodColor(0.1f), true);
            }
        }
    }
    box({0, floorY + 0.5f, -d * 0.5f + 1.3f}, {2.4f, 1.0f, 0.9f}, StoneColor(0.0f), true); // altar
}

void PropBuilder::Gravestone(const glm::vec3& base, float yaw)
{
    const glm::vec4 stone = StoneColor(0.0f);
    m_mb.AddBox(Transform(base + glm::vec3(0, 0.4f, 0), {0.6f, 1.0f, 0.15f}, yaw, R(-0.12f, 0.12f), R(-0.1f, 0.1f)), stone);
    m_mb.AddBox(Transform(base + glm::vec3(std::sin(yaw) * 0.9f, 0.05f, std::cos(yaw) * 0.9f), {0.8f, 0.2f, 1.6f}, yaw), Lit(glm::vec3(0.09f, 0.08f, 0.06f))); // grave mound
    m_collision.AddBox(base + glm::vec3(0, 0.4f, 0), {0.6f, 1.0f, 0.3f}, yaw);
}

} // namespace mv
