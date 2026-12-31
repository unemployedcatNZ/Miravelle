// The Wizard's Tower, in its clearing deep in the east woods: a tall, slightly tapering tower of pale grey stone with
// a crooked, pointed roof the deep blue of a wizard's hat, lit windows climbing it, and charmed crystals hanging in
// the air about its top. Part of PropBuilder. (There's no way in yet; the door is shut.)

#include "world/props/PropBuilder.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv {

namespace {

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }

const glm::vec3 kTowerStone{0.36f, 0.36f, 0.38f};
const glm::vec3 kBandStone{0.24f, 0.24f, 0.27f};
const glm::vec3 kRoofBlue{0.07f, 0.07f, 0.22f};
const glm::vec3 kRoofTrim{0.42f, 0.30f, 0.08f}; // tarnished gold
const glm::vec3 kDoorWood{0.13f, 0.08f, 0.05f};
const glm::vec3 kIron{0.12f, 0.12f, 0.13f};
const glm::vec3 kWindowLight{2.6f, 1.7f, 0.9f};   // candlelight within
const glm::vec3 kArcane{1.2f, 0.7f, 3.2f};        // the violet glow of the crystals
const glm::vec3 kMoss{0.07f, 0.12f, 0.05f};

} // namespace

void PropBuilder::WizardTower(glm::vec2 c, float groundY, float doorAngle)
{
    const glm::vec3 base(c.x, groundY, c.y);
    // A point on a circle round the tower: `angle` measured in the ground plane from +X toward +Z.
    auto at = [&](float angle, float radius, float y) {
        return base + glm::vec3(std::cos(angle) * radius, y, std::sin(angle) * radius);
    };

    // A broad, low plinth of two steps, with moss in the cracks.
    m_mb.AddCylinder(Transform(base + glm::vec3(0, -0.2f, 0), {14.0f, 0.9f, 14.0f}), 24, Lit(kBandStone));
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 0.15f, 0), {11.6f, 0.6f, 11.6f}), 24, Lit(kTowerStone * 0.9f));
    for (int i = 0; i < 10; ++i) {
        const float a = R(0.0f, 2.0f * kPi);
        m_mb.AddBox(Transform(at(a, R(5.0f, 6.8f), 0.27f), {R(0.6f, 1.4f), 0.06f, R(0.4f, 0.9f)}, R(0.0f, kPi)), Lit(kMoss));
    }

    // The shaft, tapering a little as it climbs, in courses of stone with darker bands between.
    struct Course {
        float bottom, top, radius;
    };
    const Course courses[] = {{0.4f, 9.0f, 4.4f}, {9.0f, 17.0f, 4.1f}, {17.0f, 25.0f, 3.8f}};
    for (const Course& k : courses) {
        m_mb.AddCylinder(Transform(base + glm::vec3(0, (k.bottom + k.top) * 0.5f, 0), {k.radius * 2.0f, k.top - k.bottom, k.radius * 2.0f}, R(0.0f, kPi)), 14,
            Lit(kTowerStone * R(0.92f, 1.05f)));
        m_mb.AddCylinder(Transform(base + glm::vec3(0, k.top, 0), {k.radius * 2.12f, 0.45f, k.radius * 2.12f}), 14, Lit(kBandStone));
        // Odd stones standing proud of the wall, so it doesn't look turned on a lathe.
        for (int i = 0; i < 9; ++i) {
            const float a = R(0.0f, 2.0f * kPi);
            const float y = R(k.bottom + 0.6f, k.top - 0.6f);
            m_mb.AddBox(Transform(at(a, k.radius - 0.05f, y), {R(0.7f, 1.3f), R(0.35f, 0.6f), 0.3f}, -a + kPi * 0.5f), Lit(kTowerStone * R(0.8f, 1.1f)));
        }
    }

    // The study at the top: wider, overhanging on a corbelled ring.
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 25.6f, 0), {9.0f, 1.0f, 9.0f}), 16, Lit(kBandStone));
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 28.6f, 0), {9.6f, 5.0f, 9.6f}), 16, Lit(kTowerStone));
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 31.25f, 0), {10.4f, 0.5f, 10.4f}), 16, Lit(kRoofTrim));
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
        m_mb.AddBox(Transform(at(a, 4.6f, 25.0f), {0.5f, 0.9f, 0.6f}, -a + kPi * 0.5f), Lit(kBandStone)); // corbels
    }

    // The roof: a tall cone, leaning a touch to one side like a wizard's hat, with a gold band and a crystal at its tip.
    const float lean = 0.07f;
    m_mb.AddCone(Transform(base + glm::vec3(0.4f, 38.0f, 0.2f), {11.6f, 13.0f, 11.6f}, 0.3f, lean, lean * 0.5f), 18, Lit(kRoofBlue));
    m_mb.AddCylinder(Transform(base + glm::vec3(0.05f, 32.0f, 0.02f), {11.2f, 0.4f, 11.2f}), 18, Lit(kRoofTrim * 0.8f));
    const glm::vec3 tip = base + glm::vec3(0.85f, 44.6f, 0.45f);
    m_mb.AddBox(Transform(tip + glm::vec3(0, 0.6f, 0), {0.5f, 1.2f, 0.5f}, kPi * 0.25f, kPi * 0.25f), Glow(kArcane * 1.4f));

    // Windows: candlelit slits climbing the tower in a spiral (the stair inside), and four tall ones in the study.
    for (int i = 0; i < 9; ++i) {
        const float a = doorAngle + 0.9f + static_cast<float>(i) * 2.2f;
        const float y = 4.5f + static_cast<float>(i) * 2.3f;
        const float radius = y < 9.0f ? 4.4f : y < 17.0f ? 4.1f : 3.8f;
        m_mb.AddBox(Transform(at(a, radius - 0.02f, y), {0.42f, 1.2f, 0.2f}, -a + kPi * 0.5f), Glow(kWindowLight * R(0.7f, 1.0f)));
        m_mb.AddBox(Transform(at(a, radius + 0.05f, y + 0.72f), {0.7f, 0.22f, 0.25f}, -a + kPi * 0.5f), Lit(kBandStone)); // lintel
    }
    for (int i = 0; i < 4; ++i) {
        const float a = doorAngle + kPi * 0.25f + static_cast<float>(i) * kPi * 0.5f;
        m_mb.AddBox(Transform(at(a, 4.78f, 28.6f), {1.0f, 2.6f, 0.2f}, -a + kPi * 0.5f), Glow(kWindowLight * 0.6f + kArcane * 0.3f));
        m_mb.AddBox(Transform(at(a, 4.85f, 30.0f), {1.4f, 0.3f, 0.3f}, -a + kPi * 0.5f), Lit(kBandStone));
    }

    // The door: heavy, iron-banded, under a stone arch, with a lantern either side.
    {
        const glm::vec3 door = at(doorAngle, 4.45f, 1.9f);
        const float yaw = -doorAngle + kPi * 0.5f;
        m_mb.AddBox(Transform(door, {1.9f, 3.0f, 0.3f}, yaw), Lit(kDoorWood));
        for (const float y : {-0.8f, 0.6f}) m_mb.AddBox(Transform(door + glm::vec3(0, y, 0), {1.95f, 0.12f, 0.36f}, yaw), Lit(kIron));
        const glm::vec3 side(std::sin(doorAngle), 0.0f, -std::cos(doorAngle));
        for (const float s : {-1.0f, 1.0f}) {
            m_mb.AddBox(Transform(door + side * (1.2f * s) + glm::vec3(0, 0.1f, 0), {0.5f, 3.6f, 0.6f}, yaw), Lit(kBandStone));
            const glm::vec3 lamp = door + side * (1.6f * s) + glm::vec3(std::cos(doorAngle) * 0.3f, 0.6f, std::sin(doorAngle) * 0.3f);
            m_mb.AddBox(lamp, {0.3f, 0.4f, 0.3f}, Lit(kIron));
            m_mb.AddBox(lamp, {0.24f, 0.32f, 0.32f}, Glow(kArcane));
        }
        m_mb.AddBox(Transform(door + glm::vec3(0, 1.85f, 0), {2.9f, 0.6f, 0.65f}, yaw), Lit(kBandStone));
        WarmLight(door + glm::vec3(std::cos(doorAngle) * 1.5f, 0.8f, std::sin(doorAngle) * 1.5f), 0.7f, 9.0f);
    }

    // Charmed crystals hanging in the air about the study, glowing violet.
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) * 2.0f * kPi / 7.0f + R(-0.2f, 0.2f);
        const glm::vec3 p = at(a, R(7.0f, 8.5f), R(27.0f, 34.0f));
        const float s = R(0.35f, 0.7f);
        m_mb.AddBox(Transform(p, {s * 0.6f, s * 1.6f, s * 0.6f}, R(0.0f, kPi), R(-0.3f, 0.3f), kPi * 0.25f), Glow(kArcane * R(0.8f, 1.3f)));
    }
    m_lighting.pointLights.push_back(PointLight{base + glm::vec3(0, 30.0f, 0), kArcane * 1.2f, 22.0f});

    // A ring of standing stones about the clearing's edge, older than the tower.
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) * 2.0f * kPi / 9.0f + 0.2f;
        if (std::abs(std::remainder(a - doorAngle, 2.0f * kPi)) < 0.35f) continue; // leave the way in open
        const glm::vec3 p = at(a, 12.5f, 0.0f);
        const float h = R(1.6f, 2.6f);
        m_mb.AddBox(Transform(p + glm::vec3(0, h * 0.5f - 0.2f, 0), {0.9f, h, 0.6f}, -a + kPi * 0.5f, R(-0.06f, 0.06f), R(-0.06f, 0.06f)),
            Lit(kBandStone * R(0.9f, 1.2f)));
        m_collision.AddCylinder({p.x, p.z}, 0.55f, p.y - 0.5f, p.y + h);
    }

    // Solid: you walk around it, not through it.
    m_collision.AddCylinder(c, 4.5f, groundY - 1.0f, groundY + 34.0f);
}

} // namespace mv
