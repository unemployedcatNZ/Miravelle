#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// Things lying about: barrels, carts, tents, ladders, banners and weapons.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kBanner{0.33f, 0.03f, 0.03f};
const glm::vec3 kGold{0.42f, 0.30f, 0.08f};

} // namespace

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

} // namespace mv
