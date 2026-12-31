#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Rocks, rubble and what the sea leaves along a shore.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void PropBuilder::Rock(const glm::vec3& center, float size, float soot, bool solid)
{
    const glm::vec3 scale(size * R(0.7f, 1.3f), size * R(0.5f, 0.9f), size * R(0.7f, 1.3f));
    // Drawn in the order the old single call drew them (colour first, then the angles last to first), so the layout stays put.
    const glm::vec4 stone = StoneColor(soot);
    const float roll = R(-0.5f, 0.5f), pitch = R(-0.5f, 0.5f), turn = R(0, kPi);
    if (size < 0.6f) {
        m_mb.AddBox(Transform(center, scale, turn, pitch, roll), stone); // small rubble stays a simple chip
    } else {
        // A boulder: a chunky faceted body with a smaller stone or two leaning on it, and moss over the top of
        // big clean ones. Shaped by its own numbers, so the area is laid out as before.
        std::mt19937 own(static_cast<unsigned>(std::abs(center.x * 211.0f + center.z * 97.0f + center.y * 13.0f)));
        auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
        m_mb.AddSphere(Transform(center, scale * glm::vec3(1.05f, 1.0f, 1.05f), turn, pitch * 0.4f, roll * 0.4f), 4, 7, stone);
        const int extra = 1 + static_cast<int>(D(0.0f, 1.99f));
        for (int i = 0; i < extra; ++i) {
            const float a = D(0.0f, 2.0f * kPi);
            const glm::vec3 at = center + glm::vec3(std::cos(a) * scale.x * 0.45f, -scale.y * 0.2f, std::sin(a) * scale.z * 0.45f);
            m_mb.AddSphere(Transform(at, scale * D(0.4f, 0.6f), D(0.0f, kPi), D(-0.4f, 0.4f), D(-0.4f, 0.4f)), 3, 6, Lit(glm::vec3(stone) * D(0.85f, 1.1f)));
        }
        if (soot < 0.05f && size > 0.9f && D(0.0f, 1.0f) < 0.7f) {
            const glm::vec3 moss = glm::vec3(0.09f, 0.16f, 0.05f) * D(0.85f, 1.2f);
            m_mb.AddSmoothSphere(Transform(center + glm::vec3(D(-0.1f, 0.1f) * scale.x, scale.y * 0.32f, D(-0.1f, 0.1f) * scale.z),
                                     glm::vec3(scale.x * 0.85f, scale.y * 0.4f, scale.z * 0.85f), turn), 4, 8, Lit(moss));
        }
    }
    if (solid) {
        m_collision.AddCylinder({center.x, center.z}, std::min(scale.x, scale.z) * 0.5f, center.y - scale.y, center.y + scale.y * 0.45f);
    }
}

void PropBuilder::Shore(glm::vec2 min, glm::vec2 max, int tries, const std::function<float(float, float)>& coast)
{
    for (int i = 0; i < tries; ++i) {
        const glm::vec2 p{R(min.x, max.x), R(min.y, max.y)};
        const float pick = R(0.0f, 1.0f), size = R(0.0f, 1.0f), turn = R(0.0f, 2.0f * kPi);
        const float e = coast(p.x, p.y);
        if (e > -3.0f || e < -30.0f) continue;
        const float ground = tutorial::TerrainHeight(p.x, p.y), above = ground - tutorial::kSeaLevel;
        if (above < -1.0f || above > 3.0f) continue;
        if (pick < 0.16f) {
            // A boulder with a few smaller ones fallen about it.
            const float big = 0.7f + size * size * 2.0f;
            Rock({p.x, ground + big * 0.1f, p.y}, big, 0.0f, big > 1.2f);
            for (int k = 0; k < 3; ++k) {
                const glm::vec2 q = p + glm::vec2(std::cos(turn + static_cast<float>(k) * 1.9f), std::sin(turn + static_cast<float>(k) * 1.9f)) * (big + R(0.2f, 1.2f));
                Rock({q.x, tutorial::TerrainHeight(q.x, q.y) + 0.05f, q.y}, R(0.2f, 0.65f));
            }
        } else if (pick < 0.24f && above > 0.15f && above < 1.4f) {
            // Driftwood, bleached pale.
            const glm::vec4 bleached(glm::vec3(0.36f, 0.33f, 0.29f) * R(0.85f, 1.1f), 1.0f);
            const glm::vec2 dir(std::cos(turn), std::sin(turn));
            const float half = 0.6f + size * 1.3f, thick = R(0.07f, 0.16f);
            const auto on = [&](glm::vec2 q, float up) { return glm::vec3(q.x, tutorial::TerrainHeight(q.x, q.y) + up, q.y); };
            Log(on(p - dir * half, thick * 0.6f), on(p + dir * half, thick * 0.9f), thick, bleached);
            Log(on(p + dir * half * 0.3f, thick), on(p + dir * half * 0.3f + glm::vec2(-dir.y, dir.x) * 0.6f, 0.35f + thick), thick * 0.5f, bleached, 5);
        } else if (pick > 0.35f && above > 1.0f) {
            GrassTuft({p.x, ground, p.y});
        }
    }
}

void PropBuilder::RubblePile(const glm::vec3& center, float radius, int count, float soot)
{
    // Bigger stones at the bottom, mound shape. Rubble is walkable (no collision).
    for (int i = 0; i < count; ++i) {
        const float a = R(0, 2.0f * kPi);
        const float d = std::sqrt(R(0.0f, 1.0f)) * radius;
        const float mound = (1.0f - d / radius) * radius * 0.35f;
        const float size = R(0.3f, 1.3f) * (1.0f - 0.4f * d / radius);
        Rock(center + glm::vec3(std::cos(a) * d, R(0.0f, mound), std::sin(a) * d), size, soot);
    }
}

void PropBuilder::ScorchMark(float x, float z, float radius)
{
    const float y = m_collision.TerrainHeight(x, z) + 0.04f;
    // Two overlapping rings: a faint outer smudge and a darker centre.
    m_mb.AddDisc(glm::vec3(x, y, z), radius, 14, Lit(glm::vec3(0.10f, 0.088f, 0.075f)));
    m_mb.AddDisc(glm::vec3(x + R(-0.3f, 0.3f), y + 0.01f, z + R(-0.3f, 0.3f)), radius * 0.55f, 12, Lit(glm::vec3(0.07f, 0.062f, 0.055f)));
}

} // namespace mv
