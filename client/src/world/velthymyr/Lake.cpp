// The lake in the east woods, down the left fork of the forest path: still dark water in a hollow among the trees,
// edged with reeds and bulrushes, lily pads in the shallows, a wooden jetty running out into it with a rowing boat
// tied alongside, and the fisherman's hut on the shore with its fire, drying rack and nets. Part of PropBuilder.

#include "world/props/PropBuilder.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
float YawAlong(glm::vec2 dir) { return std::atan2(-dir.y, dir.x); }

const glm::vec3 kWater{0.035f, 0.075f, 0.085f};
const glm::vec3 kDeepWater{0.02f, 0.045f, 0.06f};
const glm::vec3 kReed{0.16f, 0.17f, 0.07f};
const glm::vec3 kReedDry{0.27f, 0.23f, 0.12f};
const glm::vec3 kBulrush{0.16f, 0.09f, 0.04f};
const glm::vec3 kLily{0.06f, 0.14f, 0.05f};
const glm::vec3 kPlank{0.27f, 0.19f, 0.11f};
const glm::vec3 kWetWood{0.15f, 0.10f, 0.06f};
const glm::vec3 kRope{0.45f, 0.38f, 0.24f};
const glm::vec3 kFish{0.42f, 0.44f, 0.46f};
const glm::vec3 kNet{0.30f, 0.27f, 0.2f};

float Ground(float x, float z) { return TerrainHeight(x, z); }

// How far a point is from the jetty's line (so reeds, stones and the bank's posts keep clear of it).
float FromJetty(glm::vec2 p)
{
    const glm::vec2 ab = kJettyEnd - kJettyStart;
    const float t = std::clamp(glm::dot(p - kJettyStart, ab) / glm::dot(ab, ab), -0.2f, 1.15f);
    return glm::length(p - (kJettyStart + ab * t));
}

} // namespace

void PropBuilder::Lake()
{
    const float level = LakeWaterLevel();
    const glm::vec2 c = kLakeCenter;
    auto ring = [&](float angle, float radius) { return c + glm::vec2(std::cos(angle), std::sin(angle)) * radius; };

    // The water: dark and still, darker over the deep middle, with a few glints of the low sun on it.
    m_mb.AddDisc({c.x, level, c.y}, kLakeRadius + 1.8f, 64, OpenWater(kWater));
    m_mb.AddDisc({c.x + 1.0f, level + 0.004f, c.y + 0.5f}, kLakeRadius * 0.62f, 40, OpenWater(kDeepWater));
    for (int i = 0; i < 40; ++i) {
        const glm::vec2 p = ring(R(0.0f, 2.0f * kPi), R(2.0f, kLakeRadius - 2.0f));
        m_mb.AddBox(Transform({p.x, level + 0.01f, p.y}, {R(0.3f, 0.9f), 0.01f, 0.05f}, R(-0.25f, 0.25f) + 0.6f), Glow(glm::vec3(0.55f, 0.45f, 0.32f) * R(0.4f, 0.9f)));
    }

    // Lily pads in clusters on the shallows, some with pale pink flowers.
    for (int cluster = 0; cluster < 7; ++cluster) {
        const float a = R(0.0f, 2.0f * kPi);
        const glm::vec2 centre = ring(a, R(kLakeRadius * 0.55f, kLakeRadius * 0.85f));
        if (FromJetty(centre) < 4.0f) continue;
        const int pads = static_cast<int>(R(5.0f, 11.0f));
        for (int i = 0; i < pads; ++i) {
            const glm::vec2 p = centre + glm::vec2(R(-2.2f, 2.2f), R(-2.2f, 2.2f));
            const float r = R(0.22f, 0.5f);
            m_mb.AddDisc({p.x, level + 0.02f + R(0.0f, 0.006f), p.y}, r, 9, Lit(kLily * R(0.8f, 1.3f)));
            if (Chance(0.18f)) {
                for (int k = 0; k < 4; ++k) {
                    m_mb.AddBox(Transform({p.x, level + 0.07f, p.y}, {0.06f, 0.08f, 0.16f}, k * kPi * 0.5f + 0.3f, 0.5f), Lit({0.78f, 0.55f, 0.6f}));
                }
                m_mb.AddBox({p.x, level + 0.1f, p.y}, {0.05f, 0.05f, 0.05f}, Lit({0.8f, 0.68f, 0.2f}));
            }
        }
    }

    // Reeds and bulrushes round the edge, thick in places and gone in others, standing in the shallows.
    for (int cluster = 0; cluster < 46; ++cluster) {
        const float a = R(0.0f, 2.0f * kPi);
        const glm::vec2 centre = ring(a, R(kLakeRadius - 2.6f, kLakeRadius + 0.8f));
        if (FromJetty(centre) < 3.0f || glm::distance(centre, kLakePath[3]) < 4.0f) continue;
        const int stems = static_cast<int>(R(7.0f, 16.0f));
        for (int i = 0; i < stems; ++i) {
            const glm::vec2 p = centre + glm::vec2(R(-0.9f, 0.9f), R(-0.9f, 0.9f));
            const float base = std::min(Ground(p.x, p.y), level) - 0.2f;
            const float h = R(0.9f, 1.9f);
            const glm::vec3 foot(p.x, base, p.y);
            const glm::vec3 top = foot + glm::vec3(R(-0.2f, 0.2f), h, R(-0.2f, 0.2f));
            m_mb.AddBox(Between(foot, top, 0.035f, 0.05f), Lit(glm::mix(kReed, kReedDry, R(0.0f, 0.7f))));
            if (Chance(0.22f)) m_mb.AddBox(Between(glm::mix(foot, top, 0.78f), glm::mix(foot, top, 0.92f), 0.08f, 0.08f), Lit(kBulrush));
        }
    }

    // Pebbles and stones along the shore.
    for (int i = 0; i < 34; ++i) {
        const glm::vec2 p = ring(R(0.0f, 2.0f * kPi), R(kLakeRadius - 0.5f, kLakeRadius + 2.8f));
        if (FromJetty(p) < 2.4f || glm::distance(p, kLakePath[3]) < 3.0f) continue;
        const float size = R(0.3f, 1.1f);
        Rock({p.x, Ground(p.x, p.y) + size * 0.1f, p.y}, size, 0.0f, false);
    }

    // Keeping you out of the deep water: a ring of unseen posts just inside the reeds (where it's knee deep), open
    // only where the jetty runs out over it.
    for (int i = 0; i < 70; ++i) {
        const glm::vec2 p = ring(2.0f * kPi * static_cast<float>(i) / 70.0f, kLakeRadius - 1.2f);
        if (FromJetty(p) < 1.9f) continue;
        m_collision.AddCylinder(p, 1.0f, level - 4.0f, level + 2.5f);
    }

    // The jetty: planks on posts, with a rail down each side and across the end.
    const glm::vec2 along = glm::normalize(kJettyEnd - kJettyStart);
    const glm::vec2 side(-along.y, along.x);
    const float length = glm::distance(kJettyStart, kJettyEnd) + 0.8f;
    const float deck = level + 0.42f; // low enough to step up onto from the bank
    const float yaw = YawAlong(along);
    for (float t = 0.0f; t < length; t += 0.42f) {
        const glm::vec2 p = kJettyStart + along * t;
        m_mb.AddBox(Transform({p.x, deck - 0.04f + R(-0.015f, 0.015f), p.y}, {0.36f, 0.08f, 2.3f + R(-0.1f, 0.1f)}, yaw + R(-0.03f, 0.03f)),
            Lit(kPlank * R(0.8f, 1.1f)));
    }
    for (float t = 0.0f; t <= length + 0.01f; t += length / 4.0f) {
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec2 p = kJettyStart + along * t + side * (1.15f * s);
            m_mb.AddBox(Transform({p.x, level - 0.6f, p.y}, {0.22f, 3.2f, 0.22f}, yaw), Lit(kWetWood));          // post, into the lake bed
            m_mb.AddBox(Transform({p.x, deck + 0.5f, p.y}, {0.14f, 1.0f, 0.14f}, yaw), Lit(kPlank * 0.85f)); // rail post
        }
    }
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec2 a = kJettyStart + side * (1.15f * s) + along * 1.0f, b = kJettyStart + along * length + side * (1.15f * s);
        m_mb.AddBox(Between({a.x, deck + 0.95f, a.y}, {b.x, deck + 0.95f, b.y}, 0.09f, 0.12f), Lit(kPlank * 0.9f));
        const glm::vec2 mid = (a + b) * 0.5f;
        m_collision.AddBox({mid.x, deck + 0.6f, mid.y}, {glm::distance(a, b), 1.2f, 0.25f}, yaw);
    }
    {
        const glm::vec2 a = kJettyStart + along * length + side * 1.15f, b = kJettyStart + along * length - side * 1.15f;
        m_mb.AddBox(Between({a.x, deck + 0.95f, a.y}, {b.x, deck + 0.95f, b.y}, 0.09f, 0.12f), Lit(kPlank * 0.9f));
        const glm::vec2 mid = (a + b) * 0.5f;
        m_collision.AddBox({mid.x, deck + 0.6f, mid.y}, {0.25f, 1.2f, 2.5f}, yaw);
    }
    // A broad step at its foot, so it's an easy climb from the path.
    {
        const glm::vec2 s = kJettyStart - along * 0.8f;
        m_mb.AddBox(Transform({s.x, deck - 0.45f, s.y}, {1.2f, 0.5f, 2.2f}, yaw), Lit(kWetWood));
        m_collision.AddBox({s.x, deck - 0.45f, s.y}, {1.2f, 0.5f, 2.2f}, yaw);
    }
    // You walk on it: solid from the lake bed up to the planks.
    {
        const glm::vec2 mid = kJettyStart + along * (length * 0.5f);
        m_collision.AddBox({mid.x, (deck + level - 3.0f) * 0.5f, mid.y}, {length, deck - (level - 3.0f), 2.3f}, yaw);
    }
    // Things on the jetty: a bucket of the day's catch, a coil of rope, a spare rod against the rail.
    {
        const glm::vec2 bucket = kJettyStart + along * (length - 2.2f) - side * 0.6f;
        m_mb.AddCylinder(Transform({bucket.x, deck + 0.22f, bucket.y}, {0.42f, 0.44f, 0.42f}), 10, Lit(kWetWood));
        m_mb.AddDisc({bucket.x, deck + 0.42f, bucket.y}, 0.18f, 10, StillWater(kWater * 1.5f));
        for (int i = 0; i < 3; ++i) {
            m_mb.AddBox(Transform({bucket.x + R(-0.08f, 0.08f), deck + 0.44f + i * 0.02f, bucket.y + R(-0.08f, 0.08f)}, {0.26f, 0.04f, 0.07f}, R(0.0f, kPi)),
                Lit(kFish));
        }
        const glm::vec2 coil = kJettyStart + along * 2.0f + side * 0.6f;
        m_mb.AddCylinder(Transform({coil.x, deck + 0.05f, coil.y}, {0.5f, 0.1f, 0.5f}), 10, Lit(kRope));
        const glm::vec2 rod = kJettyStart + along * 4.0f - side * 1.0f;
        m_mb.AddBox(Between({rod.x, deck, rod.y}, glm::vec3(rod.x, deck + 2.4f, rod.y) + glm::vec3(along.x, 0.0f, along.y) * 0.5f, 0.035f, 0.035f),
            Lit({0.36f, 0.26f, 0.13f}));
    }

    // The rowing boat, tied alongside, riding low on the water.
    {
        const glm::vec2 b = kJettyStart + along * (length * 0.55f) + side * 2.4f;
        const float by = level + 0.12f;
        m_mb.AddBox(Transform({b.x, by, b.y}, {3.2f, 0.18f, 1.05f}, yaw), Lit(kWetWood));                                 // bottom
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec2 p = b + side * (0.55f * s);
            m_mb.AddBox(Transform({p.x, by + 0.25f, p.y}, {3.2f, 0.42f, 0.09f}, yaw, 0.0f, 0.18f * s), Lit(kPlank * 0.8f)); // sides
        }
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec2 p = b + along * (1.75f * s);
            m_mb.AddBox(Transform({p.x, by + 0.28f, p.y}, {0.5f, 0.4f, 0.9f}, yaw + kPi * 0.25f), Lit(kPlank * 0.75f)); // bow and stern
        }
        m_mb.AddBox(Transform({b.x, by + 0.3f, b.y}, {0.3f, 0.06f, 1.1f}, yaw), Lit(kPlank));                             // seat
        for (const float s : {-1.0f, 1.0f}) {                                                                                 // oars, shipped
            const glm::vec2 p = b + side * (0.35f * s);
            m_mb.AddBox(Transform({p.x, by + 0.38f, p.y}, {2.6f, 0.05f, 0.1f}, yaw + 0.08f * s), Lit(kPlank * 1.1f));
        }
        const glm::vec2 post = kJettyStart + along * (length * 0.5f) + side * 1.15f;
        m_mb.AddBox(Between({post.x, deck + 0.3f, post.y}, {b.x + along.x * 1.6f, by + 0.35f, b.y + along.y * 1.6f}, 0.03f, 0.03f), Lit(kRope));
    }

    // The fisherman's hut on the bank, off to the right of the path as you come down, with its fire and gear.
    const glm::vec2 hut = FishermansHut();
    const glm::vec2 toLake = glm::normalize(c - hut);
    House({hut.x, Ground(hut.x, hut.y), hut.y}, std::atan2(toLake.x, toLake.y), 4.6f, 3.8f, HouseState::Intact);
    const glm::vec2 fire = FishermansFire();
    Fire({fire.x, Ground(fire.x, fire.y), fire.y}, 0.6f, 10.0f);
    for (int i = 0; i < 8; ++i) { // stones round the fire
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f;
        const glm::vec2 p = fire + glm::vec2(std::cos(a), std::sin(a)) * 0.75f;
        m_mb.AddBox(Transform({p.x, Ground(p.x, p.y) + 0.08f, p.y}, {0.28f, 0.2f, 0.22f}, a), Lit(glm::vec3(0.25f, 0.24f, 0.23f) * R(0.8f, 1.1f)));
    }
    for (const float s : {-1.0f, 1.0f}) { // log seats
        const glm::vec2 p = fire + glm::vec2(toLake.y, -toLake.x) * (1.9f * s);
        const glm::vec3 a(p.x - toLake.x * 0.7f, Ground(p.x, p.y) + 0.2f, p.y - toLake.y * 0.7f), b(p.x + toLake.x * 0.7f, Ground(p.x, p.y) + 0.2f, p.y + toLake.y * 0.7f);
        Log(a, b, 0.2f, WoodColor());
    }
    // A rack of fish drying beside the hut, and nets hung out on poles.
    {
        const glm::vec2 rack = hut + glm::vec2(toLake.y, -toLake.x) * 3.6f + toLake * 1.0f;
        const glm::vec2 across = glm::vec2(toLake.y, -toLake.x);
        const glm::vec2 a = rack - toLake * 1.0f, b = rack + toLake * 1.0f;
        const float g = Ground(rack.x, rack.y);
        for (const glm::vec2& p : {a, b}) Beam({p.x, g - 0.2f, p.y}, {p.x, g + 1.7f, p.y}, 0.1f, WoodColor());
        Beam({a.x, g + 1.6f, a.y}, {b.x, g + 1.6f, b.y}, 0.07f, WoodColor());
        for (int i = 0; i < 6; ++i) {
            const glm::vec2 p = glm::mix(a, b, (static_cast<float>(i) + 0.75f) / 6.5f);
            m_mb.AddBox(Transform({p.x, g + 1.32f, p.y}, {0.06f, 0.48f, 0.14f}, std::atan2(across.x, across.y)), Lit(kFish * R(0.8f, 1.1f)));
        }
        const glm::vec2 n1 = hut - glm::vec2(toLake.y, -toLake.x) * 3.4f, n2 = n1 + toLake * 2.6f;
        for (const glm::vec2& p : {n1, n2}) Beam({p.x, Ground(p.x, p.y) - 0.2f, p.y}, {p.x, Ground(p.x, p.y) + 2.0f, p.y}, 0.09f, WoodColor());
        const glm::vec2 m = (n1 + n2) * 0.5f;
        m_mb.AddBox(Transform({m.x, Ground(m.x, m.y) + 1.35f, m.y}, {2.4f, 1.2f, 0.03f}, YawAlong(toLake)), Lit(kNet));
        m_collision.AddCylinder(rack, 1.2f, g - 0.5f, g + 1.8f);
    }
    Barrel({hut.x + toLake.x * 2.6f - toLake.y * 1.9f, Ground(hut.x, hut.y), hut.y + toLake.y * 2.6f + toLake.x * 1.9f}, false);
    Crate({hut.x + toLake.x * 2.4f - toLake.y * 2.8f, Ground(hut.x, hut.y), hut.y + toLake.y * 2.4f + toLake.x * 2.8f}, 0.7f);

    // A lantern where the path comes down to the water.
    const glm::vec2 lamp = kLakePath[3] + glm::vec2(2.0f, -1.5f);
    Lantern({lamp.x, Ground(lamp.x, lamp.y), lamp.y}, 2.1f, true);
}

} // namespace mv
