#include "world/props/PropBuilder.h"

#include "world/mainland/CityBuildings.h"
#include "world/mainland/MainlandParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// King Vedrick's castle.
namespace mv {

using namespace miravelle;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void PropBuilder::RoyalCastle(glm::vec2 c, float g)
{
    auto P = [&](float x, float y, float z) { return glm::vec3(c.x + x, g + y, c.y + z); };
    auto stone = [&] { return Lit(kLimestone * R(0.9f, 1.06f)); };
    constexpr float H = mainland::kCastleHalfSize;
    constexpr float kWallHeight = 9.0f, kThick = 2.2f, kGate = 3.2f; // the gate: half its width

    // A stretch of curtain wall from a to b (local XZ), with walk, crenellations on the outside and a string course.
    auto wall = [&](glm::vec2 a, glm::vec2 b, glm::vec2 out) {
        const glm::vec2 mid = (a + b) * 0.5f;
        const float len = glm::distance(a, b);
        const float yaw = std::atan2(-(b - a).y, (b - a).x);
        SolidBox(P(mid.x, kWallHeight * 0.5f - 0.5f, mid.y), {len, kWallHeight + 1.0f, kThick}, stone(), yaw);
        m_mb.AddBox(Transform(P(mid.x + out.x * 0.15f, kWallHeight - 2.2f, mid.y + out.y * 0.15f), {len, 0.35f, kThick + 0.3f}, yaw), stone());
        const glm::vec3 shade = kLimestone * 0.78f;
        m_mb.AddBox(Transform(P(mid.x, 0.3f, mid.y), {len, 2.0f, kThick + 0.9f}, yaw), Lit(shade));
        for (int k = 1; k <= 3; ++k) m_mb.AddBox(Transform(P(mid.x, 2.1f * static_cast<float>(k), mid.y), {len, 0.12f, kThick + 0.06f}, yaw), Lit(shade));
        const glm::vec2 dir = (b - a) / len;
        for (float t = 1.0f; t < len - 0.5f; t += 2.0f) {
            const glm::vec2 p = a + dir * t + out * (kThick * 0.5f - 0.3f);
            m_mb.AddBox(Transform(P(p.x, kWallHeight + 0.6f, p.y), {1.0f, 1.2f, 0.6f}, yaw), stone());
            m_mb.AddBox(Transform(P(p.x, kWallHeight + 1.25f, p.y), {1.1f, 0.12f, 0.7f}, yaw), Lit(shade * 1.15f));
            const glm::vec2 slit = a + dir * t + out * (kThick * 0.5f + 0.01f);
            m_mb.AddBox(Transform(P(slit.x, kWallHeight + 0.6f, slit.y), {0.14f, 0.7f, 0.04f}, yaw), Lit(glm::vec3(0.03f, 0.03f, 0.035f)));
            const glm::vec2 corbel = a + dir * t + out * (kThick * 0.5f + 0.2f);
            m_mb.AddBox(Transform(P(corbel.x, kWallHeight - 2.75f, corbel.y), {0.45f, 0.7f, 0.4f}, yaw), Lit(shade * 1.08f));
        }
    };
    wall({-H, H}, {H, H}, {0.0f, 1.0f});
    wall({-H, -H}, {-H, H}, {-1.0f, 0.0f});
    wall({H, -H}, {H, H}, {1.0f, 0.0f});
    wall({-H, -H}, {-kGate, -H}, {0.0f, -1.0f});
    wall({kGate, -H}, {H, -H}, {0.0f, -1.0f});

    // A round tower with a tall blue roof, a gold finial and a pennant.
    auto tower = [&](glm::vec2 at, float radius, float height) {
        m_mb.AddCylinder(Transform(P(at.x, height * 0.5f - 0.5f, at.y), {radius * 2.0f, height + 1.0f, radius * 2.0f}), 18, stone());
        m_collision.AddCylinder({c.x + at.x, c.y + at.y}, radius, g - 1.0f, g + height);
        parts::TowerStonework(*this, P(at.x, 0.0f, at.y), radius, height, kLimestone * 0.92f);
        m_mb.AddCylinder(Transform(P(at.x, height + 0.4f, at.y), {radius * 2.3f, 0.8f, radius * 2.3f}), 18, stone());
        for (int i = 0; i < 10; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 10.0f;
            m_mb.AddBox(Transform(P(at.x + std::cos(a) * radius * 1.05f, height + 1.35f, at.y + std::sin(a) * radius * 1.05f), {0.9f, 1.1f, 0.6f},
                std::atan2(-std::cos(a), -std::sin(a))), stone());
        }
        const float roof = radius * 2.2f;
        parts::ConeRoof(*this, P(at.x, height + 0.8f, at.y), radius * 1.2f, roof, Lit(kRoof * R(0.9f, 1.1f)));
        const float top = height + 0.8f + roof;
        m_mb.AddSphere(Transform(P(at.x, top + 0.2f, at.y), glm::vec3(0.45f)), 4, 6, Lit(kGold));
        Beam(P(at.x, top + 0.2f, at.y), P(at.x, top + 2.6f, at.y), 0.08f, Lit(kGold));
        m_mb.AddBox(Transform(P(at.x + 0.75f, top + 2.2f, at.y), {1.4f, 0.6f, 0.05f}, R(-0.4f, 0.4f)), Lit(kRoyalBlue));
        // Arrow slits, lit from within.
        for (int i = 0; i < 3; ++i) {
            const float a = R(0.0f, 2.0f * kPi);
            m_mb.AddBox(Transform(P(at.x + std::cos(a) * (radius - 0.02f), height * R(0.4f, 0.8f), at.y + std::sin(a) * (radius - 0.02f)), {0.25f, 0.9f, 0.1f},
                std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f), Glow(kWindow * 0.6f));
        }
    };
    for (const glm::vec2 corner : {glm::vec2(-H, -H), glm::vec2(H, -H), glm::vec2(-H, H), glm::vec2(H, H)}) tower(corner, 4.2f, 15.0f);
    // The gatehouse: two towers either side of the gate, a passage over it, the portcullis drawn up.
    tower({-kGate - 2.6f, -H}, 3.0f, 12.5f);
    tower({kGate + 2.6f, -H}, 3.0f, 12.5f);
    SolidBox(P(0.0f, 8.6f, -H), {kGate * 2.0f + 0.4f, 4.2f, kThick + 0.6f}, stone());
    m_mb.AddBox(P(0.0f, 6.35f, -H), {kGate * 2.0f, 0.5f, kThick + 0.7f}, Lit(kGold * 0.7f));
    for (float x = -kGate + 0.5f; x < kGate; x += 0.7f) m_mb.AddBox(P(x, 7.2f, -H + 0.2f), {0.09f, 1.6f, 0.09f}, Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
    // Banners of the royal house either side of the gate, and a gold crest over it.
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec3 top = P(side * (kGate + 7.5f), kWallHeight - 0.6f, -H - kThick * 0.5f - 0.08f);
        m_mb.AddBox(top - glm::vec3(0.0f, 2.6f, 0.0f), {1.7f, 5.2f, 0.06f}, Lit(kRoyalBlue));
        m_mb.AddBox(Transform(top - glm::vec3(0.0f, 2.0f, 0.05f), {0.7f, 0.7f, 0.05f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kGold));
        m_mb.AddBox(top - glm::vec3(0.0f, 5.3f, 0.0f), {1.7f, 0.2f, 0.07f}, Lit(kGold));
        WarmLight(P(side * (kGate + 1.0f), 3.2f, -H - kThick * 0.5f - 0.6f), 0.9f, 10.0f);
        m_mb.AddBox(P(side * (kGate + 1.0f), 3.2f, -H - kThick * 0.5f - 0.25f), {0.3f, 0.45f, 0.3f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
    }
    m_mb.AddSphere(Transform(P(0.0f, 9.4f, -H - kThick * 0.5f - 0.35f), {1.3f, 1.3f, 0.3f}), 4, 8, Lit(kGold));

    // The courtyard: pale flagstones, a broad walk from the gate to the keep, and a fountain.
    m_mb.AddBox(P(0.0f, 0.02f, 0.0f), {H * 2.0f - kThick, 0.08f, H * 2.0f - kThick}, Lit(glm::vec3(0.27f, 0.26f, 0.23f)));
    for (float z = -H + 1.5f; z < -8.0f; z += 1.6f) {
        for (float x = -2.4f; x <= 2.4f; x += 1.6f) m_mb.AddBox(P(x + R(-0.05f, 0.05f), 0.07f, z), {1.5f, 0.06f, 1.5f}, Lit(kLimestone * R(0.75f, 0.95f)));
    }
    {
        const glm::vec3 f = P(9.5f, 0.0f, -12.0f);
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 0.35f, 0), {5.0f, 0.7f, 5.0f}), 16, stone());
        m_collision.AddCylinder({f.x, f.z}, 2.5f, f.y - 0.5f, f.y + 0.7f);
        m_mb.AddDisc(f + glm::vec3(0, 0.62f, 0), 2.25f, 16, Lit(glm::vec3(0.05f, 0.14f, 0.2f)));
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 1.3f, 0), {0.5f, 1.6f, 0.5f}), 8, stone());
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 2.15f, 0), {1.6f, 0.2f, 1.6f}), 12, stone());
        m_mb.AddSphere(Transform(f + glm::vec3(0, 2.45f, 0), glm::vec3(0.4f)), 4, 6, Lit(kGold));
    }
    for (const float x : {-14.0f, 15.0f}) {
        const glm::vec3 base = P(x, 0.0f, 12.0f);
        BroadleafTree(base, R(6.0f, 7.5f));
    }

    // The keep: a great hall with a steep blue roof, turrets at its corners and a tall tower rising from its middle.
    const glm::vec2 keep{0.0f, 6.0f};
    const glm::vec2 half{10.0f, 8.0f};
    constexpr float kKeepHeight = 16.0f;
    SolidBox(P(keep.x, kKeepHeight * 0.5f - 0.5f, keep.y), {half.x * 2.0f, kKeepHeight + 1.0f, half.y * 2.0f}, stone());
    m_mb.AddBox(P(keep.x, kKeepHeight - 0.2f, keep.y), {half.x * 2.0f + 0.6f, 0.5f, half.y * 2.0f + 0.6f}, stone());
    parts::Frame(*this, P(keep.x, 0.0f, keep.y), 0.0f).HipRoof(half.x, half.y, kKeepHeight, 7.0f, Lit(kRoof));
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            const glm::vec3 t = P(keep.x + sx * half.x, 0.0f, keep.y + sz * half.y);
            m_mb.AddCylinder(Transform(t + glm::vec3(0, 10.0f, 0), {3.6f, 20.0f, 3.6f}), 12, stone());
            parts::TowerStonework(*this, t, 1.8f, 20.0f, kLimestone * 0.92f);
            m_mb.AddCylinder(Transform(t + glm::vec3(0, 20.1f, 0), {4.2f, 0.4f, 4.2f}), 14, Lit(kLimestone * 0.9f));
            parts::ConeRoof(*this, t + glm::vec3(0, 20.0f, 0), 2.2f, 6.0f, Lit(kRoof), 14);
            m_mb.AddSphere(Transform(t + glm::vec3(0, 26.2f, 0), glm::vec3(0.35f)), 4, 6, Lit(kGold));
        }
    }
    {
        const glm::vec3 t = P(keep.x, 0.0f, keep.y + 1.5f);
        m_mb.AddCylinder(Transform(t + glm::vec3(0, 19.0f, 0), {7.0f, 12.0f, 7.0f}), 16, stone());
        m_mb.AddCylinder(Transform(t + glm::vec3(0, 25.3f, 0), {7.8f, 0.7f, 7.8f}), 16, stone());
        parts::TowerStonework(*this, t + glm::vec3(0, 13.0f, 0), 3.5f, 12.0f, kLimestone * 0.92f);
        parts::ConeRoof(*this, t + glm::vec3(0, 25.5f, 0), 4.1f, 11.0f, Lit(kRoof));
        Beam(t + glm::vec3(0, 36.4f, 0), t + glm::vec3(0, 41.0f, 0), 0.1f, Lit(kGold));
        m_mb.AddBox(Transform(t + glm::vec3(1.6f, 40.0f, 0), {3.0f, 1.5f, 0.06f}, 0.15f), Lit(kRoyalBlue));
        m_mb.AddBox(Transform(t + glm::vec3(1.6f, 40.0f, 0.04f), {0.6f, 0.6f, 0.05f}, 0.15f, 0.0f, kPi * 0.25f), Lit(kGold));
        for (int i = 0; i < 6; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
            m_mb.AddBox(Transform(t + glm::vec3(std::cos(a) * 3.5f, 21.0f, std::sin(a) * 3.5f), {0.5f, 1.6f, 0.12f}, std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f),
                Glow(kWindow * 0.7f));
        }
    }
    // Its front, facing the gate: tall lit windows, the great door in a gold-trimmed arch, steps up to it.
    const float front = keep.y - half.y;
    for (int row = 0; row < 2; ++row) {
        for (const float x : {-7.0f, -4.0f, 4.0f, 7.0f}) {
            m_mb.AddBox(P(x, 5.0f + row * 5.0f, front - 0.05f), {1.1f, 2.6f, 0.12f}, Glow(kWindow * (row == 0 ? 0.8f : 0.6f)));
            m_mb.AddBox(P(x, 6.45f + row * 5.0f, front - 0.1f), {1.5f, 0.3f, 0.2f}, stone());
        }
    }
    m_mb.AddBox(P(0.0f, 2.8f, front - 0.08f), {3.2f, 5.0f, 0.15f}, Lit(glm::vec3(0.16f, 0.09f, 0.05f)));
    m_mb.AddBox(P(0.0f, 5.5f, front - 0.15f), {4.0f, 0.5f, 0.25f}, Lit(kGold));
    for (const float x : {-1.9f, 1.9f}) m_mb.AddBox(P(x, 2.8f, front - 0.15f), {0.35f, 5.4f, 0.25f}, Lit(kGold));
    m_mb.AddBox(P(0.0f, 8.0f, front - 0.1f), {1.6f, 1.6f, 0.2f}, Glow(glm::vec3(0.5f, 0.7f, 1.4f))); // a round window of blue glass
    for (int s = 0; s < 3; ++s) {
        const float depth = 1.0f;
        SolidBox(P(0.0f, 0.15f + s * 0.3f, front - 3.5f + s * depth + depth * 0.5f), {7.0f - s, 0.3f + s * 0.6f, depth}, stone());
    }
    for (const float side : {-1.0f, 1.0f}) {
        m_mb.AddBox(P(side * 3.4f, 1.2f, front - 2.2f), {0.5f, 2.4f, 0.5f}, stone());
        m_mb.AddBox(P(side * 3.4f, 2.6f, front - 2.2f), {0.4f, 0.5f, 0.4f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
        WarmLight(P(side * 3.4f, 2.8f, front - 2.4f), 0.8f, 9.0f);
    }

    // The keep's other faces: tall windows on the sides and back, buttresses between, battlements round the roof.
    for (const float side : {-1.0f, 1.0f}) {
        for (float z = keep.y - half.y + 2.5f; z < keep.y + half.y - 1.5f; z += 3.2f) {
            for (int row = 0; row < 2; ++row) m_mb.AddBox(P(side * (half.x + 0.05f), 5.0f + row * 5.0f, z), {0.12f, 2.6f, 1.0f}, Glow(kWindow * (row == 0 ? 0.7f : 0.55f)));
            m_mb.AddBox(P(side * (half.x + 0.5f), 5.0f, z + 1.6f), {1.0f, 10.0f, 0.9f}, stone());
        }
    }
    for (float x = -7.0f; x <= 7.0f; x += 3.5f) {
        for (int row = 0; row < 2; ++row) m_mb.AddBox(P(x, 5.0f + row * 5.0f, keep.y + half.y + 0.05f), {1.0f, 2.6f, 0.12f}, Glow(kWindow * 0.55f));
    }
    for (float x = -half.x + 0.5f; x <= half.x - 0.4f; x += 1.6f) {
        for (const float z : {keep.y - half.y - 0.15f, keep.y + half.y + 0.15f}) m_mb.AddBox(P(x, kKeepHeight + 0.65f, z), {0.8f, 0.8f, 0.4f}, stone());
    }
    for (float z = keep.y - half.y + 0.5f; z <= keep.y + half.y - 0.4f; z += 1.6f) {
        for (const float x : {-half.x - 0.15f, half.x + 0.15f}) m_mb.AddBox(P(x, kKeepHeight + 0.65f, z), {0.4f, 0.8f, 0.8f}, stone());
    }

    // Square towers halfway along the side and back walls, with their own little roofs.
    for (const glm::vec2 mid : {glm::vec2(-H, 0.0f), glm::vec2(H, 0.0f), glm::vec2(0.0f, H)}) {
        SolidBox(P(mid.x, 6.5f, mid.y), {5.0f, 13.0f, 5.0f}, stone());
        m_mb.AddBox(P(mid.x, 13.3f, mid.y), {5.6f, 0.6f, 5.6f}, stone());
        parts::PyramidRoof(*this, P(mid.x, 13.6f, mid.y), 6.4f / 2.84f, 6.4f / 2.84f, 4.0f, Lit(kRoof));
        m_mb.AddBox(P(mid.x + (mid.x > 0.0f ? 2.55f : mid.x < 0.0f ? -2.55f : 0.0f), 9.0f, mid.y + (mid.y > 0.0f ? 2.55f : 0.0f)), {mid.x == 0.0f ? 0.8f : 0.1f, 1.4f, mid.x == 0.0f ? 0.1f : 0.8f},
            Glow(kWindow * 0.6f));
    }
    // Banners hung down the inside of the curtain walls.
    for (float x = -H + 6.0f; x < H - 4.0f; x += 8.0f) {
        if (std::abs(x) < 6.0f) continue;
        m_mb.AddBox(P(x, kWallHeight - 2.8f, H - kThick * 0.5f - 0.06f), {1.4f, 4.0f, 0.05f}, Lit(kRoyalBlue));
        m_mb.AddBox(Transform(P(x, kWallHeight - 2.4f, H - kThick * 0.5f - 0.1f), {0.5f, 0.5f, 0.05f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kGold));
    }

    // In the courtyard: the royal stables along the west wall, the guards' barracks along the east, dummies to train on
    // by the gate, a well and flower beds in the garden behind the keep.
    city::Stables(*this, P(-18.3f, 0.0f, -9.5f), kPi * 0.5f);
    city::Barracks(*this, P(18.0f, 0.0f, 4.0f), -kPi * 0.5f, 7.5f);
    for (int i = 0; i < 3; ++i) {
        const glm::vec3 d = P(-7.5f - static_cast<float>(i) * 2.2f, 0.0f, -19.5f);
        const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.20f, 0.11f)), straw = Lit(glm::vec3(0.55f, 0.45f, 0.20f));
        Beam(d, d + glm::vec3(0.0f, 2.1f, 0.0f), 0.12f, wood);
        m_mb.AddBox(d + glm::vec3(0.0f, 1.5f, 0.0f), {0.55f, 0.9f, 0.4f}, straw);
        m_mb.AddSphere(Transform(d + glm::vec3(0.0f, 2.2f, 0.0f), glm::vec3(0.4f)), 3, 6, straw);
        m_mb.AddBox(d + glm::vec3(0.0f, 1.75f, 0.0f), {1.4f, 0.12f, 0.12f}, wood);
    }
    Well(P(-5.0f, 0.0f, 18.5f));
    for (const float x : {4.0f, 9.0f}) {
        m_mb.AddBox(P(x, 0.2f, 18.0f), {3.6f, 0.4f, 1.6f}, Lit(glm::vec3(0.25f, 0.16f, 0.09f)));
        for (int i = 0; i < 8; ++i) {
            m_mb.AddSphere(Transform(P(x + R(-1.5f, 1.5f), 0.55f, 18.0f + R(-0.6f, 0.6f)), glm::vec3(0.35f)), 3, 5,
                Lit(Chance(0.5f) ? glm::vec3(0.6f, 0.08f, 0.12f) : glm::vec3(0.65f, 0.5f, 0.08f)));
        }
    }

    // The outer wall round the hilltop, lower than the curtain, its towers every so often and a gate where the path
    // comes up; the path's last stretch runs through it to the castle gate.
    {
        constexpr float kR = 38.5f, kOuterHeight = 6.0f, kOuterThick = 1.8f;
        const float gateAngle = std::atan2(-38.0f, 5.0f); // where the path comes over the top
        constexpr float kGap = 0.16f;                       // radians either side of it
        constexpr int kSegments = 48;
        auto angleOff = [&](float a) { return std::abs(std::remainder(a - gateAngle, 2.0f * kPi)); };
        for (int i = 0; i < kSegments; ++i) {
            const float a0 = 2.0f * kPi * static_cast<float>(i) / kSegments, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kSegments;
            const float am = (a0 + a1) * 0.5f;
            if (angleOff(am) < kGap) continue;
            const glm::vec2 p0(std::cos(a0) * kR, std::sin(a0) * kR), p1(std::cos(a1) * kR, std::sin(a1) * kR), mid = (p0 + p1) * 0.5f;
            const glm::vec2 out = glm::normalize(mid);
            const float yaw = std::atan2(-(p1 - p0).y, (p1 - p0).x);
            const float len = glm::distance(p0, p1) + 0.2f;
            SolidBox(P(mid.x, kOuterHeight * 0.5f - 2.0f, mid.y), {len, kOuterHeight + 4.0f, kOuterThick}, stone(), yaw);
            m_mb.AddBox(Transform(P(mid.x + out.x * 0.5f, kOuterHeight + 0.5f, mid.y + out.y * 0.5f), {1.0f, 1.0f, 0.5f}, yaw), stone());
            if (i % 6 == 3 && angleOff(am) > kGap + 0.25f) {
                const glm::vec3 t = P(mid.x, 0.0f, mid.y);
                m_mb.AddCylinder(Transform(t + glm::vec3(0.0f, 3.5f, 0.0f), {5.6f, 11.0f, 5.6f}), 14, stone());
                m_collision.AddCylinder({t.x, t.z}, 2.8f, t.y - 2.0f, t.y + 9.0f);
                parts::ConeRoof(*this, t + glm::vec3(0.0f, 9.0f, 0.0f), 3.2f, 4.4f, Lit(kRoof * R(0.9f, 1.1f)), 14);
                m_mb.AddBox(Transform(t + glm::vec3(out.x * 2.8f, 5.0f, out.y * 2.8f), {0.25f, 0.9f, 0.1f}, std::atan2(out.x, out.y)), Glow(kWindow * 0.6f));
            }
        }
        // The gatehouse: a tower either side of the gap, an arch over it, banners.
        for (const float s : {-1.0f, 1.0f}) {
            const float a = gateAngle + s * (kGap + 0.06f);
            const glm::vec3 t = P(std::cos(a) * kR, 0.0f, std::sin(a) * kR);
            m_mb.AddCylinder(Transform(t + glm::vec3(0.0f, 4.0f, 0.0f), {5.0f, 12.0f, 5.0f}), 14, stone());
            m_collision.AddCylinder({t.x, t.z}, 2.5f, t.y - 2.0f, t.y + 10.0f);
            parts::ConeRoof(*this, t + glm::vec3(0.0f, 10.0f, 0.0f), 2.9f, 4.0f, Lit(kRoof), 14);
            Beam(t + glm::vec3(0.0f, 14.0f, 0.0f), t + glm::vec3(0.0f, 16.4f, 0.0f), 0.07f, Lit(kGold));
            m_mb.AddBox(Transform(t + glm::vec3(0.7f, 16.0f, 0.0f), {1.4f, 0.6f, 0.05f}, R(-0.4f, 0.4f)), Lit(kRoyalBlue));
        }
        const glm::vec3 g0 = P(std::cos(gateAngle) * kR, 0.0f, std::sin(gateAngle) * kR);
        const glm::vec2 out(std::cos(gateAngle), std::sin(gateAngle));
        m_mb.AddBox(Transform(g0 + glm::vec3(0.0f, 7.0f, 0.0f), {kR * 2.0f * kGap * 1.25f, 2.0f, kOuterThick + 0.4f}, std::atan2(-out.x, -out.y)), stone());
        m_mb.AddBox(Transform(g0 + glm::vec3(out.x * 1.2f, 6.2f, out.y * 1.2f), {1.0f, 1.0f, 0.1f}, std::atan2(out.x, out.y), 0.0f, kPi * 0.25f), Lit(kGold));
    }
}

} // namespace mv
