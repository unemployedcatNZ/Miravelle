#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Castle walls and round towers, whole or ruined.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void PropBuilder::Wall(glm::vec2 a, glm::vec2 b, float thickness, float height, glm::vec2 outward,
    const std::vector<Breach>& breaches, bool merlons, float soot)
{
    const glm::vec2 d = b - a;
    const float len = glm::length(d);
    const glm::vec2 dir = d / len;
    const int count = std::max(1, static_cast<int>(std::round(len / 2.4f)));
    const float seg = len / static_cast<float>(count);
    const float yaw = YawAlong(dir);

    for (int i = 0; i < count; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count);
        const glm::vec2 p = a + dir * (t * len);

        float h = height - R(0.0f, 0.35f);
        bool damaged = false;
        for (const Breach& br : breaches) {
            if (t >= br.t0 && t <= br.t1) {
                // Jagged, but taller near the edges of the breach.
                const float edge = std::min(t - br.t0, br.t1 - t) / std::max(0.001f, (br.t1 - br.t0) * 0.5f);
                h = glm::mix(height * 0.85f, R(br.minH, br.maxH), glm::smoothstep(0.0f, 0.5f, edge));
                damaged = true;
            }
        }

        if (h > 0.2f) {
            const float sootHere = soot + (damaged ? 0.35f : 0.0f);
            SolidBox(glm::vec3(p.x, (h - 1.0f) * 0.5f, p.y), glm::vec3(seg * 1.01f, h + 1.0f, thickness * R(0.97f, 1.03f)),
                StoneColor(sootHere), yaw);
            // Occasional protruding blocks give the masonry texture.
            if (h > 1.5f && Chance(0.35f)) {
                const float by = R(0.5f, h - 0.5f);
                const glm::vec2 bp = p + dir * R(-seg * 0.3f, seg * 0.3f) + outward * (thickness * 0.5f);
                m_mb.AddBox(glm::vec3(bp.x, by, bp.y), glm::vec3(R(0.6f, 1.2f), R(0.4f, 0.7f), 0.2f), StoneColor(sootHere), yaw);
            }
        }

        if (!damaged && h > 3.0f) {
            // Dressed stone: a sloping footing and courses along the outer face (no random numbers: the layout holds).
            const glm::vec3 dressed = glm::vec3(0.34f, 0.32f, 0.29f) * (1.0f - 0.6f * soot);
            const glm::vec2 face = p + outward * (thickness * 0.5f);
            m_mb.AddBox(glm::vec3(p.x, 0.35f, p.y) + glm::vec3(outward.x, 0.0f, outward.y) * 0.3f, glm::vec3(seg * 1.01f, 1.9f, thickness + 0.6f), Lit(dressed * 0.85f), yaw);
            for (float y = 2.0f; y < h - 0.8f; y += 2.0f) m_mb.AddBox(glm::vec3(face.x, y, face.y), glm::vec3(seg * 1.02f, 0.12f, 0.08f), Lit(dressed * 0.8f), yaw);
        }
        if (!damaged && merlons && i % 2 == 0 && Chance(0.8f)) {
            const glm::vec2 mp = p + outward * (thickness * 0.3f);
            m_mb.AddBox(glm::vec3(mp.x, h + 0.65f, mp.y), glm::vec3(seg * 0.6f, 1.3f, thickness * 0.4f), StoneColor(soot), yaw);
            const glm::vec2 slit = p + outward * (thickness * 0.5f + 0.01f);
            m_mb.AddBox(glm::vec3(slit.x, h + 0.65f, slit.y), glm::vec3(0.14f, 0.7f, 0.05f), Lit(glm::vec3(0.03f, 0.03f, 0.035f)), yaw);
            m_mb.AddBox(glm::vec3(mp.x, h + 1.36f, mp.y), glm::vec3(seg * 0.66f, 0.12f, thickness * 0.46f), Lit(glm::vec3(0.4f, 0.38f, 0.34f) * (1.0f - 0.6f * soot)), yaw);
        } else if (damaged && h > 0.5f && Chance(0.6f)) {
            Rock(glm::vec3(p.x + R(-0.6f, 0.6f), h + 0.2f, p.y + R(-0.6f, 0.6f)), R(0.4f, 0.9f), 0.4f);
        }
    }
}

void PropBuilder::Tower(glm::vec2 c, float radius, float height, float ruin, Roof roof, float soot)
{
    constexpr int kBlocks = 20;
    const float thickness = 1.8f;
    const float blockWidth = 2.0f * kPi * radius / static_cast<float>(kBlocks) * 1.12f;

    // Plinth (also the tower's solid footprint: towers have no way in)
    const float plinth = radius + 0.6f;
    m_mb.AddCylinder(Transform(glm::vec3(c.x, 0.5f, c.y), glm::vec3(plinth * 2.0f, 3.0f, plinth * 2.0f)), 20, StoneColor(soot));
    m_collision.AddCylinder(c, plinth, -1.0f, height);

    for (int i = 0; i < kBlocks; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(kBlocks);
        const glm::vec2 p = c + glm::vec2(std::cos(a), std::sin(a)) * (radius - thickness * 0.5f);
        const float yaw = std::atan2(-std::cos(a), -std::sin(a));

        // One side of a ruined tower stands taller than the other.
        const float standing = 0.5f + 0.5f * std::sin(a + 1.3f);
        float h = height * glm::mix(1.0f, 0.3f + 0.7f * standing, ruin) * R(1.0f - 0.25f * ruin, 1.0f) - R(0.0f, 0.3f);
        h = std::max(h, 1.5f);

        m_mb.AddBox(Transform(glm::vec3(p.x, (h - 1.0f) * 0.5f, p.y), glm::vec3(blockWidth, h + 1.0f, thickness), yaw),
            StoneColor(soot + ruin * 0.3f));

        if (ruin < 0.3f && i % 2 == 0 && Chance(0.85f)) {
            const glm::vec2 mp = c + glm::vec2(std::cos(a), std::sin(a)) * (radius - thickness * 0.25f);
            m_mb.AddBox(Transform(glm::vec3(mp.x, h + 0.7f, mp.y), glm::vec3(blockWidth * 0.6f, 1.4f, thickness * 0.5f), yaw), StoneColor(soot));
        }
    }

    if (ruin < 0.3f) {
        m_mb.AddCylinder(Transform(glm::vec3(c.x, height - 0.4f, c.y), glm::vec3(radius * 1.9f, 0.6f, radius * 1.9f)), 16, StoneColor(soot));
        parts::TowerStonework(*this, glm::vec3(c.x, 0.0f, c.y), radius, height, glm::vec3(0.36f, 0.34f, 0.31f) * (1.0f - 0.6f * soot));
    }

    if (roof == Roof::Slate) {
        parts::ConeRoof(*this, glm::vec3(c.x, height + 0.2f, c.y), radius * 1.2f, 8.0f, Lit(kSlate));
    } else if (roof == Roof::Burned) {
        const glm::vec3 peak(c.x, height + 7.0f, c.y);
        for (int i = 0; i < 8; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f + 0.2f;
            const glm::vec3 base(c.x + std::cos(a) * radius * 1.1f, height + 0.2f, c.y + std::sin(a) * radius * 1.1f);
            const float reach = Chance(0.5f) ? 1.0f : R(0.3f, 0.7f);
            Beam(base, glm::mix(base, peak, reach), 0.28f, WoodColor(1.0f));
        }
    }
}

} // namespace mv
