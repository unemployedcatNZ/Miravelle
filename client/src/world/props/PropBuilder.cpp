#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

// The builder itself: its random numbers and colours, and the basic pieces everything else is made from.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();

// Palette (linear colour). Alpha 1 = lit surface, alpha 0 = self-glowing.
const glm::vec3 kStone{0.30f, 0.29f, 0.27f};
const glm::vec3 kWood{0.24f, 0.15f, 0.08f};
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }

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

} // namespace mv
