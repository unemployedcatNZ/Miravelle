#include "world/mainland/Whisperwood.h"

#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// The forest itself.
namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kBark{0.10f, 0.075f, 0.06f};

// A cluster of glowing mushrooms.
void Mushrooms(PropBuilder& b, glm::vec2 p)
{
    static const glm::vec3 kCaps[] = {kCyan, kViolet, kAmber, {0.6f, 1.4f, 2.2f}};
    const glm::vec3 cap = kCaps[static_cast<int>(b.R(0.0f, 3.99f))] * b.R(0.6f, 1.0f);
    const int n = 2 + static_cast<int>(b.R(0.0f, 3.99f));
    for (int i = 0; i < n; ++i) {
        const glm::vec2 q = p + glm::vec2(b.R(-0.5f, 0.5f), b.R(-0.5f, 0.5f));
        const float h = b.R(0.12f, 0.45f), r = h * b.R(0.5f, 0.9f);
        const glm::vec3 g = At(q);
        // A pale stem swelling at its foot, a domed glowing cap with a frilled rim of gills beneath, and paler spots.
        b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, h * 0.5f, 0.0f), {r * 0.4f, h, r * 0.4f}), 10, 0.7f, Lit(glm::vec3(0.62f, 0.58f, 0.5f)));
        b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0.0f, h + r * 0.08f, 0.0f), {r * 1.6f, r * 0.7f, r * 1.6f}), 6, 12, Glow(cap));
        b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, h - r * 0.08f, 0.0f), {r * 1.5f, r * 0.1f, r * 1.5f}), 12, 0.5f, Glow(cap * 0.45f));
        for (int k = 0; k < 4; ++k) {
            const float a = static_cast<float>(k) * 1.7f + h * 20.0f;
            b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(std::cos(a) * r * 0.42f, h + r * 0.33f, std::sin(a) * r * 0.42f), glm::vec3(r * 0.18f, r * 0.06f, r * 0.18f)), 4, 6,
                Glow(glm::mix(cap, glm::vec3(2.0f), 0.5f)));
        }
    }
}

// One of the great old trees: a massive trunk on spreading roots, a dark, heavy crown, moss hanging from it and
// glowing fungus shelved up the bark.
void AncientTree(PropBuilder& b, glm::vec2 p)
{
    const glm::vec3 g = At(p, -0.3f);
    const float r = b.R(0.9f, 1.5f), h = b.R(10.0f, 15.0f);
    const glm::vec4 bark = Lit(kBark * b.R(0.8f, 1.2f));
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, h * 0.5f, 0.0f), {r * 2.0f, h, r * 2.0f}, b.R(0.0f, kPi)), 9, bark);
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 1.0f, 0.0f), {r * 3.4f, 2.0f, r * 3.4f}), 9, bark); // the flare at its foot
    for (int i = 0; i < 5; ++i) {
        const float a = static_cast<float>(i) / 5.0f * 2.0f * kPi + b.R(-0.3f, 0.3f);
        const glm::vec2 d(std::cos(a), std::sin(a));
        b.Log(g + glm::vec3(d.x * r * 0.6f, 0.9f, d.y * r * 0.6f), At(p + d * (r + b.R(1.6f, 2.6f)), -0.1f), r * 0.28f, bark, 6);
    }
    b.Collision().AddCylinder(p, r + 0.2f, g.y - 0.5f, g.y + h);
    // Boughs and the crown.
    const glm::vec4 leaf = Lit(glm::vec3(0.03f, 0.10f, 0.08f) * b.R(0.8f, 1.3f));
    for (int i = 0; i < 4; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), out = b.R(2.0f, 4.5f);
        const glm::vec3 c = g + glm::vec3(std::cos(a) * out, h + b.R(-2.0f, 2.0f), std::sin(a) * out);
        b.Log(g + glm::vec3(0.0f, h - 2.5f, 0.0f), c, r * 0.3f, bark, 6);
        Crown(b, Transform(c, glm::vec3(b.R(5.5f, 8.0f), b.R(3.5f, 5.0f), b.R(5.5f, 8.0f)), b.R(0.0f, kPi)), leaf);
        // Moss hanging down from the bough.
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 m = c + glm::vec3(b.R(-2.0f, 2.0f), -b.R(1.5f, 2.5f), b.R(-2.0f, 2.0f));
            b.Mesh().AddBox(Transform(m, {0.12f, b.R(1.5f, 3.0f), 0.12f}), Lit(glm::vec3(0.16f, 0.2f, 0.1f)));
        }
    }
    Crown(b, Transform(g + glm::vec3(0.0f, h + 2.5f, 0.0f), glm::vec3(b.R(8.0f, 11.0f), b.R(5.0f, 7.0f), b.R(8.0f, 11.0f))), leaf);
    // Fungus shelving up the trunk, glowing faintly.
    const glm::vec3 shelf = b.Chance(0.5f) ? kCyan : kAmber;
    for (int i = 0; i < 4; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), y = b.R(1.0f, h * 0.6f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(std::cos(a) * r, y, std::sin(a) * r), {0.7f, 0.1f, 0.7f}), 6, Glow(shelf * 0.6f));
    }
}

} // namespace

void Whisperwood(PropBuilder& b)
{
    const auto clearOfGuild = [](glm::vec2 p, float margin) { return glm::distance(p, kGuild) > kGuildRadius + margin; };

    // The trees: tall pines, broadleaves, and every so often one of the great old trees.
    for (int i = 0; i < 9000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * (kWoodsRadius + 40.0f);
        const glm::vec2 p = kWoods + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float woods = WoodsAt(p.x, p.y);
        if (woods < 0.25f || !b.Chance(0.22f * woods) || HeadlandCoastDistance(p.x, p.y) < 7.0f) continue;
        const float trail = TrailDistance(p.x, p.y);
        if (trail < 5.0f || !clearOfGuild(p, 3.0f)) continue;
        const float kind = b.R(0.0f, 1.0f);
        if (kind < 0.12f && trail > 9.0f && clearOfGuild(p, 8.0f)) {
            AncientTree(b, p);
        } else if (kind < 0.7f) {
            b.PineTree(At(p), b.R(11.0f, 20.0f));
        } else {
            b.BroadleafTree(At(p), b.R(8.0f, 13.0f));
        }
    }
    // The floor: ferns, mossy stones, fallen trunks, fungus glowing in the shade.
    for (int i = 0; i < 4500; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * (kWoodsRadius + 30.0f);
        const glm::vec2 p = kWoods + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float woods = WoodsAt(p.x, p.y);
        if (woods < 0.3f || HeadlandCoastDistance(p.x, p.y) < 5.0f || !clearOfGuild(p, 1.0f)) continue;
        const float trail = TrailDistance(p.x, p.y);
        const float roll = b.R(0.0f, 1.0f);
        if (roll < 0.45f) {
            if (trail > 3.0f) b.Bush(At(p), b.R(0.5f, 1.2f));
        } else if (roll < 0.62f) {
            if (trail > 2.5f) Mushrooms(b, p);
        } else if (roll < 0.72f) {
            if (trail > 4.0f) b.Rock(At(p, 0.2f), b.R(0.5f, 1.6f), 0.0f, true);
        } else if (roll < 0.75f) {
            if (trail > 6.0f) {
                const float yaw = b.R(0.0f, kPi);
                const glm::vec2 dir(std::cos(yaw), std::sin(yaw));
                const float len = b.R(4.0f, 9.0f);
                const glm::vec2 e = p + dir * len;
                if (TrailDistance(e.x, e.y) > 4.0f) b.Log(At(p, 0.35f), At(e, 0.35f), b.R(0.3f, 0.5f), Lit(kBark * 1.4f + glm::vec3(0.02f, 0.05f, 0.01f)), 7);
            }
        } else if (roll < 0.83f) {
            // A wisp: a mote of light drifting in the air.
            static const glm::vec3 kWisps[] = {kCyan, kViolet, {1.6f, 1.8f, 1.2f}};
            const glm::vec3 c = kWisps[static_cast<int>(b.R(0.0f, 2.99f))];
            b.Mesh().AddSphere(Transform(At(p, b.R(1.0f, 5.5f)), glm::vec3(b.R(0.1f, 0.2f))), 3, 5, Glow(c * 1.4f));
        } else {
            b.GrassTuft(At(p));
        }
    }

    // Along the trail: crystal lamps by turns on either side, and now and then a runestone.
    float along = 0.0f, nextLamp = 30.0f, nextStone = 55.0f;
    float side = 1.0f;
    int lamp = 0;
    for (std::size_t i = 0; i + 1 < std::size(kTrail); ++i) {
        const glm::vec2 a = kTrail[i], c = kTrail[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 dir = (c - a) / len, across(dir.y, -dir.x);
        for (float t = 0.0f; t < len; t += 1.0f) {
            const glm::vec2 p = a + dir * t;
            const float d = along + t;
            if (WoodsAt(p.x, p.y) < 0.2f || !clearOfGuild(p, 4.0f)) continue;
            if (d >= nextLamp) {
                CrystalLamp(b, p + across * (side * 3.4f), lamp++ % 2 == 0);
                side = -side;
                nextLamp = d + 24.0f;
            }
            if (d >= nextStone) {
                const glm::vec2 q = p - across * (side * 4.6f);
                RuneStone(b, At(q), std::atan2(-across.x * side, -across.y * side), b.R(2.2f, 3.2f), b.Chance(0.5f) ? kCyan : kViolet);
                nextStone = d + 70.0f;
            }
        }
        along += len;
    }
    // Arches where the trail goes into the wood, and where it comes out into the Guild's clearing.
    Arch(b, kTrail[2] + glm::normalize(kTrail[3] - kTrail[2]) * 4.0f, glm::normalize(kTrail[3] - kTrail[2]), 3.2f, 5.5f);
    Arch(b, kTrail[8] + glm::normalize(kTrail[9] - kTrail[8]) * 6.0f, glm::normalize(kTrail[9] - kTrail[8]), 3.2f, 6.0f);
}

} // namespace mv::wood
