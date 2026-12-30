#include "PropBuilder.h"

#include "miravelle/shared/world/TutorialTerrain.h"
#include "BuildingParts.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace mv {

namespace {

constexpr float kPi = glm::pi<float>();

// Palette (linear colour). Alpha 1 = lit surface, alpha 0 = self-glowing.
const glm::vec3 kStone{0.30f, 0.29f, 0.27f};
const glm::vec3 kSoot{0.055f, 0.05f, 0.045f};
const glm::vec3 kWood{0.24f, 0.15f, 0.08f};
const glm::vec3 kDarkWood{0.10f, 0.065f, 0.04f};
const glm::vec3 kCharredWood{0.05f, 0.042f, 0.036f};
const glm::vec3 kCanvas{0.42f, 0.37f, 0.27f};
const glm::vec3 kSlate{0.11f, 0.11f, 0.13f};
const glm::vec3 kBanner{0.33f, 0.03f, 0.03f};
const glm::vec3 kGold{0.42f, 0.30f, 0.08f};
const glm::vec3 kIron{0.12f, 0.12f, 0.13f};
const glm::vec3 kPlaster{0.42f, 0.39f, 0.33f};
const glm::vec3 kThatch{0.30f, 0.23f, 0.11f};
const glm::vec3 kStraw{0.38f, 0.30f, 0.12f};

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }

glm::vec3 Apply(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }

// Yaw that turns local +X to point along `dir` (XZ), matching mv::Transform.
float YawAlong(glm::vec2 dir) { return std::atan2(-dir.y, dir.x); }

} // namespace

PropBuilder::PropBuilder(SceneLighting& lighting, std::vector<FireLight>& fires, CollisionWorld& collision, unsigned seed)
    : m_lighting(lighting), m_fires(fires), m_collision(collision), m_rng(seed)
{
}

// =============================================================================================
// Randomness, colour and basic pieces
// =============================================================================================

float PropBuilder::R(float a, float b)
{
    if (b < a) std::swap(a, b);
    if (b - a < 1e-6f) return a;
    return std::uniform_real_distribution<float>(a, b)(m_rng);
}

glm::vec4 PropBuilder::StoneColor(float soot)
{
    glm::vec3 c = kStone * R(0.7f, 1.15f);
    c.r *= R(0.97f, 1.04f);
    c.b *= R(0.96f, 1.03f);
    // Scattered fire-blackened blocks everywhere, heavier where `soot` is high.
    const float s = std::clamp(soot * R(0.3f, 1.2f) + (Chance(0.12f) ? 0.5f : 0.0f), 0.0f, 0.9f);
    return Lit(glm::mix(c, kSoot, s));
}

glm::vec4 PropBuilder::WoodColor(float charred)
{
    return Lit(glm::mix(kWood * R(0.8f, 1.2f), kCharredWood, std::clamp(charred, 0.0f, 1.0f)));
}

glm::mat4 PropBuilder::Between(const glm::vec3& a, const glm::vec3& b, float sx, float sz)
{
    glm::vec3 y = b - a;
    const float len = glm::length(y);
    y /= len;
    const glm::vec3 ref = std::abs(y.y) < 0.95f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    const glm::vec3 x = glm::normalize(glm::cross(ref, y));
    const glm::vec3 z = glm::cross(x, y);
    glm::mat4 m(1.0f);
    m[0] = glm::vec4(x * sx, 0.0f);
    m[1] = glm::vec4(y * len, 0.0f);
    m[2] = glm::vec4(z * sz, 0.0f);
    m[3] = glm::vec4((a + b) * 0.5f, 1.0f);
    return m;
}

void PropBuilder::Beam(const glm::vec3& a, const glm::vec3& b, float width, const glm::vec4& color)
{
    m_mb.AddBox(Between(a, b, width, width), color);
}

void PropBuilder::Log(const glm::vec3& a, const glm::vec3& b, float radius, const glm::vec4& color, int segments)
{
    m_mb.AddCylinder(Between(a, b, radius * 2.0f, radius * 2.0f), segments, color);
}

void PropBuilder::SolidBox(const glm::vec3& center, const glm::vec3& size, const glm::vec4& color, float yaw)
{
    m_mb.AddBox(center, size, color, yaw);
    m_collision.AddBox(center, size, yaw);
}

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

// =============================================================================================
// Fortifications
// =============================================================================================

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

// =============================================================================================
// Fire
// =============================================================================================

void PropBuilder::Fire(const glm::vec3& base, float scale, float lightRadius)
{
    for (int i = 0; i < 4; ++i) {
        const float a = R(0, kPi);
        const glm::vec3 d(std::cos(a) * 0.9f * scale, 0.0f, std::sin(a) * 0.9f * scale);
        Log(base - d + glm::vec3(0, 0.12f * scale, 0), base + d + glm::vec3(0, R(0.1f, 0.4f) * scale, 0), 0.13f * scale, WoodColor(1.0f));
    }
    for (int i = 0; i < 8; ++i) {
        const float h = R(0.4f, 1.6f) * scale;
        const glm::vec3 p = base + glm::vec3(R(-0.45f, 0.45f) * scale, h * 0.5f + 0.1f * scale, R(-0.45f, 0.45f) * scale);
        const float w = R(0.25f, 0.5f) * scale * (1.2f - h / (1.8f * scale));
        m_mb.AddTaper(Transform(p, glm::vec3(w * 1.35f, h, w * 1.35f), R(0, kPi), R(-0.2f, 0.2f), R(-0.2f, 0.2f)), 7, 0.025f,
            Glow(glm::vec3(1.65f, 0.34f, 0.038f) * R(0.8f, 1.2f)));
    }
    for (int i = 0; i < 4; ++i) {
        const float h = R(0.3f, 0.8f) * scale;
        const glm::vec3 p = base + glm::vec3(R(-0.2f, 0.2f) * scale, h * 0.5f + 0.1f * scale, R(-0.2f, 0.2f) * scale);
        m_mb.AddCone(Transform(p, glm::vec3(0.36f * scale, h, 0.36f * scale), R(0, kPi)), 7, Glow({3.6f, 1.35f, 0.28f}));
    }
    for (int i = 0; i < 14; ++i) {
        const float a = R(0, 2.0f * kPi);
        const float d = R(0.3f, 1.6f) * scale;
        const float s = R(0.06f, 0.16f) * scale;
        m_mb.AddBox(Transform(base + glm::vec3(std::cos(a) * d, s * 0.4f, std::sin(a) * d), glm::vec3(s), R(0, kPi)), Glow(glm::vec3(2.2f, 0.45f, 0.06f)));
    }

    const glm::vec3 color = glm::vec3(4.0f, 1.6f, 0.45f) * scale;
    m_lighting.pointLights.push_back(PointLight{base + glm::vec3(0, 1.3f * scale, 0), color, lightRadius});
    m_fires.push_back(FireLight{m_lighting.pointLights.size() - 1, color, R(0.0f, 100.0f)});
}

// =============================================================================================
// Props
// =============================================================================================

void PropBuilder::Barrel(const glm::vec3& base, bool toppled, float charred)
{
    const glm::vec4 wood = WoodColor(charred);
    if (toppled) {
        m_mb.AddCylinder(Transform(base + glm::vec3(0, 0.45f, 0), glm::vec3(0.9f, 1.2f, 0.9f), R(0, kPi), 0.0f, kPi * 0.5f), 10, wood);
        m_collision.AddCylinder({base.x, base.z}, 0.55f, base.y, base.y + 0.9f);
    } else {
        m_mb.AddCylinder(Transform(base + glm::vec3(0, 0.6f, 0), glm::vec3(0.9f, 1.2f, 0.9f)), 14, wood);
        m_mb.AddCylinder(Transform(base + glm::vec3(0, 0.6f, 0), glm::vec3(0.98f, 0.55f, 0.98f)), 14, wood); // the belly
        for (const float y : {0.12f, 0.42f, 0.78f, 1.1f}) {
            m_mb.AddCylinder(Transform(base + glm::vec3(0, y, 0), glm::vec3(y > 0.3f && y < 0.9f ? 1.02f : 0.94f, 0.07f, y > 0.3f && y < 0.9f ? 1.02f : 0.94f)), 14, Lit(kIron));
        }
        // Staves, and the lid with its boards.
        for (int i = 0; i < 10; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 10.0f;
            m_mb.AddBox(Transform(base + glm::vec3(std::cos(a) * 0.475f, 0.6f, std::sin(a) * 0.475f), {0.02f, 1.1f, 0.02f}, -a), Lit(glm::vec3(wood) * 0.6f));
        }
        m_mb.AddCylinder(Transform(base + glm::vec3(0, 1.19f, 0), glm::vec3(0.84f, 0.03f, 0.84f)), 14, Lit(glm::vec3(wood) * 1.15f));
        m_mb.AddBox(base + glm::vec3(0, 1.215f, 0), {0.8f, 0.02f, 0.02f}, Lit(glm::vec3(wood) * 0.6f));
        m_collision.AddCylinder({base.x, base.z}, 0.45f, base.y, base.y + 1.2f);
    }
}

void PropBuilder::Crate(const glm::vec3& base, float size, float charred)
{
    const float yaw = R(-0.4f, 0.4f); // the angle before the colour, as the old single call drew them
    const glm::vec4 wood = WoodColor(charred);
    SolidBox(base + glm::vec3(0, size * 0.5f, 0), glm::vec3(size), wood, yaw);
    // A frame of darker battens round its edges and a brace across each side.
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, size * 0.5f, 0)), yaw, glm::vec3(0, 1, 0));
    const glm::vec4 batten = Lit(glm::vec3(wood) * 0.65f);
    const float h = size * 0.5f + 0.015f, t = size * 0.12f;
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            m_mb.AddBox(L * Transform({sx * (h - t * 0.5f), 0.0f, sz * (h - t * 0.5f)}, {t, size + 0.03f, t}), batten);
        }
        for (const float sy : {-1.0f, 1.0f}) {
            m_mb.AddBox(L * Transform({0.0f, sy * (h - t * 0.5f), sx * h}, {size, t, 0.03f}), batten);
            m_mb.AddBox(L * Transform({sx * h, sy * (h - t * 0.5f), 0.0f}, {0.03f, t, size}), batten);
        }
        m_mb.AddBox(L * Transform({0.0f, 0.0f, sx * h}, {t * 0.8f, size * 1.3f, 0.03f}, 0.0f, 0.0f, 0.785f), batten);
        m_mb.AddBox(L * Transform({sx * h, 0.0f, 0.0f}, {0.03f, size * 1.3f, t * 0.8f}, 0.0f, 0.785f), batten);
    }
}

void PropBuilder::Cart(const glm::vec3& pos, float yaw, float charred, bool missingWheel)
{
    const glm::mat4 base = glm::rotate(glm::translate(glm::mat4(1.0f), pos), yaw, glm::vec3(0, 1, 0));
    auto box = [&](glm::vec3 p, glm::vec3 s, float tilt = 0.0f) {
        m_mb.AddBox(base * Transform(p, s, 0.0f, tilt), WoodColor(charred + R(-0.1f, 0.1f)));
    };
    const float sink = missingWheel ? -0.35f : 0.0f;
    box({0, 0.95f + sink, 0}, {2.0f, 0.18f, 3.6f}, missingWheel ? 0.12f : 0.0f);
    box({-0.95f, 1.3f + sink, 0}, {0.1f, 0.6f, 3.6f});
    box({0.95f, 1.3f + sink, 0}, {0.1f, 0.6f, 3.6f});
    box({0, 1.3f + sink, -1.75f}, {2.0f, 0.6f, 0.1f});
    box({-0.4f, 0.75f, 2.8f}, {0.12f, 0.12f, 2.6f}, 0.15f); // shafts
    box({0.4f, 0.75f, 2.8f}, {0.12f, 0.12f, 2.6f}, 0.15f);
    for (int side = -1; side <= 1; side += 2) {
        if (missingWheel && side == 1) {
            continue;
        }
        const glm::mat4 wheel = base * Transform({1.15f * static_cast<float>(side), 0.65f, -0.3f}, glm::vec3(1.0f), 0, 0, kPi * 0.5f);
        // An iron-shod rim, spokes and a hub, instead of a solid disc.
        const glm::vec4 wheelWood = WoodColor(charred); // one colour draw per wheel, as before, so the layout stays put
        m_mb.AddCylinder(wheel * Transform({0, 0, 0}, {1.3f, 0.14f, 1.3f}), 16, Lit(kIron));
        m_mb.AddCylinder(wheel * Transform({0, 0, 0}, {1.12f, 0.16f, 1.12f}), 16, wheelWood);
        m_mb.AddCylinder(wheel * Transform({0, 0, 0}, {0.9f, 0.18f, 0.9f}), 16, Lit(glm::vec3(0.03f, 0.025f, 0.02f)));
        for (int k = 0; k < 8; ++k) {
            m_mb.AddBox(wheel * Transform({0, 0, 0}, {0.08f, 0.1f, 0.92f}, kPi * static_cast<float>(k) / 8.0f), wheelWood);
        }
        m_mb.AddCylinder(wheel * Transform({0, 0, 0}, {0.26f, 0.3f, 0.26f}), 10, Lit(kIron));
    }
    if (missingWheel) {
        m_mb.AddCylinder(Transform(Apply(base, {2.2f, 0.07f, -1.6f}), glm::vec3(1.3f, 0.14f, 1.3f), R(0, kPi)), 12, WoodColor(charred));
    }
    m_collision.AddBox(pos + glm::vec3(0, 0.9f, 0), glm::vec3(2.4f, 1.8f, 3.8f), yaw);
}

void PropBuilder::Tent(const glm::vec3& base, bool collapsed, float charred)
{
    const glm::vec4 canvas = Lit(glm::mix(kCanvas * R(0.85f, 1.1f), kSoot, charred));
    if (collapsed) {
        m_mb.AddCone(Transform(base + glm::vec3(0, 0.45f, 0), glm::vec3(4.8f, 0.9f, 4.8f), R(0, kPi), R(-0.12f, 0.12f), R(-0.12f, 0.12f)), 6, canvas);
        Beam(base + glm::vec3(0, 0.1f, 0), base + glm::vec3(R(1.5f, 2.5f), 0.4f, R(-1.0f, 1.0f)), 0.12f, WoodColor(charred));
    } else {
        m_mb.AddCone(Transform(base + glm::vec3(0, 1.5f, 0), glm::vec3(4.2f, 3.0f, 4.2f), R(0, kPi)), 6, canvas);
        Beam(base, base + glm::vec3(0, 3.4f, 0), 0.12f, WoodColor(0.2f));
        m_collision.AddCylinder({base.x, base.z}, 1.5f, base.y, base.y + 3.0f);
    }
}

void PropBuilder::Stake(const glm::vec3& base, const glm::vec3& lean, float length, float charred)
{
    const glm::vec3 dir = glm::normalize(glm::vec3(0, 1, 0) + lean);
    const glm::vec3 top = base + dir * length;
    Log(base - dir * 0.5f, top, 0.14f, WoodColor(charred), 6);
    m_mb.AddCone(Between(top, top + dir * 0.55f, 0.28f, 0.28f), 6, WoodColor(charred));
    m_collision.AddCylinder({base.x + dir.x * 0.4f, base.z + dir.z * 0.4f}, 0.22f, base.y, base.y + 1.6f);
}

void PropBuilder::Arrow(const glm::vec3& tip, const glm::vec3& dir)
{
    const glm::vec3 n = glm::normalize(dir);
    const glm::vec3 tail = tip - n * 0.85f;
    Beam(tip, tail, 0.03f, Lit(glm::vec3(0.30f, 0.22f, 0.13f)));
    Beam(tail, tail + n * 0.15f, 0.09f, Lit(glm::vec3(0.35f, 0.33f, 0.30f)));
}

void PropBuilder::Ladder(const glm::vec3& bottom, const glm::vec3& top, float width, float charred)
{
    const glm::vec3 up = glm::normalize(top - bottom);
    const glm::vec3 side = glm::normalize(glm::cross(up, glm::vec3(0.001f, 1.0f, 0.001f)));
    const glm::vec3 offset = side * (width * 0.5f);
    const glm::vec4 wood = WoodColor(charred);
    Beam(bottom - offset, top - offset, 0.12f, wood);
    Beam(bottom + offset, top + offset, 0.12f, wood);
    const float len = glm::length(top - bottom);
    for (float d = 0.5f; d < len - 0.2f; d += 0.45f) {
        if (Chance(0.12f)) {
            continue; // broken rung
        }
        const glm::vec3 p = bottom + up * d;
        Beam(p - offset, p + offset, 0.07f, wood);
    }
}

void PropBuilder::Banner(const glm::vec3& top, float length, float yaw, float burned)
{
    const glm::vec3 color = glm::mix(kBanner * R(0.85f, 1.1f), kSoot, burned);
    m_mb.AddBox(Transform(top - glm::vec3(0, length * 0.5f, 0), glm::vec3(1.5f, length, 0.06f), yaw, 0.0f, R(-0.05f, 0.05f)), Lit(color));
    if (length > 2.5f) {
        m_mb.AddBox(Transform(top - glm::vec3(0, 1.4f, 0), glm::vec3(0.55f, 0.55f, 0.08f), yaw, 0.0f, kPi * 0.25f), Lit(glm::mix(kGold, kSoot, burned)));
    }
    m_mb.AddBox(Transform(top + glm::vec3(0, 0.05f, 0), glm::vec3(1.8f, 0.1f, 0.1f), yaw), WoodColor(0.3f));
}

void PropBuilder::Shield(const glm::vec3& pos)
{
    m_mb.AddCylinder(Transform(pos + glm::vec3(0, 0.1f, 0), glm::vec3(0.9f, 0.08f, 0.9f), R(0, kPi), R(-0.3f, 0.3f), R(-0.3f, 0.3f)), 10,
        Chance(0.5f) ? WoodColor(0.2f) : Lit(kBanner * 0.8f));
}

void PropBuilder::Spear(const glm::vec3& groundPos)
{
    const glm::vec3 top = groundPos + glm::vec3(R(-0.8f, 0.8f), R(1.6f, 2.2f), R(-0.8f, 0.8f));
    Beam(groundPos - glm::vec3(0, 0.3f, 0), top, 0.05f, WoodColor(0.1f));
    m_mb.AddCone(Between(top, top + glm::normalize(top - groundPos) * 0.35f, 0.12f, 0.06f), 4, Lit(kIron));
}

// =============================================================================================
// Village
// =============================================================================================

namespace {

struct BuildingStyle {
    float wallHeight = 2.8f;
    float wallThickness = 0.3f;
    float roofPitch = 0.7f; // radians
    float doorWidth = 1.3f;
    float doorHeight = 2.1f;
    glm::vec3 wallColor = kPlaster;
    glm::vec3 roofColor = kThatch;
    bool timberFrame = true;
    bool stone = false;
};

} // namespace

void PropBuilder::House(const glm::vec3& g, float yaw, float w, float d, HouseState state)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), g), yaw, glm::vec3(0, 1, 0));
    BuildingStyle style;
    const bool thatched = Chance(0.5f);
    style.roofColor = thatched ? kThatch * R(0.85f, 1.1f) : glm::vec3(0.16f, 0.10f, 0.07f) * R(0.85f, 1.15f);
    // The finer detail of a standing house draws from its own numbers, so the rest of the area is laid out as before.
    std::mt19937 deco(static_cast<unsigned>(std::abs(g.x * 173.0f + g.z * 37.0f)) * 2246822519u + 1u);
    auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(deco); };
    static const glm::vec3 kShutters[] = {{0.10f, 0.22f, 0.14f}, {0.32f, 0.08f, 0.06f}, {0.10f, 0.16f, 0.30f}, {0.25f, 0.17f, 0.08f}};
    auto dframe = [&]() { return Lit(kDarkWood * D(0.85f, 1.15f)); };
    const glm::vec4 shutter = Lit(kShutters[static_cast<int>(D(0.0f, 3.99f))] * D(0.85f, 1.1f));

    const float burn = state == HouseState::Intact ? 0.0f : (state == HouseState::Burned ? 0.6f : 0.75f);
    const float H = style.wallHeight;
    const float T = style.wallThickness;
    const float floorY = 0.1f;

    // Local helpers: boxes in house space, optionally solid.
    auto box = [&](glm::vec3 c, glm::vec3 s, const glm::vec4& color, bool solid) {
        m_mb.AddBox(L * Transform(c, s), color);
        if (solid) m_collision.AddBox(Apply(L, c), s, yaw);
    };
    auto plaster = [&]() { return Lit(glm::mix(style.wallColor * R(0.9f, 1.08f), kSoot, burn * R(0.5f, 1.0f))); };
    auto frame = [&]() { return Lit(glm::mix(kDarkWood * R(0.85f, 1.15f), kCharredWood, burn)); };

    // How tall each wall section still stands.
    auto sectionHeight = [&]() {
        switch (state) {
        case HouseState::Intact: return H;
        case HouseState::Burned: return Chance(0.4f) ? H : H * R(0.45f, 0.95f);
        case HouseState::Collapsed: return R(0.3f, 1.4f);
        }
        return H;
    };

    // Stone foundation (also the floor you walk on).
    box({0, floorY - 0.5f, 0}, {w + 0.4f, 1.0f, d + 0.4f}, StoneColor(burn * 0.5f), true);

    // A straight wall from x0..x1 along local X at local z (or along Z when alongZ).
    auto wallRun = [&](float from, float to, float fixed, bool alongZ, bool windows) {
        const float len = to - from;
        const int n = std::max(1, static_cast<int>(std::round(len / 1.4f)));
        const float seg = len / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            const float mid = from + seg * (static_cast<float>(i) + 0.5f);
            const float h = sectionHeight();
            const glm::vec3 c = alongZ ? glm::vec3(fixed, floorY + h * 0.5f, mid) : glm::vec3(mid, floorY + h * 0.5f, fixed);
            const glm::vec3 s = alongZ ? glm::vec3(T, h, seg * 1.01f) : glm::vec3(seg * 1.01f, h, T);
            box(c, s, plaster(), true);
            if (windows && h >= H * 0.95f && i == n / 2) {
                // A dark window with a wooden frame, on both faces.
                const glm::vec3 win = alongZ ? glm::vec3(T + 0.04f, 0.8f, 0.8f) : glm::vec3(0.8f, 0.8f, T + 0.04f);
                box({c.x, floorY + 1.55f, c.z}, win, Lit(glm::vec3(0.02f, 0.02f, 0.025f)), false);
                const glm::vec3 sill = alongZ ? glm::vec3(T + 0.12f, 0.1f, 1.0f) : glm::vec3(1.0f, 0.1f, T + 0.12f);
                box({c.x, floorY + 1.1f, c.z}, sill, frame(), false);
                if (state == HouseState::Intact) {
                    // On the outside: a frame and crossed mullions, shutters either side and now and then flowers.
                    const glm::vec3 out = alongZ ? glm::vec3(fixed > 0.0f ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, fixed > 0.0f ? 1.0f : -1.0f);
                    const glm::vec3 along = alongZ ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
                    const glm::vec3 o = glm::vec3(c.x, floorY + 1.55f, c.z) + out * (T * 0.5f + 0.05f);
                    auto part = [&](const glm::vec3& at, float a, float h, float depth, const glm::vec4& col) {
                        const glm::vec3 s = alongZ ? glm::vec3(depth, h, a) : glm::vec3(a, h, depth);
                        box(at, s, col, false);
                    };
                    const glm::vec4 fr = dframe();
                    part(o + glm::vec3(0, 0.45f, 0), 1.0f, 0.1f, 0.1f, fr);
                    for (const float s : {-1.0f, 1.0f}) part(o + along * (s * 0.45f), 0.1f, 0.9f, 0.1f, fr);
                    part(o, 0.05f, 0.8f, 0.06f, fr);
                    part(o + glm::vec3(0, 0.08f, 0), 0.8f, 0.05f, 0.06f, fr);
                    for (const float s : {-1.0f, 1.0f}) {
                        part(o + along * (s * 0.72f) + out * 0.02f, 0.42f, 0.86f, 0.05f, shutter);
                        for (const float by : {-0.25f, 0.25f}) part(o + along * (s * 0.72f) + glm::vec3(0, by, 0) + out * 0.05f, 0.38f, 0.07f, 0.04f, Lit(glm::vec3(shutter) * 0.7f));
                    }
                    if (D(0.0f, 1.0f) < 0.45f) {
                        part(o + glm::vec3(0, -0.5f, 0) + out * 0.14f, 0.95f, 0.18f, 0.2f, Lit(glm::vec3(0.22f, 0.12f, 0.06f)));
                        static const glm::vec3 kBloom[] = {{0.7f, 0.12f, 0.12f}, {0.75f, 0.6f, 0.1f}, {0.6f, 0.25f, 0.6f}, {0.8f, 0.75f, 0.7f}};
                        const glm::vec3 bloom = kBloom[static_cast<int>(D(0.0f, 3.99f))];
                        for (int k = 0; k < 4; ++k) {
                            const glm::vec3 at = o + glm::vec3(0, -0.36f, 0) + out * 0.16f + along * (-0.33f + 0.22f * static_cast<float>(k));
                            part(at, 0.2f, 0.15f, 0.16f, Lit(glm::vec3(0.12f, 0.28f, 0.08f)));
                            part(at + glm::vec3(0, 0.1f, 0) + out * 0.02f, 0.1f, 0.1f, 0.1f, Lit(bloom * D(0.85f, 1.15f)));
                        }
                    }
                }
            }
        }
    };

    const float hx = w * 0.5f - T * 0.5f;
    const float hz = d * 0.5f - T * 0.5f;
    wallRun(-hz, hz, -hx, true, true);   // left
    wallRun(-hz, hz, hx, true, true);    // right
    wallRun(-hx, hx, -hz, false, true);  // back
    const float door = style.doorWidth * 0.5f;
    wallRun(-hx, -door, hz, false, false); // front, either side of the door
    wallRun(door, hx, hz, false, false);
    if (state != HouseState::Collapsed) {
        box({0, floorY + (style.doorHeight + H) * 0.5f, hz}, {style.doorWidth + 0.1f, H - style.doorHeight, T}, plaster(), false);
        box({0, floorY + style.doorHeight + 0.06f, hz}, {style.doorWidth + 0.3f, 0.14f, T + 0.08f}, frame(), false);
    }

    // Timber frame: corner posts and a top beam.
    if (state != HouseState::Collapsed) {
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                box({sx * (w * 0.5f - 0.05f), floorY + H * 0.5f, sz * (d * 0.5f - 0.05f)}, {0.26f, H, 0.26f}, frame(), false);
            }
        }
    }
    if (state == HouseState::Intact) {
        for (float sz : {-1.0f, 1.0f}) {
            box({0, floorY + H, sz * (d * 0.5f - 0.05f)}, {w + 0.1f, 0.22f, 0.26f}, frame(), false);
        }
        for (float sx : {-1.0f, 1.0f}) {
            box({sx * (w * 0.5f - 0.05f), floorY + H, 0}, {0.26f, 0.22f, d + 0.1f}, frame(), false);
        }
        // Door, hanging half open.
        m_mb.AddBox(L * Transform({door - 0.05f + 0.5f, floorY + style.doorHeight * 0.5f, hz + 0.55f}, {1.1f, style.doorHeight - 0.05f, 0.08f}, -1.1f),
            frame());
    }

    // Roof
    const float rise = (w * 0.5f) * std::tan(style.roofPitch);
    const float roofBase = floorY + H;
    const float slant = (w * 0.5f) / std::cos(style.roofPitch) + 0.45f;
    const glm::vec4 roofColor = Lit(glm::mix(style.roofColor, kSoot, burn));
    if (state == HouseState::Intact) {
        for (float side : {-1.0f, 1.0f}) {
            const float roll = -side * style.roofPitch;
            const glm::vec3 c(side * (w * 0.25f + 0.1f), roofBase + rise * 0.5f + 0.05f, 0.0f);
            m_mb.AddBox(L * Transform(c, {slant, 0.22f, d + 0.7f}, 0.0f, 0.0f, roll), Lit(style.roofColor * 0.55f)); // the underlay
        }
        {
            // Laid in courses over it (thick bundles of thatch, or wooden shingles), its ridge along the house's depth.
            parts::Frame f(*this, Apply(L, {0.0f, 0.0f, 0.0f}), yaw + glm::half_pi<float>());
            std::mt19937 courses = deco;
            parts::Trim t{f, courses};
            const glm::vec4 board = thatched ? Lit(style.roofColor * 0.8f) : dframe();
            t.TiledRoof(d * 0.5f + 0.3f, w * 0.5f, roofBase + 0.12f, roofBase + rise + 0.2f, style.roofColor, Lit(glm::vec3(0)), board, 0.4f, false);
            if (thatched) {
                // A thick rolled ridge and full rounded eaves.
                Log(Apply(L, {0.0f, roofBase + rise + 0.28f, -d * 0.5f - 0.6f}), Apply(L, {0.0f, roofBase + rise + 0.28f, d * 0.5f + 0.6f}), 0.28f, Lit(style.roofColor * 0.85f), 8);
                for (const float side : {-1.0f, 1.0f}) {
                    Log(Apply(L, {side * (w * 0.5f + 0.32f), roofBase - 0.15f, -d * 0.5f - 0.6f}), Apply(L, {side * (w * 0.5f + 0.32f), roofBase - 0.15f, d * 0.5f + 0.6f}), 0.16f, Lit(style.roofColor * 0.92f), 7);
                }
            }
        }
        // Gable ends (triangles, both faces).
        for (float sz : {-1.0f, 1.0f}) {
            const float z = sz * (d * 0.5f - 0.05f);
            const glm::vec3 a = Apply(L, {-w * 0.5f, roofBase, z});
            const glm::vec3 b = Apply(L, {w * 0.5f, roofBase, z});
            const glm::vec3 c = Apply(L, {0.0f, roofBase + rise, z});
            m_mb.AddTriangle(a, b, c, plaster());
            m_mb.AddTriangle(a, c, b, plaster());
        }
        // Chimney
        box({w * 0.5f - 0.7f, floorY + (H + rise + 0.6f) * 0.5f, -d * 0.25f}, {0.8f, H + rise + 0.6f, 0.8f}, StoneColor(0.2f), true);
        m_mb.AddBox(L * Transform({w * 0.5f - 0.7f, floorY + H + rise + 0.66f, -d * 0.25f}, {0.96f, 0.14f, 0.96f}), Lit(glm::vec3(0.3f, 0.28f, 0.25f)));
        m_mb.AddCylinder(L * Transform({w * 0.5f - 0.7f, floorY + H + rise + 0.92f, -d * 0.25f}, {0.26f, 0.4f, 0.26f}), 8, Lit(glm::vec3(0.45f, 0.22f, 0.12f)));
        // Braces in the frame at each corner, and a rail along the walls under the windows.
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                const glm::vec3 lean = {sx * (w * 0.5f - 0.5f), floorY + H * 0.55f, sz * (d * 0.5f + 0.02f)};
                m_mb.AddBox(L * Transform(lean, {0.14f, H * 0.75f, 0.08f}, 0.0f, 0.0f, sx * 0.55f), dframe());
            }
        }
        for (float sz : {-1.0f, 1.0f}) {
            if (sz > 0.0f) {
                for (float sx : {-1.0f, 1.0f}) {
                    const float len = w * 0.5f - door - 0.1f;
                    box({sx * (door + 0.05f + len * 0.5f), floorY + 0.95f, sz * (d * 0.5f + 0.02f)}, {len, 0.14f, 0.08f}, dframe(), false);
                }
            } else {
                box({0, floorY + 0.95f, sz * (d * 0.5f + 0.02f)}, {w, 0.14f, 0.08f}, dframe(), false);
            }
        }

        // Abandoned furniture inside.
        box({-w * 0.15f, floorY + 0.4f, -d * 0.15f}, {1.4f, 0.08f, 0.8f}, frame(), false);
        for (float sx : {-0.6f, 0.6f}) {
            box({-w * 0.15f + sx, floorY + 0.2f, -d * 0.15f}, {0.08f, 0.4f, 0.7f}, frame(), false);
        }
        m_mb.AddBox(L * Transform({-w * 0.15f + 0.8f, floorY + 0.2f, -d * 0.15f + 0.7f}, {0.4f, 0.4f, 0.4f}, 0.0f, 0.0f, 1.4f), frame()); // toppled stool
        Barrel(Apply(L, {-w * 0.5f + 0.8f, floorY, -d * 0.5f + 0.8f}), false);
    } else if (state == HouseState::Burned) {
        // Charred rafters, some still meeting at the ridge.
        for (float z = -d * 0.5f + 0.4f; z <= d * 0.5f - 0.3f; z += 1.2f) {
            if (Chance(0.3f)) continue;
            for (float side : {-1.0f, 1.0f}) {
                if (Chance(0.25f)) continue;
                const glm::vec3 eave = Apply(L, {side * w * 0.5f, roofBase, z});
                const glm::vec3 ridge = Apply(L, {0.0f, roofBase + rise, z});
                Beam(eave, glm::mix(eave, ridge, Chance(0.6f) ? 1.0f : R(0.4f, 0.8f)), 0.16f, WoodColor(1.0f));
            }
        }
        if (Chance(0.6f)) {
            Beam(Apply(L, {0, roofBase + rise, -d * 0.5f}), Apply(L, {0, roofBase + rise * R(0.3f, 1.0f), d * R(0.0f, 0.5f)}), 0.2f, WoodColor(1.0f));
        }
        RubblePile(Apply(L, {R(-w * 0.2f, w * 0.2f), floorY, R(-d * 0.2f, d * 0.2f)}), std::min(w, d) * 0.3f, 14, 0.6f);
    } else {
        // The roof came down in one piece and lies across the ruin.
        const glm::vec3 c(R(-0.5f, 0.5f), floorY + 0.9f, R(-0.5f, 0.5f));
        m_mb.AddBox(L * Transform(c, {slant, 0.22f, d + 0.4f}, R(-0.2f, 0.2f), R(-0.15f, 0.15f), 0.5f), roofColor);
        RubblePile(Apply(L, {0, floorY, 0}), std::min(w, d) * 0.45f, 30, 0.6f);
        for (int i = 0; i < 4; ++i) {
            Log(Apply(L, {R(-w, w) * 0.5f, floorY + 0.2f, R(-d, d) * 0.5f}), Apply(L, {R(-w, w) * 0.5f, floorY + R(0.2f, 1.5f), R(-d, d) * 0.5f}), 0.15f,
                WoodColor(1.0f));
        }
    }
}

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

void PropBuilder::PigPen(glm::vec2 c, glm::vec2 half)
{
    // Trampled mud over most of the floor, darker where it's wettest.
    for (int i = 0; i < 7; ++i) {
        const float x = c.x + R(-half.x * 0.6f, half.x * 0.6f), z = c.y + R(-half.y * 0.55f, half.y * 0.55f);
        const float y = m_collision.TerrainHeight(x, z) + 0.03f + 0.002f * static_cast<float>(i);
        m_mb.AddDisc({x, y, z}, R(1.8f, 3.0f), 14, Lit(glm::vec3(0.2f, 0.14f, 0.09f) * R(0.85f, 1.1f)));
    }
    const float wy = m_collision.TerrainHeight(c.x - 1.0f, c.y + 0.5f) + 0.05f;
    m_mb.AddDisc({c.x - 1.0f, wy, c.y + 0.5f}, 1.4f, 12, Lit(glm::vec3(0.12f, 0.085f, 0.06f)));

    // A long feeding trough against the back fence.
    const glm::vec3 t(c.x + 2.0f, m_collision.TerrainHeight(c.x + 2.0f, c.y + half.y - 0.9f), c.y + half.y - 0.9f);
    SolidBox(t + glm::vec3(0, 0.22f, 0), {2.4f, 0.44f, 0.7f}, WoodColor(0.15f));
    m_mb.AddBox(t + glm::vec3(0, 0.42f, 0), {2.2f, 0.06f, 0.5f}, Lit(glm::vec3(0.25f, 0.2f, 0.12f))); // slops

    // The fence all round, kept in good repair: someone still looks after these pigs.
    const glm::vec2 corners[] = {c + glm::vec2(-half.x, -half.y), c + glm::vec2(half.x, -half.y), c + glm::vec2(half.x, half.y),
        c + glm::vec2(-half.x, half.y)};
    // The south side is two lengths with a gap for the gate (the gate itself moves, so the client builds it apart).
    const float gx = 0.8f;
    Fence({corners[0].x, 0.0f, corners[0].y}, {c.x - gx, 0.0f, corners[0].y}, 0.0f);
    Fence({c.x + gx, 0.0f, corners[0].y}, {corners[1].x, 0.0f, corners[1].y}, 0.0f);
    for (int i = 1; i < 4; ++i) {
        const glm::vec2 a = corners[i], e = corners[(i + 1) % 4];
        Fence({a.x, 0.0f, a.y}, {e.x, 0.0f, e.y}, 0.0f);
    }
}

void PropBuilder::Fence(const glm::vec3& a, const glm::vec3& b, float broken, float height)
{
    const glm::vec3 d = b - a;
    const float len = glm::length(glm::vec2(d.x, d.z));
    const int n = std::max(1, static_cast<int>(std::round(len / 2.2f)));
    const glm::vec2 dir = glm::vec2(d.x, d.z) / len;
    const float yaw = YawAlong(dir);

    auto ground = [&](float t) {
        const glm::vec3 p = a + d * t;
        return glm::vec3(p.x, m_collision.TerrainHeight(p.x, p.z), p.z);
    };

    glm::vec3 prev = ground(0.0f);
    bool prevPost = false;
    for (int i = 0; i <= n; ++i) {
        const glm::vec3 p = ground(static_cast<float>(i) / static_cast<float>(n));
        const bool post = !Chance(broken * 0.5f);
        if (post) {
            Beam(p - glm::vec3(0, 0.3f, 0), p + glm::vec3(R(-0.08f, 0.08f), 1.15f * height, R(-0.08f, 0.08f)), 0.13f, WoodColor(R(0.0f, 0.4f)));
        }
        if (i > 0 && post && prevPost && !Chance(broken)) {
            const bool tall = height > 1.2f;
            for (float h : tall ? std::initializer_list<float>{0.35f * height, 0.72f * height, 1.08f * height} : std::initializer_list<float>{0.5f, 0.95f}) {
                Beam(prev + glm::vec3(0, h, 0), p + glm::vec3(0, h + R(-0.05f, 0.05f), 0), 0.07f, WoodColor(R(0.0f, 0.3f)));
            }
            const glm::vec3 mid = (prev + p) * 0.5f;
            m_collision.AddBox(mid + glm::vec3(0, 0.6f * height, 0), glm::vec3(glm::length(glm::vec2(p.x - prev.x, p.z - prev.z)), 1.2f * height + 0.2f, 0.2f), yaw);
        } else if (i > 0 && Chance(0.5f)) {
            // A fallen rail lying in the grass.
            Beam(prev + glm::vec3(0, 0.05f, 0), p + glm::vec3(R(-0.5f, 0.5f), 0.05f, R(-0.5f, 0.5f)), 0.07f, WoodColor(0.2f));
        }
        prev = p;
        prevPost = post;
    }
}

void PropBuilder::Haystack(const glm::vec3& base)
{
    const glm::vec4 straw = Lit(kStraw * R(0.8f, 1.1f));
    const float r = R(1.0f, 1.4f);
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 0.7f, 0), {r * 2.0f, 1.6f, r * 2.0f}), 10, straw);
    m_mb.AddCone(Transform(base + glm::vec3(0, 2.1f, 0), {r * 2.1f, 1.4f, r * 2.1f}), 10, straw);
    // Bound with twine round its middle, a darker skirt where it meets the ground and a tuft at the top.
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 1.1f, 0), {r * 2.04f, 0.1f, r * 2.04f}), 12, Lit(glm::vec3(straw) * 0.6f));
    m_mb.AddTaper(Transform(base + glm::vec3(0, 0.15f, 0), {r * 2.2f, 0.3f, r * 2.2f}), 12, 0.92f, Lit(glm::vec3(straw) * 0.75f));
    m_mb.AddCone(Transform(base + glm::vec3(0, 2.95f, 0), {0.3f, 0.5f, 0.3f}), 6, Lit(glm::vec3(straw) * 1.15f));
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 1.75f, 0), {r * 2.06f, 0.08f, r * 2.06f}), 12, Lit(glm::vec3(straw) * 0.6f));
    m_collision.AddCylinder({base.x, base.z}, r, base.y - 0.5f, base.y + 2.8f);
}

void PropBuilder::Woodpile(const glm::vec3& base, float yaw)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, glm::vec3(0, 1, 0));
    for (int row = 0; row < 3; ++row) {
        const int count = 5 - row;
        for (int i = 0; i < count; ++i) {
            const float x = (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * 0.32f;
            const float y = 0.16f + static_cast<float>(row) * 0.28f;
            Log(Apply(L, {x, y, -0.8f}), Apply(L, {x + R(-0.05f, 0.05f), y, 0.8f}), 0.15f, WoodColor(0.0f), 6);
        }
    }
    m_collision.AddBox(base + glm::vec3(0, 0.45f, 0), {1.8f, 0.9f, 1.7f}, yaw);
}

void PropBuilder::MarketStall(const glm::vec3& base, float yaw, bool collapsed)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, glm::vec3(0, 1, 0));
    const glm::vec4 wood = WoodColor(collapsed ? 0.5f : 0.1f);
    // Weathered sage or terracotta dye alternating with undyed linen.
    static const glm::vec3 dyes[] = {{0.115f, 0.16f, 0.085f}, {0.29f, 0.105f, 0.055f}};
    const glm::vec3 fabric[] = {dyes[Chance(0.5f) ? 0 : 1], kCanvas};

    // Counter
    m_mb.AddBox(L * Transform({0, 0.5f, 0.6f}, {3.0f, 1.0f, 0.9f}), wood);
    m_collision.AddBox(Apply(L, {0, 0.5f, 0.6f}), {3.0f, 1.0f, 0.9f}, yaw);
    for (float sx : {-1.45f, 1.45f}) {
        const float h = collapsed && sx > 0.0f ? 1.2f : 2.4f;
        Beam(Apply(L, {sx, 0.0f, 1.0f}), Apply(L, {sx, h, 1.0f}), 0.12f, wood);
        Beam(Apply(L, {sx, 0.0f, -0.8f}), Apply(L, {sx, h + 0.4f, -0.8f}), 0.12f, wood);
    }
    // Striped awning, sloping toward the front.
    for (int i = 0; i < 6; ++i) {
        const float x = -1.5f + 0.25f + static_cast<float>(i) * 0.5f;
        const glm::vec4 color = Lit(fabric[i % 2] * (collapsed ? 0.6f : 1.0f));
        if (collapsed) {
            m_mb.AddBox(L * Transform({x, 1.2f - x * 0.25f, 0.2f}, {0.5f, 0.05f, 2.2f}, 0.0f, 0.25f, 0.35f), color);
        } else {
            m_mb.AddBox(L * Transform({x, 2.6f, 0.1f}, {0.5f, 0.05f, 2.3f}, 0.0f, 0.2f), color);
        }
    }
    if (!collapsed) {
        // A scalloped edge hanging from the awning, a board along the counter, and produce laid out on it.
        for (int i = 0; i < 6; ++i) {
            const float x = -1.5f + 0.25f + static_cast<float>(i) * 0.5f;
            m_mb.AddBox(L * Transform({x, 2.38f, 1.24f}, {0.46f, 0.2f, 0.03f}), Lit(fabric[i % 2]));
        }
        m_mb.AddBox(L * Transform({0, 1.02f, 0.6f}, {3.1f, 0.06f, 1.0f}), Lit(glm::vec3(wood) * 1.15f));
        m_mb.AddBox(L * Transform({0, 0.55f, 1.06f}, {3.0f, 0.9f, 0.03f}), Lit(glm::vec3(wood) * 0.8f));
        static const glm::vec3 kProduce[] = {{0.6f, 0.08f, 0.06f}, {0.75f, 0.5f, 0.08f}, {0.25f, 0.45f, 0.08f}, {0.45f, 0.15f, 0.35f}};
        const glm::vec3 here = Apply(L, {0, 0, 0});
        std::mt19937 own(static_cast<unsigned>(std::abs(here.x * 131.0f + here.z * 71.0f)));
        for (int k = 0; k < 4; ++k) {
            const glm::vec3 c = kProduce[(k + static_cast<int>(own() % 4u)) % 4];
            const float x = -1.1f + 0.73f * static_cast<float>(k);
            m_mb.AddBox(L * Transform({x, 1.12f, 0.6f}, {0.6f, 0.14f, 0.6f}), Lit(kCanvas * 0.7f)); // a basket
            for (int j = 0; j < 5; ++j) {
                const float jx = x - 0.18f + 0.09f * static_cast<float>(j % 3) + 0.04f * static_cast<float>(j / 3);
                const float jz = 0.5f + 0.18f * static_cast<float>(j / 3);
                m_mb.AddSphere(L * Transform({jx, 1.25f, jz}, glm::vec3(0.14f)), 3, 6, Lit(c * (0.85f + 0.06f * static_cast<float>(j))));
            }
        }
    }
    // Wares left behind.
    for (int i = 0; i < 3; ++i) {
        Crate(Apply(L, {R(-1.2f, 1.2f), 0.0f, R(-0.6f, -0.2f)}), R(0.5f, 0.7f));
    }
}

void PropBuilder::Well(const glm::vec3& base)
{
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
        m_mb.AddBox(Transform(base + glm::vec3(std::cos(a) * 1.4f, 0.45f, std::sin(a) * 1.4f), {0.85f, 0.9f, 0.4f}, std::atan2(-std::cos(a), -std::sin(a))),
            StoneColor(0.05f));
    }
    m_mb.AddDisc(base + glm::vec3(0, 0.3f, 0), 1.2f, 12, Lit(glm::vec3(0.01f, 0.015f, 0.02f)));
    m_collision.AddCylinder({base.x, base.z}, 1.75f, base.y - 0.5f, base.y + 0.9f);
    const glm::vec4 wood = WoodColor(0.1f);
    Beam(base + glm::vec3(-1.5f, 0.0f, 0.0f), base + glm::vec3(-1.5f, 2.8f, 0.0f), 0.18f, wood);
    Beam(base + glm::vec3(1.5f, 0.0f, 0.0f), base + glm::vec3(1.5f, 2.8f, 0.0f), 0.18f, wood);
    Log(base + glm::vec3(-1.6f, 2.2f, 0.0f), base + glm::vec3(1.6f, 2.2f, 0.0f), 0.1f, wood);
    for (float side : {-1.0f, 1.0f}) {
        m_mb.AddBox(Transform(base + glm::vec3(0.0f, 3.0f, side * 0.65f), {3.6f, 0.12f, 1.6f}, 0.0f, side * 0.55f), Lit(kThatch));
    }
    Beam(base + glm::vec3(0.3f, 2.2f, 0.0f), base + glm::vec3(0.3f, 1.2f, 0.0f), 0.02f, Lit(glm::vec3(0.2f, 0.17f, 0.12f)));
    // A cap of dressed stone round the rim, a ridge on the little roof, and the winding handle.
    m_mb.AddTaper(Transform(base + glm::vec3(0, 0.95f, 0), {3.4f, 0.14f, 3.4f}), 16, 0.96f, Lit(glm::vec3(0.42f, 0.4f, 0.36f)));
    m_mb.AddBox(base + glm::vec3(0.0f, 3.38f, 0.0f), {3.7f, 0.14f, 0.22f}, Lit(kThatch * 0.75f));
    Beam(base + glm::vec3(1.6f, 2.2f, 0.0f), base + glm::vec3(1.9f, 2.2f, 0.0f), 0.05f, Lit(kIron));
    Beam(base + glm::vec3(1.9f, 2.2f, 0.0f), base + glm::vec3(1.9f, 1.85f, 0.0f), 0.05f, Lit(kIron));
    m_mb.AddCylinder(Transform(base + glm::vec3(0.3f, 1.2f, 0.0f), {0.38f, 0.04f, 0.38f}), 8, Lit(kIron)); // the bucket's hoop
    m_mb.AddCylinder(Transform(base + glm::vec3(0.3f, 1.0f, 0.0f), {0.35f, 0.4f, 0.35f}), 8, wood); // bucket
}

void PropBuilder::Gravestone(const glm::vec3& base, float yaw)
{
    const glm::vec4 stone = StoneColor(0.0f);
    m_mb.AddBox(Transform(base + glm::vec3(0, 0.4f, 0), {0.6f, 1.0f, 0.15f}, yaw, R(-0.12f, 0.12f), R(-0.1f, 0.1f)), stone);
    m_mb.AddBox(Transform(base + glm::vec3(std::sin(yaw) * 0.9f, 0.05f, std::cos(yaw) * 0.9f), {0.8f, 0.2f, 1.6f}, yaw), Lit(glm::vec3(0.09f, 0.08f, 0.06f))); // grave mound
    m_collision.AddBox(base + glm::vec3(0, 0.4f, 0), {0.6f, 1.0f, 0.3f}, yaw);
}

void PropBuilder::Scarecrow(const glm::vec3& base)
{
    const glm::vec4 wood = WoodColor(0.0f);
    Beam(base - glm::vec3(0, 0.4f, 0), base + glm::vec3(0, 2.3f, 0), 0.12f, wood);
    Beam(base + glm::vec3(-0.9f, 1.7f, 0), base + glm::vec3(0.9f, 1.75f, 0), 0.1f, wood);
    m_mb.AddBox(base + glm::vec3(0, 1.4f, 0), {0.7f, 0.9f, 0.3f}, Lit(glm::vec3(0.18f, 0.12f, 0.08f)), 0.0f); // tunic
    m_mb.AddSphere(Transform(base + glm::vec3(0, 2.25f, 0), glm::vec3(0.45f)), 4, 6, Lit(kStraw * 0.8f));
    m_mb.AddCone(Transform(base + glm::vec3(0, 2.6f, 0), {0.7f, 0.4f, 0.7f}), 8, Lit(glm::vec3(0.12f, 0.08f, 0.05f)));
    m_collision.AddCylinder({base.x, base.z}, 0.2f, base.y, base.y + 2.3f);
}

void PropBuilder::CropRows(const glm::vec3& corner, float yaw, float width, float length)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), corner), yaw, glm::vec3(0, 1, 0));
    const glm::vec4 soil = Lit(glm::vec3(0.09f, 0.065f, 0.045f));
    const bool trampled = Chance(0.5f);
    for (float x = 0.5f; x < width; x += 1.0f) {
        for (float z = 0.0f; z < length; z += 2.0f) {
            const glm::vec3 p = Apply(L, {x, 0.0f, z + 1.0f});
            const float y = m_collision.TerrainHeight(p.x, p.z);
            m_mb.AddBox(Transform({p.x, y + 0.02f, p.z}, {0.5f, 0.25f, 2.05f}, yaw), soil);
        }
        for (float z = 0.3f; z < length; z += 0.6f) {
            if (trampled && Chance(0.4f)) continue;
            const glm::vec3 p = Apply(L, {x + R(-0.08f, 0.08f), 0.0f, z});
            const float y = m_collision.TerrainHeight(p.x, p.z);
            const float h = R(0.3f, 0.6f);
            const glm::vec3 green = glm::mix(glm::vec3(0.07f, 0.12f, 0.03f), glm::vec3(0.18f, 0.15f, 0.05f), R(0.0f, 0.6f));
            m_mb.AddCone(Transform({p.x, y + 0.12f + h * 0.5f, p.z}, {0.35f, h, 0.35f}, R(0, kPi)), 4, Lit(green));
        }
    }
}

// =============================================================================================
// Nature
// =============================================================================================

bool PropBuilder::CaptureTree(const glm::vec3& base, float trunkRadius, bool dead, const std::function<void()>& build)
{
    if (!m_treeSink || m_capturingTree) {
        return false;
    }
    m_capturingTree = true;
    MeshBuilder combined = std::move(m_mb);
    m_mb = MeshBuilder{};
    m_mb.SetRuin(combined.GetRuin(), base);
    build(); // the same tree, at the origin
    m_treeSink->push_back({base, m_lastTreeHeight, trunkRadius, dead, std::move(m_mb)});
    m_mb = std::move(combined);
    m_capturingTree = false;
    return true;
}

void PropBuilder::DeadTree(const glm::vec3& base)
{
    if (CaptureTree(base, 0.26f, true, [&] { DeadTree(glm::vec3(0.0f)); })) {
        return;
    }
    const glm::vec4 bark = Lit(kCharredWood * R(0.9f, 1.4f));
    const float height = R(4.0f, 8.0f);
    m_lastTreeHeight = height;
    const glm::vec3 top = base + glm::vec3(R(-0.8f, 0.8f), height, R(-0.8f, 0.8f));
    Log(base - glm::vec3(0, 0.5f, 0), top, R(0.2f, 0.32f), bark, 6);
    const int branches = static_cast<int>(R(2.0f, 5.0f));
    for (int i = 0; i < branches; ++i) {
        const float t = R(0.45f, 0.9f);
        const glm::vec3 start = glm::mix(base, top, t);
        const float a = R(0, 2.0f * kPi);
        const float len = R(1.2f, 2.8f) * (1.1f - t * 0.5f);
        const glm::vec3 end = start + glm::vec3(std::cos(a) * len, R(0.4f, 1.4f), std::sin(a) * len);
        const glm::vec3 fork = glm::mix(start, end, 0.66f);
        m_mb.AddTaper(Between(start, end, 0.24f, 0.24f), 6, 0.32f, bark);
        m_mb.AddTaper(Between(fork, end + glm::vec3(-0.38f * std::sin(a), 0.75f, 0.38f * std::cos(a)), 0.115f, 0.115f), 5, 0.09f, bark);
    }
    if (!m_capturingTree) {
        m_collision.AddCylinder({base.x, base.z}, 0.3f, base.y - 0.5f, base.y + height);
    }
}

void PropBuilder::PineTree(const glm::vec3& base, float height)
{
    const float trunkRadius = 0.15f + height * 0.012f;
    if (CaptureTree(base, trunkRadius, false, [&] { PineTree(glm::vec3(0.0f), height); })) {
        return;
    }
    m_lastTreeHeight = height;
    Log(base - glm::vec3(0, 0.4f, 0), base + glm::vec3(0, height * 0.45f, 0), trunkRadius, Lit(glm::vec3(0.09f, 0.06f, 0.04f) * R(0.8f, 1.2f)), 6);

    const glm::vec3 green = glm::vec3(0.03f, 0.065f, 0.035f) * R(0.75f, 1.3f);
    const int layers = height > 9.0f ? 4 : 3;
    // The finer detail draws from the tree's own numbers (the same whether it is built in place or on its own).
    std::mt19937 own(static_cast<unsigned>(height * 7919.0f + green.g * 104729.0f));
    auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
    RootFlare(base, trunkRadius, Lit(glm::vec3(0.09f, 0.06f, 0.04f)), own);
    // A spire of fresh growth at the very top.
    m_mb.AddCone(Transform(base + glm::vec3(0, height * 0.97f, 0), {height * 0.05f, height * 0.16f, height * 0.05f}), 6, Lit(green * glm::vec3(1.9f, 1.9f, 1.2f)));
    for (int i = 0; i < layers; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(layers);
        const float layerBase = height * (0.2f + 0.6f * t);
        const float layerHeight = height * (0.45f - 0.08f * t);
        const float radius = height * (0.24f - 0.15f * t);
        // Reuse the layer rotation for branch placement to keep the world seed stable.
        const float angle = R(0, kPi);
        const glm::vec3 center = base + glm::vec3(0, layerBase + layerHeight * 0.5f, 0);
        const glm::vec3 needles = green * glm::mix(glm::vec3(0.72f, 0.84f, 1.08f), glm::vec3(1.65f, 1.7f, 1.15f), t);
        m_mb.AddCone(Transform(center, {radius * 1.75f, layerHeight, radius * 1.75f}, angle), 9, Lit(needles));
        for (int j = 0; j < 5; ++j) {
            const float a = angle + j * (2.0f * kPi / 5.0f);
            const glm::vec3 outward(std::cos(a), 0, std::sin(a));
            const glm::vec3 tip = center + outward * radius * 0.12f;
            const glm::vec3 foot = center + outward * radius * 0.74f - glm::vec3(0, layerHeight * (0.48f + 0.06f * std::sin(3*a)), 0);
            m_mb.AddCone(Between(foot, tip, radius * 0.7f, radius * 0.66f), 5, Lit(needles * (1.1f + 0.15f * std::cos(a))));
        }
        // Smaller boughs between them, drooping at their tips, so the tier reads as many branches, not one cone.
        for (int j = 0; j < 7; ++j) {
            const float a = angle + (static_cast<float>(j) + 0.5f) * (2.0f * kPi / 7.0f) + D(-0.2f, 0.2f);
            const glm::vec3 outward(std::cos(a), 0, std::sin(a));
            const float reach = radius * D(0.8f, 1.02f);
            const glm::vec3 tip = center + outward * radius * 0.2f + glm::vec3(0, layerHeight * 0.05f, 0);
            const glm::vec3 foot = center + outward * reach - glm::vec3(0, layerHeight * D(0.42f, 0.55f), 0);
            const float shade = D(0.8f, 1.25f) * (j % 2 == 0 ? 1.0f : 0.85f);
            m_mb.AddCone(Between(foot, tip, radius * 0.42f, radius * 0.38f), 5, Lit(needles * shade));
        }
    }
    if (!m_capturingTree) {
        m_collision.AddCylinder({base.x, base.z}, trunkRadius + 0.15f, base.y - 0.5f, base.y + height);
    }
}

void PropBuilder::BroadleafTree(const glm::vec3& base, float height)
{
    const float trunkRadius = 0.18f + height * 0.018f;
    if (CaptureTree(base, trunkRadius, false, [&] { BroadleafTree(glm::vec3(0.0f), height); })) {
        return;
    }
    const glm::vec4 bark = Lit(glm::vec3(0.10f, 0.075f, 0.05f) * R(0.8f, 1.2f));
    m_lastTreeHeight = height;
    const glm::vec3 top = base + glm::vec3(R(-0.4f, 0.4f), height * 0.6f, R(-0.4f, 0.4f));
    Log(base - glm::vec3(0, 0.4f, 0), top, trunkRadius, bark, 7);

    // Mostly deep summer greens, with the odd tree turning.
    const glm::vec3 green = Chance(0.12f) ? glm::vec3(0.11f, 0.085f, 0.03f) * R(0.8f, 1.1f) : glm::vec3(0.05f, 0.085f, 0.03f) * R(0.8f, 1.3f);
    const int blobs = static_cast<int>(R(3.0f, 6.0f));
    std::mt19937 own(static_cast<unsigned>(height * 6151.0f + green.g * 92821.0f + static_cast<float>(blobs) * 31.0f));
    auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
    RootFlare(base, trunkRadius, bark, own);
    for (int i = 0; i < blobs; ++i) {
        const float a = R(0, 2.0f * kPi);
        const float spread = height * R(0.08f, 0.22f);
        const glm::vec3 c = top + glm::vec3(std::cos(a) * spread, height * R(0.05f, 0.3f), std::sin(a) * spread);
        const float size = height * R(0.32f, 0.5f);
        if (i > 0) {
            Log(glm::mix(base, top, 0.8f), c, trunkRadius * 0.45f, bark, 5);
        }
        m_mb.AddSmoothSphere(Transform(c, glm::vec3(size, size * R(0.75f, 0.95f), size), R(0, kPi)), 5, 9, Lit(green * R(0.85f, 1.15f)));
        const glm::vec3 tuft = c + glm::vec3(std::cos(a), 0.73f, std::sin(a)) * (size * 0.29f);
        m_mb.AddSmoothSphere(Transform(tuft, glm::vec3(0.58f, 0.48f, 0.62f) * size), 4, 7, Lit(green * glm::vec3(1.65f, 1.55f, 1.08f)));
        // Clusters of leaves round the crown's edge: lit and fresh above, deep and cool beneath, so it reads as foliage.
        for (int k = 0; k < 6; ++k) {
            const float ca = D(0.0f, 2.0f * kPi), up = D(-0.55f, 0.85f);
            const glm::vec3 dir = glm::normalize(glm::vec3(std::cos(ca), up, std::sin(ca)));
            const float cs = size * D(0.26f, 0.38f);
            const glm::vec3 at = c + dir * size * 0.42f;
            const glm::vec3 tint = up > 0.2f ? glm::vec3(1.45f, 1.4f, 1.05f) : (up < -0.2f ? glm::vec3(0.7f, 0.78f, 0.95f) : glm::vec3(1.05f));
            m_mb.AddSmoothSphere(Transform(at, glm::vec3(cs, cs * 0.8f, cs), D(0.0f, kPi)), 4, 7, Lit(green * tint * D(0.88f, 1.12f)));
        }
    }
    if (!m_capturingTree) {
        m_collision.AddCylinder({base.x, base.z}, trunkRadius + 0.15f, base.y - 0.5f, base.y + height * 0.6f);
    }
}

void PropBuilder::RootFlare(const glm::vec3& base, float trunkRadius, const glm::vec4& bark, std::mt19937& own)
{
    // Roots spreading into the ground at the trunk's foot.
    const int roots = 4 + static_cast<int>(std::uniform_real_distribution<float>(0.0f, 1.99f)(own));
    const float turn = std::uniform_real_distribution<float>(0.0f, 2.0f * kPi)(own);
    for (int i = 0; i < roots; ++i) {
        const float a = turn + static_cast<float>(i) * (2.0f * kPi / static_cast<float>(roots));
        const glm::vec3 outward(std::cos(a), 0.0f, std::sin(a));
        const glm::vec3 from = base + glm::vec3(0, trunkRadius * 2.2f, 0) + outward * trunkRadius * 0.4f;
        const glm::vec3 to = base + outward * trunkRadius * 2.3f - glm::vec3(0, 0.1f, 0);
        m_mb.AddTaper(Between(from, to, trunkRadius * 1.2f, trunkRadius * 1.2f), 5, 0.3f, Lit(glm::vec3(bark) * 0.9f));
    }
}

void PropBuilder::Bush(const glm::vec3& base, float size)
{
    const glm::vec3 green = glm::vec3(0.045f, 0.075f, 0.03f) * R(0.8f, 1.3f);
    const int blobs = static_cast<int>(R(2.0f, 4.0f));
    for (int i = 0; i < blobs; ++i) {
        const glm::vec3 c = base + glm::vec3(R(-0.4f, 0.4f) * size, size * R(0.25f, 0.4f), R(-0.4f, 0.4f) * size);
        const glm::vec4 leaf = Lit(green * R(0.85f, 1.15f)); // drawn in the old call's order: colour, turn, then size
        const float turn = R(0, kPi);
        const glm::vec3 s(size * R(0.7f, 1.0f), size * R(0.5f, 0.75f), size * R(0.7f, 1.0f));
        m_mb.AddSmoothSphere(Transform(c, s, turn), 4, 8, leaf);
        // Leafy clusters round it, lighter where the sun catches them; berries or flowers on some.
        std::mt19937 own(static_cast<unsigned>(std::abs(c.x * 157.0f + c.z * 89.0f)) + static_cast<unsigned>(i) * 977u);
        auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
        for (int k = 0; k < 4; ++k) {
            const float a = D(0.0f, 2.0f * kPi), up = D(-0.2f, 0.9f);
            const glm::vec3 at = c + glm::vec3(std::cos(a) * s.x * 0.4f, up * s.y * 0.45f, std::sin(a) * s.z * 0.4f);
            const float cs = D(0.3f, 0.45f);
            m_mb.AddSmoothSphere(Transform(at, s * cs), 3, 7, Lit(glm::vec3(leaf) * (up > 0.3f ? glm::vec3(1.4f, 1.35f, 1.05f) : glm::vec3(0.85f, 0.9f, 1.0f))));
        }
        if (D(0.0f, 1.0f) < 0.3f) {
            const glm::vec3 berry = D(0.0f, 1.0f) < 0.5f ? glm::vec3(0.55f, 0.06f, 0.08f) : glm::vec3(0.75f, 0.7f, 0.65f);
            for (int k = 0; k < 6; ++k) {
                const float a = D(0.0f, 2.0f * kPi);
                const glm::vec3 at = c + glm::vec3(std::cos(a) * s.x * 0.5f, D(0.0f, 0.4f) * s.y, std::sin(a) * s.z * 0.5f);
                m_mb.AddSphere(Transform(at, glm::vec3(0.07f)), 2, 4, Lit(berry));
            }
        }
    }
}

void PropBuilder::GrassTuft(const glm::vec3& base)
{
    const glm::vec3 color = glm::mix(glm::vec3(0.06f, 0.10f, 0.035f), glm::vec3(0.16f, 0.15f, 0.07f), R(0.0f, 0.7f));
    for (int i = 0; i < 3; ++i) {
        const float h = R(0.25f, 0.6f);
        m_mb.AddCone(Transform(base + glm::vec3(R(-0.12f, 0.12f), h * 0.45f, R(-0.12f, 0.12f)), {0.12f, h, 0.12f}, R(0, kPi), R(-0.35f, 0.35f), R(-0.35f, 0.35f)),
            3, Lit(color * R(0.85f, 1.15f)));
    }
}

} // namespace mv
