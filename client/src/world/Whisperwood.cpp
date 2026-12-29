#include "BuildingParts.h"
#include "Whisperwood.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace mv::wood {

namespace {

using namespace mainland;

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }
glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, Ground(p.x, p.y) + up, p.y}; }

// The colours of the wood's magic.
const glm::vec3 kCyan{0.4f, 1.6f, 1.8f};
const glm::vec3 kViolet{1.1f, 0.5f, 2.0f};
const glm::vec3 kAmber{2.0f, 1.3f, 0.4f};
const glm::vec3 kWitchGreen{0.5f, 2.2f, 0.7f};
const glm::vec3 kBark{0.10f, 0.075f, 0.06f};
const glm::vec3 kMossStone{0.26f, 0.29f, 0.25f};

// A crystal: two cones base to base, standing on its point (or floating).
void Crystal(PropBuilder& b, const glm::vec3& center, float height, float width, const glm::vec3& glow, float yaw = 0.0f)
{
    b.Mesh().AddCone(Transform(center + glm::vec3(0.0f, height * 0.25f, 0.0f), {width, height * 0.5f, width}, yaw), 6, Glow(glow));
    b.Mesh().AddCone(Transform(center - glm::vec3(0.0f, height * 0.25f, 0.0f), {width, height * 0.5f, width}, yaw, kPi), 6, Glow(glow * 0.7f));
}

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
// A crown of leaves: a soft, smooth mass with clusters bulging from its edge, lit and fresh above and deep beneath.
// Shaped by its own numbers (from where it stands), so the wood is laid out as before.
void Crown(PropBuilder& b, const glm::mat4& shape, const glm::vec4& leaf)
{
    b.Mesh().AddSmoothSphere(shape, 6, 12, leaf);
    const glm::vec3 c(shape[3]);
    const glm::vec3 size(glm::length(glm::vec3(shape[0])), glm::length(glm::vec3(shape[1])), glm::length(glm::vec3(shape[2])));
    std::mt19937 own(static_cast<unsigned>(std::abs(c.x * 173.0f + c.z * 59.0f + c.y * 7.0f)));
    auto D = [&](float a, float z) { return std::uniform_real_distribution<float>(a, z)(own); };
    for (int k = 0; k < 7; ++k) {
        const float a = D(0.0f, 2.0f * kPi), up = D(-0.5f, 0.85f);
        const glm::vec3 dir = glm::normalize(glm::vec3(std::cos(a), up, std::sin(a)));
        const glm::vec3 at = c + dir * size * 0.4f;
        const float cs = D(0.3f, 0.42f);
        const glm::vec3 tint = up > 0.25f ? glm::vec3(1.45f, 1.4f, 1.1f) : (up < -0.2f ? glm::vec3(0.65f, 0.75f, 0.95f) : glm::vec3(1.0f));
        b.Mesh().AddSmoothSphere(Transform(at, size * glm::vec3(cs, cs * 0.8f, cs), D(0.0f, kPi)), 4, 8, Lit(glm::vec3(leaf) * tint * D(0.9f, 1.1f)));
    }
}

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

// A standing stone with runes cut into its face, glowing.
void RuneStone(PropBuilder& b, const glm::vec3& g, float yaw, float height, const glm::vec3& glow, bool solid = true)
{
    const float lean = b.R(-0.05f, 0.05f);
    const glm::vec4 stone = Lit(kMossStone * b.R(0.85f, 1.1f));
    b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, height * 0.5f - 0.3f, 0.0f), {1.1f, height, 0.6f}, yaw, lean), stone);
    b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, height - 0.25f, 0.0f), {1.2f, 0.35f, 0.7f}, yaw, lean), Lit(kMossStone * 0.8f));
    const glm::vec2 f(std::sin(yaw), std::cos(yaw));
    for (int i = 0; i < 4; ++i) {
        const float y = height * (0.25f + 0.17f * static_cast<float>(i));
        b.Mesh().AddBox(Transform(g + glm::vec3(f.x * 0.31f, y, f.y * 0.31f), {b.R(0.25f, 0.6f), 0.08f, 0.04f}, yaw, 0.0f, b.R(-0.5f, 0.5f)), Glow(glow));
    }
    if (solid) b.Collision().AddBox(g + glm::vec3(0.0f, height * 0.5f, 0.0f), {1.1f, height, 0.6f}, yaw);
}

// A lamp along the trail: a carved stone post with a crystal floating over it.
void CrystalLamp(PropBuilder& b, glm::vec2 p, bool light)
{
    const glm::vec3 g = At(p);
    b.SolidBox(g + glm::vec3(0.0f, 0.7f, 0.0f), {0.45f, 1.6f, 0.45f}, Lit(kMossStone));
    b.Mesh().AddBox(g + glm::vec3(0.0f, 1.55f, 0.0f), {0.7f, 0.15f, 0.7f}, Lit(kMossStone * 0.8f));
    Crystal(b, g + glm::vec3(0.0f, 2.2f, 0.0f), 0.8f, 0.35f, kCyan, b.R(0.0f, kPi));
    if (light) b.ColorLight(g + glm::vec3(0.0f, 2.4f, 0.0f), kCyan * 0.55f, 11.0f);
}

// An arch over the trail: two gnarled stone pillars, a lintel, vines, and a sigil glowing in the middle.
void Arch(PropBuilder& b, glm::vec2 c, glm::vec2 along, float halfWidth, float height)
{
    const glm::vec2 across(along.y, -along.x);
    const float yaw = std::atan2(along.x, along.y);
    const glm::vec4 stone = Lit(kMossStone * 0.95f);
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec3 g = At(c + across * (side * halfWidth));
        b.SolidBox(g + glm::vec3(0.0f, height * 0.5f - 0.3f, 0.0f), {1.3f, height + 0.6f, 1.3f}, stone, yaw);
        for (int i = 0; i < 3; ++i) {
            b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, height * (0.2f + 0.3f * static_cast<float>(i)), 0.0f), {1.5f, 0.25f, 1.5f}, yaw + 0.3f * static_cast<float>(i)),
                Lit(kMossStone * 0.7f));
        }
    }
    const glm::vec3 mid = At(c);
    const float top = mid.y + height;
    b.Mesh().AddBox(Transform({mid.x, top + 0.4f, mid.z}, {halfWidth * 2.0f + 2.4f, 1.0f, 1.4f}, yaw), stone);
    b.Mesh().AddBox(Transform({mid.x, top + 1.15f, mid.z}, {halfWidth * 1.2f, 0.5f, 1.2f}, yaw), stone);
    Crystal(b, {mid.x, top + 2.1f, mid.z}, 1.4f, 0.6f, kViolet, yaw);
    b.ColorLight({mid.x, top + 1.0f, mid.z}, kViolet * 0.6f, 14.0f);
    // Vines hanging from the lintel.
    for (int i = 0; i < 9; ++i) {
        const glm::vec2 q = c + across * b.R(-halfWidth - 0.8f, halfWidth + 0.8f);
        const float len = b.R(0.8f, 2.6f);
        b.Mesh().AddBox(Transform({q.x, top - len * 0.5f, q.y}, {0.1f, len, 0.1f}), Lit(glm::vec3(0.08f, 0.16f, 0.05f)));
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
        if (woods < 0.25f || !b.Chance(0.22f * woods) || CoastDistance(p.x, p.y) < 7.0f) continue;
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
        if (woods < 0.3f || CoastDistance(p.x, p.y) < 5.0f || !clearOfGuild(p, 1.0f)) continue;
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

void Gloamhollow(PropBuilder& b)
{
    const glm::vec2 H = kHollow;
    const glm::vec3 kShadow{0.9f, 0.15f, 1.6f}; // the dark wizards' sickly violet
    const glm::vec4 black = Lit(glm::vec3(0.05f, 0.045f, 0.06f));
    const glm::vec4 blackStone = Lit(glm::vec3(0.09f, 0.08f, 0.11f));

    // The eastern trail: lamps for its first stretch out of the Guild, then nothing but the dark.
    for (std::size_t i = 0; i + 1 < std::size(kEastTrail); ++i) {
        const glm::vec2 a = kEastTrail[i], c = kEastTrail[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 along = (c - a) / len, across(along.y, -along.x);
        for (float t = 8.0f; t < len; t += 16.0f) {
            const glm::vec2 p = a + along * t;
            const float side = (static_cast<int>(t / 16.0f) + static_cast<int>(i)) % 2 == 0 ? 1.0f : -1.0f;
            if (glm::distance(p, kGuild) < kGuildRadius + 4.0f) continue;
            if (glm::distance(p, H) > 90.0f) {
                CrystalLamp(b, p + across * (3.6f * side), true);
            } else {
                // Nearer the hollow: dead stumps and bones by the way.
                b.Log(At(p + across * (4.0f * side), -0.2f), At(p + across * (4.0f * side), b.R(1.0f, 2.2f)), b.R(0.25f, 0.4f), black, 6);
            }
        }
    }
    // A cracked arch of black stone where the trail comes into the hollow, the sigil on it burning violet.
    {
        const glm::vec2 a = kEastTrail[std::size(kEastTrail) - 2], c = kEastTrail[std::size(kEastTrail) - 1];
        const glm::vec2 along = glm::normalize(c - a), across(along.y, -along.x);
        const glm::vec2 m = c + along * 2.0f;
        const float yaw = std::atan2(along.x, along.y);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec3 g = At(m + across * (side * 3.4f));
            b.SolidBox(g + glm::vec3(0.0f, 2.6f, 0.0f), {1.2f, 5.8f, 1.2f}, blackStone, yaw);
            b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 5.6f, 0.0f), {1.5f, 0.4f, 1.5f}, yaw + 0.2f), black);
        }
        const glm::vec3 g = At(m);
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 6.0f, 0.0f), {9.4f, 0.9f, 1.3f}, yaw, 0.0f, 0.06f), blackStone); // the lintel, sagging
        Crystal(b, g + glm::vec3(0.0f, 7.3f, 0.0f), 1.3f, 0.5f, kShadow, yaw);
        b.ColorLight(g + glm::vec3(0.0f, 6.5f, 0.0f), kShadow * 0.6f, 14.0f);
    }
    // Dead trees about the rim: black, bare, their branches clawing at the sky.
    for (int i = 0; i < 70; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(kHollowRadius + 3.0f, kHollowRadius + 32.0f);
        const glm::vec2 p = H + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (TrailDistance(p.x, p.y) < 5.0f || CoastDistance(p.x, p.y) < 6.0f) continue;
        const glm::vec3 g = At(p, -0.2f);
        const float h = b.R(5.0f, 10.0f), r = b.R(0.22f, 0.38f);
        const glm::vec3 top = g + glm::vec3(b.R(-0.8f, 0.8f), h, b.R(-0.8f, 0.8f));
        b.Log(g, top, r, black, 6);
        for (int k = 0; k < 4; ++k) {
            const glm::vec3 from = glm::mix(g, top, b.R(0.45f, 0.9f));
            const float ba = b.R(0.0f, 2.0f * kPi), bl = b.R(1.5f, 3.5f);
            b.Log(from, from + glm::vec3(std::cos(ba) * bl, b.R(0.6f, 2.0f), std::sin(ba) * bl), r * 0.4f, black, 5);
        }
        b.Collision().AddCylinder(p, r + 0.15f, g.y, g.y + h);
    }
    // Ash heaps, scorched rocks and the bones of what came here before.
    for (int i = 0; i < 40; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(4.0f, kHollowRadius + 6.0f);
        const glm::vec2 p = H + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (TrailDistance(p.x, p.y) < 3.0f || (d > 11.0f && d < 18.0f)) continue;
        if (b.Chance(0.5f)) {
            b.Rock(At(p, 0.1f), b.R(0.4f, 1.1f), 1.0f);
        } else {
            const glm::vec4 bone = Lit(glm::vec3(0.62f, 0.58f, 0.5f));
            b.Mesh().AddSphere(Transform(At(p, 0.12f), {0.26f, 0.24f, 0.3f}, b.R(0.0f, kPi)), 3, 6, bone); // a skull
            b.Mesh().AddBox(Transform(At(p + glm::vec2(0.4f, 0.1f), 0.05f), {0.7f, 0.07f, 0.07f}, b.R(0.0f, kPi)), bone);
        }
    }
    // The ritual circle: nine black obelisks about a ring scored into the ground, glowing.
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) / 9.0f * 2.0f * kPi;
        const glm::vec2 p = H + glm::vec2(std::cos(a), std::sin(a)) * 14.0f;
        const glm::vec3 g = At(p, -0.3f);
        const float h = b.R(3.6f, 4.6f);
        b.SolidBox(g + glm::vec3(0.0f, h * 0.5f, 0.0f), {0.9f, h, 0.9f}, blackStone, -a);
        b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, h + 0.5f, 0.0f), {1.0f, 1.0f, 1.0f}, -a), 4, blackStone);
        const glm::vec2 in = glm::normalize(H - p);
        for (int k = 0; k < 3; ++k) {
            b.Mesh().AddBox(Transform(g + glm::vec3(in.x * 0.47f, h * (0.35f + 0.18f * static_cast<float>(k)), in.y * 0.47f), {0.35f, 0.07f, 0.04f}, std::atan2(in.x, in.y)), Glow(kShadow));
        }
    }
    {
        const glm::vec3 c = At(H);
        b.Mesh().AddCylinder(Transform(c + glm::vec3(0.0f, 0.03f, 0.0f), {22.0f, 0.04f, 22.0f}), 40, Glow(kShadow * 0.5f)); // the ring...
        b.Mesh().AddCylinder(Transform(c + glm::vec3(0.0f, 0.05f, 0.0f), {21.0f, 0.04f, 21.0f}), 40, Lit(glm::vec3(0.07f, 0.06f, 0.07f))); // ...its inside dark again
        for (int i = 0; i < 5; ++i) { // the points of a star scored across it
            const float a0 = static_cast<float>(i) * 2.0f * kPi / 5.0f, a1 = a0 + 4.0f * kPi / 5.0f;
            const glm::vec2 p0 = H + glm::vec2(std::cos(a0), std::sin(a0)) * 10.5f, p1 = H + glm::vec2(std::cos(a1), std::sin(a1)) * 10.5f;
            const glm::vec2 mid = (p0 + p1) * 0.5f;
            b.Mesh().AddBox(Transform({mid.x, c.y + 0.09f, mid.y}, {0.18f, 0.04f, glm::distance(p0, p1)}, std::atan2(p1.x - p0.x, p1.y - p0.y)), Glow(kShadow * 0.8f));
        }
        // The altar, and over it a shard of shadow turning slowly in a violet light.
        b.SolidBox(c + glm::vec3(0.0f, 0.5f, 0.0f), {2.6f, 1.0f, 1.6f}, blackStone);
        b.Mesh().AddBox(c + glm::vec3(0.0f, 1.08f, 0.0f), {2.9f, 0.16f, 1.9f}, black);
        Crystal(b, c + glm::vec3(0.0f, 3.4f, 0.0f), 2.6f, 0.9f, kShadow * 1.2f, 0.4f);
        b.ColorLight(c + glm::vec3(0.0f, 3.0f, 0.0f), kShadow * 1.1f, 24.0f);
    }
    // Braziers burning violet between the obelisks and the rim, and the wizards' black tents.
    for (int i = 0; i < 5; ++i) {
        const float a = static_cast<float>(i) / 5.0f * 2.0f * kPi + 0.6f;
        const glm::vec2 p = H + glm::vec2(std::cos(a), std::sin(a)) * 23.0f;
        if (TrailDistance(p.x, p.y) < 3.0f) continue;
        const glm::vec3 g = At(p);
        b.SolidBox(g + glm::vec3(0.0f, 0.5f, 0.0f), {0.35f, 1.0f, 0.35f}, black);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 1.15f, 0.0f), {1.0f, 0.4f, 1.0f}), 10, black);
        Crystal(b, g + glm::vec3(0.0f, 1.7f, 0.0f), 0.9f, 0.55f, kShadow * 1.4f, a);
        b.ColorLight(g + glm::vec3(0.0f, 2.0f, 0.0f), kShadow * 0.8f, 12.0f);
    }
    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) / 3.0f * 2.0f * kPi + 1.3f;
        const glm::vec2 p = H + glm::vec2(std::cos(a), std::sin(a)) * 29.0f;
        if (TrailDistance(p.x, p.y) < 5.0f) continue;
        b.Tent(At(p), false, 0.8f);
    }
}

std::vector<glm::vec3> ThornfieldFarm(PropBuilder& b)
{
    const glm::vec2 F = kFarm;
    std::vector<glm::vec3> smoke;
    auto P = [&](float x, float z, float up = 0.0f) { return At(F + glm::vec2(x, z), up); };

    // The western trail: lanterns for most of the way, alternating sides, then broken fence posts as the farm nears.
    for (std::size_t i = 0; i + 1 < std::size(kWestTrail); ++i) {
        const glm::vec2 a = kWestTrail[i], c = kWestTrail[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 along = (c - a) / len, across(along.y, -along.x);
        for (float t = 6.0f; t < len; t += 18.0f) {
            const glm::vec2 p = a + along * t;
            const float side = (static_cast<int>(t / 18.0f) + static_cast<int>(i)) % 2 == 0 ? 1.0f : -1.0f;
            if (glm::distance(p, kGuild) < kGuildRadius + 4.0f) continue;
            if (glm::distance(p, F) > 70.0f) {
                b.Lantern(At(p + across * (3.4f * side)), 2.6f, true);
            } else {
                const glm::vec2 q = p + across * (3.6f * side);
                b.Fence(At(q - along * 2.5f), At(q + along * 2.5f), 0.6f);
            }
        }
    }

    // The yard's fence, broken through in places, open where the trail comes in from the east (-X).
    for (int i = 0; i < 28; ++i) {
        const float a0 = static_cast<float>(i) / 28.0f * 2.0f * kPi, a1 = static_cast<float>(i + 1) / 28.0f * 2.0f * kPi;
        const float mid = (a0 + a1) * 0.5f;
        if (std::abs(std::remainder(mid - kPi, 2.0f * kPi)) < 0.22f) continue;        // the gate
        if (std::abs(std::remainder(mid + kPi * 0.5f, 2.0f * kPi)) < 0.2f) continue; // the south gate, to the Dreadwood
        if (b.Chance(0.15f)) continue;                                           // smashed down
        const glm::vec2 p0 = glm::vec2(std::cos(a0), std::sin(a0)) * (kFarmRadius - 1.0f);
        const glm::vec2 p1 = glm::vec2(std::cos(a1), std::sin(a1)) * (kFarmRadius - 1.0f);
        b.Fence(P(p0.x, p0.y), P(p1.x, p1.y), b.R(0.1f, 0.7f));
    }

    // The farmhouse, ablaze: its door to the yard's middle, flames out of its roof and windows.
    const glm::vec3 house = P(8.0f, 12.0f);
    b.House(house, kPi + 0.35f, 8.0f, 6.5f, PropBuilder::HouseState::Burned);
    b.Fire(house + glm::vec3(0.0f, 4.2f, 0.0f), 2.2f, 26.0f);
    b.Fire(P(5.0f, 10.0f, 0.1f), 1.3f, 12.0f);
    b.Fire(P(11.5f, 13.5f, 0.1f), 1.1f, 10.0f);
    smoke.push_back(house + glm::vec3(0.0f, 5.0f, 0.0f));

    // The barn, the bigger blaze, half fallen in.
    const glm::vec3 barn = P(10.0f, -12.0f);
    b.House(barn, 0.2f, 12.0f, 9.0f, PropBuilder::HouseState::Collapsed);
    b.Fire(barn + glm::vec3(0.0f, 2.0f, 0.0f), 2.8f, 30.0f);
    b.Fire(barn + glm::vec3(-4.0f, 0.3f, 2.0f), 1.5f, 12.0f);
    b.Fire(barn + glm::vec3(4.5f, 0.3f, -2.5f), 1.4f, 12.0f);
    smoke.push_back(barn + glm::vec3(0.0f, 3.0f, 0.0f));
    for (int i = 0; i < 4; ++i) b.ScorchMark(barn.x + b.R(-8.0f, 8.0f), barn.z + b.R(-7.0f, 7.0f), b.R(2.0f, 4.0f));

    // Haystacks, some of them burning.
    const glm::vec2 stacks[] = {{20.0f, 2.0f}, {22.0f, -3.0f}, {-2.0f, -20.0f}, {18.0f, 14.0f}};
    for (std::size_t i = 0; i < std::size(stacks); ++i) {
        const glm::vec3 g = P(stacks[i].x, stacks[i].y);
        b.Haystack(g);
        if (i % 2 == 0) {
            b.Fire(g + glm::vec3(0.0f, 1.6f, 0.0f), 1.1f, 10.0f);
            smoke.push_back(g + glm::vec3(0.0f, 2.0f, 0.0f));
        }
    }

    // The yard: a well, a woodpile, a charred cart overturned by the gate, barrels and crates knocked about, a
    // scarecrow by the vegetable rows, scorch marks where burning thatch came down.
    b.Well(P(-4.0f, 2.0f));
    b.Woodpile(P(2.0f, 18.0f), 0.3f);
    b.Cart(P(-22.0f, 6.0f), 1.2f, 0.7f, true);
    b.Fire(P(-21.0f, 6.5f, 0.2f), 0.8f, 8.0f);
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 g = P(b.R(-14.0f, 16.0f), b.R(-18.0f, 18.0f));
        if (glm::distance(glm::vec2(g.x, g.z), F + glm::vec2(-4.0f, 2.0f)) < 3.0f) continue;
        if (b.Chance(0.5f)) {
            b.Barrel(g, b.Chance(0.5f), b.R(0.2f, 0.8f));
        } else {
            b.Crate(g, b.R(0.7f, 1.0f), b.R(0.2f, 0.8f));
        }
    }
    b.CropRows(P(-18.0f, -24.0f), 0.0f, 10.0f, 8.0f);
    b.Scarecrow(P(-13.0f, -16.0f));
    for (int i = 0; i < 10; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(4.0f, kFarmRadius - 4.0f);
        b.ScorchMark(F.x + std::cos(a) * d, F.y + std::sin(a) * d, b.R(1.2f, 2.6f));
    }
    // Small fires dotted about the yard and the near fields: the blaze spreading.
    for (int i = 0; i < 6; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(10.0f, kFarmRadius + 16.0f);
        const glm::vec2 p = F + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (TrailDistance(p.x, p.y) < 4.0f || CoastDistance(p.x, p.y) < 6.0f) continue;
        b.Fire(At(p, 0.05f), b.R(0.6f, 1.0f), 8.0f);
        b.ScorchMark(p.x, p.y, 1.8f);
    }
    // Graves turned over at the edge of the yard: where the dead came up from.
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 g = P(-12.0f + static_cast<float>(i % 3) * 3.2f, 24.0f + static_cast<float>(i / 3) * 3.0f);
        b.Gravestone(g, b.R(-0.3f, 0.3f));
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 0.05f, -1.2f), {1.0f, 0.25f, 1.8f}, b.R(-0.2f, 0.2f)), Lit(glm::vec3(0.12f, 0.09f, 0.06f)));
    }
    return smoke;
}

namespace {

const glm::vec3 kGloomLight{1.3f, 1.45f, 0.55f}; // Dreadmere's lamps: a sickly yellow-green
const glm::vec3 kFogGlow{0.55f, 0.6f, 0.7f};

// One of the Dreadwood's trees: a black, crooked trunk that bends as it climbs, gnarled boughs, and thin, ragged
// crowns of dark leaves the colour of a bruise.
void GnarledTree(PropBuilder& b, glm::vec2 p)
{
    const glm::vec3 g = At(p, -0.3f);
    const float h = b.R(8.0f, 14.0f), r = b.R(0.35f, 0.6f);
    const glm::vec4 bark = Lit(glm::vec3(0.055f, 0.045f, 0.045f) * b.R(0.8f, 1.3f));
    glm::vec3 a = g, lean(b.R(-1.0f, 1.0f), 0.0f, b.R(-1.0f, 1.0f));
    for (int i = 0; i < 3; ++i) { // the trunk, in crooked lengths
        const glm::vec3 c = a + glm::vec3(0.0f, h / 3.0f, 0.0f) + lean * b.R(0.3f, 0.8f);
        b.Log(a, c, r * (1.0f - 0.22f * static_cast<float>(i)), bark, 6);
        lean = glm::vec3(-lean.z, 0.0f, lean.x) * 0.8f + glm::vec3(b.R(-0.4f, 0.4f), 0.0f, b.R(-0.4f, 0.4f));
        a = c;
    }
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 0.6f, 0.0f), {r * 4.0f, 1.2f, r * 4.0f}), 7, bark); // roots
    b.Collision().AddCylinder(p, r + 0.15f, g.y - 0.5f, g.y + h);
    const glm::vec4 leaf = Lit(glm::mix(glm::vec3(0.05f, 0.04f, 0.06f), glm::vec3(0.06f, 0.07f, 0.05f), b.R(0.0f, 1.0f)));
    const int boughs = 3 + static_cast<int>(b.R(0.0f, 2.99f));
    for (int i = 0; i < boughs; ++i) {
        const glm::vec3 from = glm::mix(g, a, b.R(0.5f, 0.95f));
        const float ba = b.R(0.0f, 2.0f * kPi), bl = b.R(2.0f, 4.0f);
        const glm::vec3 end = from + glm::vec3(std::cos(ba) * bl, b.R(0.5f, 2.0f), std::sin(ba) * bl);
        b.Log(from, end, r * 0.35f, bark, 5);
        // A ragged clump of leaves at its end: two or three lumps, not one.
        for (int k = 0; k < 2 + static_cast<int>(b.R(0.0f, 1.99f)); ++k) {
            const float s = b.R(1.4f, 2.4f);
            const glm::vec3 c = end + glm::vec3(b.R(-1.0f, 1.0f), b.R(-0.3f, 0.8f), b.R(-1.0f, 1.0f));
            Crown(b, Transform(c, glm::vec3(s, s * b.R(0.7f, 0.9f), s), b.R(0.0f, kPi)), leaf);
        }
        if (b.Chance(0.35f)) { // grey moss trailing from it
            b.Mesh().AddBox(Transform(end - glm::vec3(0.0f, 1.0f, 0.0f), {0.05f, b.R(0.8f, 1.8f), 0.05f}), Lit(glm::vec3(0.16f, 0.17f, 0.15f)));
        }
    }
    for (int k = 0; k < 3; ++k) {
        const float s = b.R(2.0f, 3.0f);
        const glm::vec3 c = a + glm::vec3(b.R(-1.5f, 1.5f), b.R(0.3f, 1.6f), b.R(-1.5f, 1.5f));
        Crown(b, Transform(c, glm::vec3(s, s * 0.8f, s), b.R(0.0f, kPi)), leaf);
    }
}

// A lamp post of black iron, its lantern burning a sickly yellow-green.
void GloomLamp(PropBuilder& b, glm::vec2 p, bool light)
{
    const glm::vec3 g = At(p);
    const glm::vec4 iron = Lit(glm::vec3(0.05f, 0.05f, 0.055f));
    b.SolidBox(g + glm::vec3(0.0f, 1.6f, 0.0f), {0.18f, 3.4f, 0.18f}, iron);
    b.Mesh().AddBox(g + glm::vec3(0.0f, 0.15f, 0.0f), {0.45f, 0.3f, 0.45f}, iron);
    b.Mesh().AddBox(g + glm::vec3(0.0f, 3.25f, 0.0f), {0.5f, 0.55f, 0.5f}, Glow(kGloomLight * 0.9f));
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 3.75f, 0.0f), {0.75f, 0.45f, 0.75f}, kPi * 0.25f), 4, iron);
    if (light) b.ColorLight(g + glm::vec3(0.0f, 3.2f, 0.0f), kGloomLight * 0.7f, 15.0f);
}

// Letters daubed on a sign by an unsteady hand, in a blocky 5 x 7 shape: each a scatter of small dabs of paint standing
// off the board. `left` is where the first letter's left edge goes (at the middle of its height), `right` the way the
// text reads, `out` the way the face looks. `tilt` is how far the board hangs crooked (radians, about its middle,
// `pivot`), so the writing follows it. Each letter leans its own way and sits a little high or low, the dabs are
// uneven in size and colour, some have flaked away, and the paint has run in drips below a few of them.
void SignText(PropBuilder& b, const char* text, const glm::vec3& left, glm::vec3 right, glm::vec3 out, float pixel, const glm::vec3& paint,
    float tilt, const glm::vec3& pivot)
{
    struct Glyph { char c; const char* rows[7]; };
    static const Glyph kGlyphs[] = {
        {'D', {"1110.", "1..1.", "1...1", "1...1", "1...1", "1..1.", "1110."}},
        {'R', {"1111.", "1...1", "1...1", "1111.", "1.1..", "1..1.", "1...1"}},
        {'E', {"11111", "1....", "1....", "1111.", "1....", "1....", "11111"}},
        {'A', {".111.", "1...1", "1...1", "11111", "1...1", "1...1", "1...1"}},
        {'M', {"1...1", "11.11", "1.1.1", "1.1.1", "1...1", "1...1", "1...1"}},
    };
    const float yaw = std::atan2(right.x, right.z) - kPi * 0.5f;
    const float slope = tilt * right.x; // the board's tilt, as the text reads
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    glm::vec3 at = left;
    for (const char* c = text; *c; ++c) {
        const float lean = b.R(-0.15f, 0.15f) + slope;
        const float rise = b.R(-0.5f, 0.5f) * pixel;
        const float size = b.R(0.92f, 1.12f); // some letters a touch bigger than others
        for (const Glyph& g : kGlyphs) {
            if (g.c != *c) continue;
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (g.rows[row][col] != '1' || b.Chance(0.025f)) continue; // flaked off
                    // Where in the letter, about its middle, leaned over, and shaken a little.
                    const float x = (static_cast<float>(col) - 2.0f) * pixel * size + b.R(-0.12f, 0.12f) * pixel;
                    const float y = (3.0f - static_cast<float>(row)) * pixel * size + b.R(-0.12f, 0.12f) * pixel;
                    const float lx = x * std::cos(lean) - y * std::sin(lean);
                    const float ly = x * std::sin(lean) + y * std::cos(lean);
                    glm::vec3 p = at + right * (2.5f * pixel + lx) + up * (ly + rise) + out * 0.02f;
                    p.y += tilt * (p.x - pivot.x); // following the board
                    const glm::vec4 dab = Lit(paint * b.R(0.7f, 1.05f));
                    const float w = pixel * b.R(0.85f, 1.3f), h = pixel * b.R(0.85f, 1.3f);
                    b.Mesh().AddBox(Transform(p, {w, h, 0.04f}, yaw, 0.0f, lean + b.R(-0.2f, 0.2f)), dab);
                    // Now and then the paint has run: a thin drip below the dab, longest under the bottom strokes.
                    if (b.Chance(row == 6 ? 0.3f : 0.05f)) {
                        const float len = pixel * b.R(0.8f, row == 6 ? 3.5f : 1.8f);
                        b.Mesh().AddBox(Transform(p - up * (h * 0.5f + len * 0.5f), {pixel * 0.28f, len, 0.03f}, yaw), dab);
                    }
                }
            }
        }
        at += right * (pixel * b.R(5.7f, 6.4f)); // uneven spacing
    }
}


// Dreadmere's town hall (mainland::kDreadmereHall): once the pride of the town, now a great stone shell going to ruin.
// Two tall storeys of dark stone on a plinth, its doors facing up the main street (+Z) behind a portico of columns, one
// of them fallen; a clock tower over the doors, its clock stopped and cracked, its spire broken and leaning; the walls
// crumbling in jagged breaches, windows gaping black, and the back of the roof fallen in to the bare rafters.
void TownHall(PropBuilder& b)
{
    const glm::vec2 C = kDreadmereHall;
    const float hw = kHallHalfWidth, hd = kHallHalfDepth;
    const float base = Ground(C.x, C.y);
    constexpr float kPlinth = 0.8f, kWall = 10.0f, kThick = 0.8f;
    auto P = [&](float x, float y, float z) { return glm::vec3(C.x + x, base + y, C.y + z); };
    auto stone = [&](float shade = 1.0f) { return Lit(glm::vec3(0.19f, 0.185f, 0.2f) * shade * b.R(0.85f, 1.1f)); };
    const glm::vec4 dark = Lit(glm::vec3(0.015f, 0.015f, 0.02f));
    const glm::vec4 trim = Lit(glm::vec3(0.27f, 0.26f, 0.25f));
    const glm::vec4 timber = Lit(glm::vec3(0.09f, 0.07f, 0.055f));

    // The plinth, and broad steps up to the doors.
    b.SolidBox(P(0.0f, kPlinth * 0.5f - 0.3f, 0.0f), {hw * 2.0f + 2.0f, kPlinth + 0.6f, hd * 2.0f + 2.0f}, stone(0.9f));
    for (int i = 0; i < 3; ++i) {
        const float h = kPlinth * static_cast<float>(3 - i) / 3.0f;
        b.SolidBox(P(0.0f, h * 0.5f - 0.2f, hd + 1.0f + 0.9f * static_cast<float>(i) + 0.45f), {9.0f, h + 0.4f, 0.9f}, stone(0.95f));
    }

    // The walls, built up in columns of stone, each one as tall as it still stands. The breaches: where the walls
    // have come down, deepest at their middles, ragged at their edges.
    struct Breach { glm::vec2 at; float radius, depth; };
    const Breach breaches[] = {{{-hw, 2.0f}, 6.0f, 8.0f}, {{hw - 3.0f, hd}, 4.0f, 4.5f}, {{4.0f, -hd}, 7.0f, 6.5f}, {{hw, -hd}, 3.0f, 5.0f}};
    auto standing = [&](float x, float z) {
        float h = kWall;
        for (const Breach& br : breaches) {
            const float d = glm::distance(glm::vec2(x, z), br.at);
            if (d < br.radius) h = std::min(h, kWall - br.depth * (1.0f - (d / br.radius) * (d / br.radius)) - b.R(0.0f, 1.2f));
        }
        return std::max(h, 0.6f);
    };
    auto wall = [&](glm::vec2 a, glm::vec2 c, glm::vec2 outward, bool front) {
        const float len = glm::distance(a, c);
        const int n = static_cast<int>(std::round(len / 1.6f));
        const glm::vec2 along = (c - a) / len;
        const float yaw = std::atan2(along.x, along.y) - kPi * 0.5f; // a box's x along the wall
        for (int i = 0; i < n; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) * len / static_cast<float>(n);
            const glm::vec2 q = a + along * t;
            const bool door = front && std::abs(q.x) < 2.2f;
            const float h = standing(q.x, q.y);
            const float seg = len / static_cast<float>(n) * 1.01f;
            const float bottom = door ? 6.0f : 0.0f; // over the doors, the wall carries on above their arch
            if (h > bottom + 0.2f) {
                const float hh = h - bottom;
                const glm::vec3 c3 = P(q.x, kPlinth + bottom + hh * 0.5f, q.y);
                b.Mesh().AddBox(Transform(c3, {seg, hh, kThick}, yaw), stone());
                if (!door) b.Collision().AddBox(c3, {seg, hh, kThick}, yaw);
                // Dressed stone on the outer face: big rusticated blocks to the first floor, courses above.
                const glm::vec3 face = glm::vec3(outward.x, 0.0f, outward.y) * (kThick * 0.5f + 0.02f);
                const float shade = 0.85f + 0.08f * static_cast<float>(i % 3);
                for (float y = bottom + 0.9f; y < h - 0.3f; y += (y < 5.0f ? 0.9f : 1.2f)) {
                    b.Mesh().AddBox(Transform(P(q.x, kPlinth + y, q.y) + face * 1.2f, {seg, 0.08f, 0.06f}, yaw), Lit(glm::vec3(0.12f, 0.115f, 0.13f)));
                }
                if (!door && bottom < 0.1f) {
                    const float rh = std::min(h, 4.8f);
                    b.Mesh().AddBox(Transform(P(q.x, kPlinth + rh * 0.5f, q.y) + face * 1.05f, {seg - 0.1f, rh, 0.08f}, yaw), Lit(glm::vec3(0.19f, 0.185f, 0.2f) * shade));
                }
                // A pilaster rising between each pair of window bays.
                if (!door && i % 2 == 0 && h > 5.5f) {
                    b.Mesh().AddBox(Transform(P(q.x, kPlinth + h * 0.5f, q.y) + face * 1.25f, {0.6f, h, 0.18f}, yaw), Lit(glm::vec3(0.23f, 0.22f, 0.23f)));
                }
            }
            // The cornice along the top where the wall stands whole; a band of trim between the storeys.
            if (h >= kWall - 0.01f) b.Mesh().AddBox(Transform(P(q.x + outward.x * 0.15f, kPlinth + kWall + 0.2f, q.y + outward.y * 0.15f), {seg, 0.45f, kThick + 0.5f}, yaw), trim);
            if (h > 5.2f && !door) b.Mesh().AddBox(Transform(P(q.x + outward.x * 0.1f, kPlinth + 5.0f, q.y + outward.y * 0.1f), {seg, 0.25f, kThick + 0.3f}, yaw), trim);
            // Tall windows, gaping black, on every other column of both storeys (none on the corners).
            if (!door && i % 2 == 1 && i > 0 && i < n - 1) {
                for (const float wy : {2.6f, 7.4f}) {
                    if (h < wy + 1.6f) continue;
                    const glm::vec3 wc = P(q.x + outward.x * 0.05f, kPlinth + wy, q.y + outward.y * 0.05f);
                    b.Mesh().AddBox(Transform(wc, {0.95f, 2.6f, kThick + 0.06f}, yaw), dark);
                    b.Mesh().AddBox(Transform(wc + glm::vec3(0.0f, 1.45f, 0.0f), {1.25f, 0.3f, kThick + 0.16f}, yaw), trim); // the arch over it
                    const glm::vec3 o = glm::vec3(outward.x, 0.0f, outward.y);
                    const glm::vec3 side(-outward.y, 0.0f, outward.x);
                    for (const float s : {-1.0f, 1.0f}) b.Mesh().AddBox(Transform(wc + side * (s * 0.55f) + o * 0.42f, {0.16f, 2.7f, 0.14f}, yaw), trim); // jambs
                    b.Mesh().AddBox(Transform(wc - glm::vec3(0.0f, 1.38f, 0.0f) + o * 0.5f, {1.4f, 0.16f, 0.3f}, yaw), trim);                       // the sill
                    b.Mesh().AddBox(Transform(wc + o * 0.3f, {0.08f, 2.5f, 0.08f}, yaw), Lit(glm::vec3(0.06f, 0.055f, 0.06f)));                    // a rusted mullion
                    b.Mesh().AddBox(Transform(wc + glm::vec3(0.0f, 1.66f, 0.0f) + o * 0.48f, {0.32f, 0.36f, 0.18f}, yaw), Lit(glm::vec3(0.3f, 0.29f, 0.28f))); // keystone
                    if (b.Chance(0.25f)) { // a board or two nailed across, long since come loose
                        b.Mesh().AddBox(Transform(wc + glm::vec3(outward.x * 0.48f, 0.0f, outward.y * 0.48f), {1.3f, 0.16f, 0.06f}, yaw, 0.0f, b.R(-0.6f, 0.6f)), timber);
                    }
                }
            }
        }
    };
    wall({-hw, hd}, {hw, hd}, {0.0f, 1.0f}, true);
    wall({hw, -hd}, {-hw, -hd}, {0.0f, -1.0f}, false);
    wall({hw, hd}, {hw, -hd}, {1.0f, 0.0f}, false);
    wall({-hw, -hd}, {-hw, hd}, {-1.0f, 0.0f}, false);
    // Corner buttresses.
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            const float h = std::min(standing(sx * hw, sz * hd) + 1.0f, kWall + 0.8f);
            b.SolidBox(P(sx * (hw + 0.3f), kPlinth + h * 0.5f, sz * (hd + 0.3f)), {1.8f, h, 1.8f}, stone(0.85f));
        }
    }
    // The doorway: a great dark arch, one of its two doors hanging off its hinges, the other gone.
    b.Mesh().AddBox(P(0.0f, kPlinth + 3.0f, hd), {4.4f, 6.0f, kThick - 0.1f}, dark);
    b.Mesh().AddBox(P(0.0f, kPlinth + 6.2f, hd + 0.1f), {5.2f, 0.6f, kThick + 0.2f}, trim);
    b.Mesh().AddBox(Transform(P(1.6f, kPlinth + 2.6f, hd + 0.9f), {0.18f, 5.0f, 2.0f}, 0.3f, 0.0f, 0.12f), timber);
    // The floor within: cold flagstones strewn with fallen stone.
    b.Mesh().AddBox(P(0.0f, kPlinth + 0.02f, 0.0f), {hw * 2.0f - 0.8f, 0.04f, hd * 2.0f - 0.8f}, Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
    for (int i = 0; i < 6; ++i) b.RubblePile(P(b.R(-hw + 2.0f, hw - 2.0f), kPlinth, b.R(-hd + 2.0f, hd - 3.0f)), b.R(1.0f, 2.2f), 8, 0.2f);

    // The roof: its ridge along the hall, the front slope still on, the back fallen in; gables of stone at the ends.
    const float pitch = 0.6f, rise = hd * std::tan(pitch), slant = hd / std::cos(pitch) + 0.6f;
    const float roofBase = kPlinth + kWall + 0.4f;
    const glm::vec4 slate = Lit(glm::vec3(0.1f, 0.1f, 0.12f));
    for (int i = 0; i < 7; ++i) {
        const float x = -hw + 2.0f + 4.0f * static_cast<float>(i);
        for (const float side : {1.0f, -1.0f}) {
            const glm::vec3 c = P(x, roofBase + rise * 0.5f, side * hd * 0.5f);
            const bool holed = side < 0.0f ? (i >= 1 && i <= 4) : i == 5;
            const bool overBreach = standing(x, side * hd) < kWall - 0.5f || std::abs(x) > hw - 1.0f && standing(side * hw, 0.0f) < kWall - 0.5f;
            if (!holed && !overBreach) {
                b.Mesh().AddBox(Transform(c, {4.05f, 0.35f, slant}, 0.0f, side * pitch), slate);
                // Courses of slate lapping down the slope, each a shade apart.
                for (int k = 0; k < 6; ++k) {
                    const float along = (static_cast<float>(k) + 0.5f) / 6.0f * slant - slant * 0.5f;
                    const glm::vec3 off(0.0f, -std::sin(pitch) * along + 0.2f, side * std::cos(pitch) * along);
                    b.Mesh().AddBox(Transform(c + off, {4.07f, 0.08f, slant / 6.0f * 1.1f}, 0.0f, side * (pitch + 0.07f)),
                        Lit(glm::vec3(slate) * (k % 2 == 0 ? 1.15f : 0.95f) * (0.95f + 0.03f * static_cast<float>((i + k) % 3))));
                }
            } else if (b.Chance(0.5f)) { // a ragged strip still clinging at the ridge
                const glm::vec3 top = P(x, roofBase + rise - 0.9f, side * 1.3f);
                b.Mesh().AddBox(Transform(top, {4.05f, 0.35f, 2.8f}, 0.0f, side * pitch + b.R(-0.15f, 0.15f)), slate);
            }
            // The rafters, bare where the slates have gone.
            if (holed || overBreach) {
                for (const float dx : {-1.0f, 1.0f}) {
                    b.Beam(P(x + dx, roofBase + rise, 0.0f), P(x + dx, roofBase + (b.Chance(0.3f) ? rise * 0.4f : 0.0f), side * hd * (b.Chance(0.3f) ? 0.6f : 1.0f)), 0.22f, timber);
                }
            }
        }
    }
    b.Beam(P(-hw, roofBase + rise, 0.0f), P(hw - 2.0f, roofBase + rise - 0.3f, 0.0f), 0.35f, timber); // the ridge beam, sagging
    for (const float sx : {-1.0f, 1.0f}) { // the gables: stone stepped up to the ridge
        for (int k = 0; k < 6; ++k) {
            const float y = roofBase + rise * (static_cast<float>(k) + 0.5f) / 6.0f;
            const float half = hd * (1.0f - (static_cast<float>(k) + 0.5f) / 6.0f) + 0.4f;
            if (sx < 0.0f && k > 2) break; // the east gable came down with the wall below it
            b.Mesh().AddBox(P(sx * hw, y, 0.0f), {kThick, rise / 6.0f + 0.02f, half * 2.0f}, stone());
        }
    }

    // The clock tower over the doors, rising out of the front of the roof.
    {
        const float tw = 5.0f;
        const glm::vec3 g = P(0.0f, kPlinth, hd - 2.5f);
        b.Mesh().AddBox(g + glm::vec3(0.0f, 16.5f, 0.0f), {tw, 9.0f, tw}, stone()); // rising from the roof, 12 to 21 m
        b.Mesh().AddBox(g + glm::vec3(0.0f, kWall + 6.0f, 0.0f), {tw + 0.5f, 0.4f, tw + 0.5f}, trim);
        // Long-and-short corner stones up the tower, and a cornice under the belfry.
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-1.0f, 1.0f}) {
                for (int k = 0; k < 9; ++k) {
                    const float len = k % 2 == 0 ? 0.9f : 0.55f;
                    b.Mesh().AddBox(g + glm::vec3(sx * (tw * 0.5f - len * 0.5f + 0.03f), 12.4f + static_cast<float>(k) * 0.95f, sz * (tw * 0.5f + 0.03f)), {len, 0.85f, 0.1f}, trim);
                }
            }
        }
        b.Mesh().AddBox(g + glm::vec3(0.0f, 20.9f, 0.0f), {tw + 0.4f, 0.35f, tw + 0.4f}, trim);
        // The belfry: open arches on each face, a cracked bell still hanging in it.
        const float belfry = 23.0f;
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-1.0f, 1.0f}) b.Mesh().AddBox(g + glm::vec3(sx * (tw * 0.5f - 0.5f), belfry, sz * (tw * 0.5f - 0.5f)), {1.0f, 4.0f, 1.0f}, stone());
        }
        b.Mesh().AddBox(g + glm::vec3(0.0f, belfry + 2.2f, 0.0f), {tw + 0.3f, 0.5f, tw + 0.3f}, trim);
        // Wooden louvres half across the arches, some slats gone.
        for (const float s : {-1.0f, 1.0f}) {
            for (int k = 0; k < 4; ++k) {
                if ((k + (s > 0.0f ? 1 : 0)) % 3 == 2) continue;
                const float y = belfry - 1.4f + 0.45f * static_cast<float>(k);
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, y, s * (tw * 0.5f - 0.5f)), {tw - 2.0f, 0.06f, 0.4f}, 0.0f, s * 0.5f), timber);
                b.Mesh().AddBox(Transform(g + glm::vec3(s * (tw * 0.5f - 0.5f), y, 0.0f), {0.4f, 0.06f, tw - 2.0f}, 0.0f, 0.0f, -s * 0.5f), timber);
            }
        }
        b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, belfry - 0.2f, 0.0f), {1.6f, 1.6f, 1.6f}), 10, Lit(glm::vec3(0.2f, 0.16f, 0.1f)));
        // The spire, snapped part way up and leaning; its top lies in the street below.
        b.Mesh().AddCone(Transform(g + glm::vec3(0.3f, belfry + 4.3f, 0.0f), {tw + 0.4f, 4.0f, tw + 0.4f}, kPi * 0.25f, 0.0f, -0.22f), 4, slate);
        b.Mesh().AddCone(Transform(P(-7.0f, 0.9f, hd + 7.5f), {3.2f, 5.0f, 3.2f}, kPi * 0.25f, 1.45f, 0.3f), 4, slate);
        b.Collision().AddCylinder({C.x - 7.0f, C.y + hd + 6.0f}, 1.6f, base - 0.5f, base + 2.5f);
        b.RubblePile(P(-6.0f, 0.0f, hd + 5.0f), 2.0f, 10, 0.1f);
        // The clock face, stopped, a piece of it fallen away.
        const glm::vec3 face = g + glm::vec3(0.0f, kWall + 9.5f, tw * 0.5f + 0.05f);
        b.Mesh().AddCylinder(Transform(face, {3.6f, 0.15f, 3.6f}, 0.0f, kPi * 0.5f), 20, Lit(glm::vec3(0.5f, 0.47f, 0.4f)));
        b.Mesh().AddCylinder(Transform(face + glm::vec3(0.0f, 0.0f, 0.02f), {3.9f, 0.12f, 3.9f}, 0.0f, kPi * 0.5f), 20, trim);
        b.Mesh().AddBox(Transform(face + glm::vec3(0.9f, -0.8f, 0.1f), {1.0f, 1.1f, 0.06f}, 0.0f, 0.0f, 0.5f), dark); // the hole
        b.Mesh().AddBox(Transform(face + glm::vec3(0.0f, 0.55f, 0.12f), {0.12f, 1.1f, 0.05f}), dark);                    // the hands:
        b.Mesh().AddBox(Transform(face + glm::vec3(0.45f, 0.25f, 0.12f), {0.1f, 1.0f, 0.05f}, 0.0f, 0.0f, -1.1f), dark); // stopped at a quarter past
        for (int k = 0; k < 12; ++k) {
            const float a = static_cast<float>(k) / 12.0f * 2.0f * kPi;
            b.Mesh().AddBox(face + glm::vec3(std::sin(a) * 1.5f, std::cos(a) * 1.5f, 0.1f), {0.12f, 0.12f, 0.05f}, dark);
        }
    }

    // The portico: columns before the doors, their entablature broken; one column fallen across the steps.
    const float pz = hd + 1.6f;
    for (const float px : {-6.5f, -3.4f, 3.4f, 6.5f}) {
        const bool fallen = px > 6.0f, stump = px < -6.0f;
        const glm::vec3 g = P(px, kPlinth, pz);
        b.Mesh().AddBox(g + glm::vec3(0.0f, 0.2f, 0.0f), {1.4f, 0.4f, 1.4f}, trim);
        if (fallen) {
            b.Log(g + glm::vec3(0.4f, 0.4f, 0.3f), P(px + 1.8f, 0.6f, pz + 6.8f), 0.55f, stone(), 9);
            b.Collision().AddBox(P(px + 1.0f, 0.5f, pz + 3.5f), {1.2f, 1.2f, 7.0f}, 0.26f);
            continue;
        }
        const float h = stump ? 3.2f : 8.5f;
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, h * 0.5f + 0.4f, 0.0f), {1.0f, h, 1.0f}), 20, stone(1.1f));
        for (int k = 0; k < 10; ++k) { // fluting
            const float a = static_cast<float>(k) / 10.0f * 2.0f * kPi;
            b.Mesh().AddBox(Transform(g + glm::vec3(std::cos(a) * 0.5f, h * 0.5f + 0.4f, std::sin(a) * 0.5f), {0.06f, h - 0.4f, 0.06f}, -a), Lit(glm::vec3(0.12f, 0.115f, 0.13f)));
        }
        b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, 0.55f, 0.0f), {1.3f, 0.3f, 1.3f}), 16, 0.82f, trim); // the base mouldings
        if (!stump) b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, h + 0.25f, 0.0f), {1.0f, 0.3f, 1.0f}), 16, 1.35f, trim); // the capital's bell
        b.Collision().AddCylinder({C.x + px, C.y + pz}, 0.5f, base, base + h);
        if (!stump) b.Mesh().AddBox(g + glm::vec3(0.0f, h + 0.6f, 0.0f), {1.4f, 0.4f, 1.4f}, trim);
    }
    b.Mesh().AddBox(Transform(P(0.8f, kPlinth + 9.7f, pz), {11.5f, 0.9f, 1.6f}, 0.0f, 0.0f, 0.04f), trim); // what's left of the entablature
    b.Mesh().AddBox(Transform(P(6.6f, kPlinth + 7.4f, pz), {3.2f, 0.8f, 1.5f}, 0.0f, 0.0f, -0.9f), trim);   // its end, broken off and hanging
    // Tattered banners either side of the doors, and two lamps at the foot of the steps, one gone out.
    for (const float sx : {-1.0f, 1.0f}) b.Banner(P(sx * 2.7f, kPlinth + 5.6f, hd + 0.5f), 3.2f, 0.0f, 0.6f);
    GloomLamp(b, C + glm::vec2(-5.4f, hd + 4.4f), true);
    GloomLamp(b, C + glm::vec2(5.4f, hd + 4.4f), false);
    // Rubble where the walls have come down, and stone blocks strewn about.
    for (const Breach& br : breaches) {
        const glm::vec2 out = glm::abs(br.at.x) > hw - 0.5f ? glm::vec2(glm::sign(br.at.x), 0.0f) : glm::vec2(0.0f, glm::sign(br.at.y));
        b.RubblePile(P(br.at.x + out.x * 2.2f, 0.0f, br.at.y + out.y * 2.2f), br.radius * 0.5f, 14, 0.15f);
    }
    for (int i = 0; i < 18; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi);
        const glm::vec2 q = glm::vec2(std::cos(a) * (hw + b.R(2.0f, 6.0f)), std::sin(a) * (hd + b.R(2.0f, 6.0f)));
        if (q.y > hd && std::abs(q.x) < 8.0f) continue; // keep the steps clear
        b.Rock(P(q.x, 0.3f, q.y), b.R(0.4f, 1.0f), 0.1f, true);
    }
}

// One of Dreadmere's houses, standing at `g` with its door facing `face`. No two need be alike: one to three storeys
// (the upper ones jutting out over the one below, as old timber houses do), a steep or shallow roof with its ridge
// either across the front or running back from it, walls of pale plaster, dun daub or dark weatherboard, a chimney at
// one end, maybe a dormer in the roof or a lean-to shed against a side. `decaying` lets it go to ruin by degrees:
// windows boarded, plaster fallen from the laths, a hole in the roof, ivy up a corner. Returns where its door is.
glm::vec2 TownHouse(PropBuilder& b, const glm::vec3& g, glm::vec2 face, float w, float d, bool decaying)
{
    const glm::vec3 X(face.y, 0.0f, -face.x), Z(face.x, 0.0f, face.y);
    const float yaw = std::atan2(face.x, face.y);
    const auto L = [&](float x, float y, float z) { return g + X * x + Z * z + glm::vec3(0.0f, y, 0.0f); };
    const auto box = [&](float x, float y, float z, glm::vec3 size, const glm::vec4& c, float pitch = 0.0f, float roll = 0.0f) {
        b.Mesh().AddBox(Transform(L(x, y, z), size, yaw, pitch, roll), c);
    };

    // The house's character.
    const float pick = b.R(0.0f, 1.0f);
    const int storeys = pick < 0.35f ? 1 : pick < 0.8f ? 2 : 3;
    if (storeys == 3) w *= 0.75f; // the tall ones are narrow
    const float storey = 2.6f, plinth = 0.35f;
    const float jetty = storeys > 1 && b.Chance(0.6f) ? b.R(0.3f, 0.5f) : 0.0f;
    const bool ridgeAcross = b.Chance(0.55f); // ridge across the front (gables at the sides), or running back from it
    const float pitch = b.R(0.55f, 1.0f);
    const float finish = b.R(0.0f, 1.0f);
    const glm::vec3 wall = finish < 0.4f ? glm::vec3(0.5f, 0.48f, 0.44f) : finish < 0.75f ? glm::vec3(0.36f, 0.31f, 0.24f) : glm::vec3(0.13f, 0.1f, 0.08f);
    const bool boarded = finish >= 0.75f; // weatherboard: no timber frame showing
    const glm::vec4 timber = Lit(glm::vec3(0.08f, 0.06f, 0.05f) * b.R(0.8f, 1.2f));
    const glm::vec4 roofColor = Lit(b.Chance(0.6f) ? glm::vec3(0.1f, 0.1f, 0.12f) * b.R(0.8f, 1.2f) : glm::vec3(0.2f, 0.15f, 0.1f) * b.R(0.8f, 1.1f));
    const glm::vec4 dark = Lit(glm::vec3(0.02f, 0.02f, 0.025f));
    const glm::vec4 plank = Lit(glm::vec3(0.16f, 0.12f, 0.08f) * b.R(0.8f, 1.2f));

    // The stone plinth, and the storeys on it, each a little wider than the last if it's jettied.
    box(0.0f, plinth * 0.5f - 0.15f, 0.0f, {w + 0.3f, plinth + 0.3f, d + 0.3f}, Lit(glm::vec3(0.2f, 0.19f, 0.2f)));
    float hw = w * 0.5f, hd = d * 0.5f, top = plinth;
    for (int i = 0; i < storeys; ++i) {
        const float o = jetty * static_cast<float>(i);
        hw = w * 0.5f + o;
        hd = d * 0.5f + o;
        box(0.0f, top + storey * 0.5f, 0.0f, {hw * 2.0f, storey, hd * 2.0f}, Lit(wall * b.R(0.9f, 1.08f)));
        if (!boarded) { // the timber frame: corner posts, a beam round the top of each storey, braces on the front
            for (const float sx : {-1.0f, 1.0f}) {
                for (const float sz : {-1.0f, 1.0f}) box(sx * (hw - 0.08f), top + storey * 0.5f, sz * (hd - 0.08f), {0.24f, storey, 0.24f}, timber);
                box(sx * hw * 0.5f, top + storey * 0.5f, hd + 0.02f, {0.12f, storey * 1.1f, 0.06f}, timber, 0.0f, sx * 0.6f);
            }
        } else { // the boards' lines
            for (int k = 1; k < 6; ++k) box(0.0f, top + storey * static_cast<float>(k) / 6.0f, 0.0f, {hw * 2.0f + 0.04f, 0.04f, hd * 2.0f + 0.04f}, Lit(wall * 0.6f));
        }
        box(0.0f, top + storey - 0.1f, 0.0f, {hw * 2.0f + 0.08f, 0.2f, hd * 2.0f + 0.08f}, timber);
        if (o > 0.0f) { // joists showing under the jetty
            for (float x = -hw + 0.5f; x < hw; x += 0.8f) box(x, top + 0.05f, hd - o * 0.5f, {0.14f, 0.14f, o + 0.1f}, timber);
        }
        // Windows: dark, small-paned, on the front and both sides; boarded over on a decaying house, now and then.
        const int across = std::max(1, static_cast<int>((hw * 2.0f) / 2.6f));
        for (int k = 0; k < across; ++k) {
            const float x = -hw + (static_cast<float>(k) + 0.5f) * hw * 2.0f / static_cast<float>(across);
            if (i == 0 && std::abs(x) < 1.0f) continue; // the door
            box(x, top + 1.45f, hd + 0.03f, {0.75f, 0.9f, 0.06f}, dark);
            box(x, top + 0.95f, hd + 0.08f, {0.95f, 0.1f, 0.16f}, timber);
            if (decaying && b.Chance(0.4f)) {
                box(x, top + 1.45f, hd + 0.1f, {1.0f, 0.13f, 0.05f}, plank, 0.0f, 0.5f);
                box(x, top + 1.45f, hd + 0.12f, {1.0f, 0.13f, 0.05f}, plank, 0.0f, -0.45f);
            }
        }
        for (const float sx : {-1.0f, 1.0f}) {
            if (b.Chance(0.3f)) continue;
            box(sx * (hw + 0.03f), top + 1.45f, b.R(-hd * 0.4f, hd * 0.4f), {0.06f, 0.9f, 0.75f}, dark);
        }
        top += storey;
    }
    b.Collision().AddBox(L(0.0f, top * 0.5f, 0.0f), {w + jetty * 2.0f * static_cast<float>(storeys - 1), top, d + jetty * 2.0f * static_cast<float>(storeys - 1)}, yaw);

    // The door, under a little hood on its brackets.
    box(0.0f, plinth + 1.05f, hd - (storeys > 1 ? jetty * static_cast<float>(storeys - 1) : 0.0f) + 0.03f, {1.1f, 2.1f, 0.08f}, Lit(glm::vec3(0.1f, 0.075f, 0.055f)));
    const float frontZ = d * 0.5f; // the ground floor's front
    box(0.0f, plinth + 2.3f, frontZ + 0.3f, {1.6f, 0.12f, 0.7f}, roofColor, -0.25f);

    // The roof: two slopes from the eaves to the ridge, and the gable ends filled in under them.
    const float spanHalf = ridgeAcross ? hd : hw;   // the slopes run across this half-width
    const float length = (ridgeAcross ? hw : hd) * 2.0f + 0.6f;
    const float rise = spanHalf * std::tan(pitch), slant = spanHalf / std::cos(pitch) + 0.35f;
    const int holeSide = decaying && b.Chance(0.6f) ? (b.Chance(0.5f) ? 1 : -1) : 0;
    for (const float side : {-1.0f, 1.0f}) {
        const float sag = decaying ? b.R(-0.05f, 0.05f) : 0.0f;
        const glm::vec3 size = ridgeAcross ? glm::vec3(length, 0.22f, slant) : glm::vec3(slant, 0.22f, length);
        const float px = ridgeAcross ? 0.0f : side * spanHalf * 0.5f, pz = ridgeAcross ? side * spanHalf * 0.5f : 0.0f;
        const float tiltP = ridgeAcross ? side * pitch + sag : 0.0f, tiltR = ridgeAcross ? 0.0f : -side * pitch + sag;
        box(px, top + rise * 0.5f + 0.05f, pz, size, roofColor, tiltP, tiltR);
        if (static_cast<int>(side) == holeSide) { // fallen in here, the rafters bare
            const float along = b.R(-length * 0.25f, length * 0.25f);
            const glm::vec3 hole = ridgeAcross ? glm::vec3(b.R(1.0f, 1.8f), 0.26f, slant * 0.45f) : glm::vec3(slant * 0.45f, 0.26f, b.R(1.0f, 1.8f));
            box(px + (ridgeAcross ? along : 0.0f), top + rise * 0.5f + 0.05f, pz + (ridgeAcross ? 0.0f : along), hole, dark, tiltP, tiltR);
            for (const float k : {-0.35f, 0.35f}) {
                const glm::vec3 rafter = ridgeAcross ? glm::vec3(0.1f, 0.1f, slant * 0.5f) : glm::vec3(slant * 0.5f, 0.1f, 0.1f);
                box(px + (ridgeAcross ? along + k : 0.0f), top + rise * 0.5f + 0.06f, pz + (ridgeAcross ? 0.0f : along + k), rafter, timber, tiltP, tiltR);
            }
            for (int k = 0; k < 4; ++k) { // what came off it, on the ground below
                const float out = (ridgeAcross ? hd : hw) + b.R(0.6f, 1.6f);
                const glm::vec3 at = ridgeAcross ? L(along + b.R(-1.0f, 1.0f), 0.05f, side * out) : L(side * out, 0.05f, along + b.R(-1.0f, 1.0f));
                b.Mesh().AddBox(Transform(at, {b.R(0.4f, 0.8f), 0.06f, b.R(0.25f, 0.5f)}, b.R(0.0f, kPi)), plank);
            }
        }
    }
    for (const float end : {-1.0f, 1.0f}) { // the gables, stepped up under the roof (each step as wide as the roof is at its top, so none pokes through)
        constexpr int kSteps = 8;
        for (int k = 0; k < kSteps; ++k) {
            const float y = top + rise * (static_cast<float>(k) + 0.5f) / static_cast<float>(kSteps);
            const float half = spanHalf * (1.0f - static_cast<float>(k + 1) / static_cast<float>(kSteps));
            if (half <= 0.05f) break;
            if (ridgeAcross) box(end * (hw - 0.05f), y, 0.0f, {0.1f, rise / kSteps + 0.01f, half * 2.0f}, Lit(wall * 0.95f));
            else box(0.0f, y, end * (hd - 0.05f), {half * 2.0f, rise / kSteps + 0.01f, 0.1f}, Lit(wall * 0.95f));
        }
    }
    // The chimney, at one end, standing up past the ridge.
    {
        const float end = b.Chance(0.5f) ? -1.0f : 1.0f;
        const float cx = ridgeAcross ? end * (hw - 0.6f) : b.R(-0.6f, 0.6f), cz = ridgeAcross ? b.R(-0.6f, 0.6f) : end * (hd - 0.6f);
        const float h = top + rise + b.R(0.6f, 1.4f);
        box(cx, h * 0.5f, cz, {0.75f, h, 0.75f}, Lit(glm::vec3(0.22f, 0.2f, 0.2f) * b.R(0.8f, 1.1f)), 0.0f, decaying ? b.R(-0.06f, 0.06f) : 0.0f);
        box(cx, h + 0.05f, cz, {0.9f, 0.15f, 0.9f}, Lit(glm::vec3(0.16f)));
    }
    // A dormer: a little gabled window standing out of the front slope.
    if (ridgeAcross && pitch > 0.7f && b.Chance(0.45f)) {
        const float dz = hd * 0.45f, dy = top + rise * 0.55f;
        box(0.0f, dy, dz, {1.4f, 1.3f, 1.2f}, Lit(wall * 0.95f));
        box(0.0f, dy, dz + 0.62f, {0.6f, 0.7f, 0.05f}, dark);
        for (const float side : {-1.0f, 1.0f}) box(side * 0.45f, dy + 0.85f, dz + 0.1f, {1.05f, 0.14f, 1.5f}, roofColor, 0.0f, -side * 0.8f);
    }
    // A lean-to against one side: a shed with a single sloping roof.
    if (b.Chance(0.3f)) {
        const float side = b.Chance(0.5f) ? -1.0f : 1.0f;
        const float sw = b.R(1.6f, 2.4f), sd = d * b.R(0.5f, 0.8f), sh = 2.0f;
        const float sx = side * (w * 0.5f + sw * 0.5f), sz = b.R(-d * 0.5f + sd * 0.5f, d * 0.5f - sd * 0.5f) - 0.3f;
        box(sx, sh * 0.5f, sz, {sw, sh, sd}, Lit(glm::vec3(0.12f, 0.09f, 0.07f) * b.R(0.8f, 1.2f)));
        box(sx, sh + 0.3f, sz, {sw + 0.4f, 0.16f, sd + 0.4f}, roofColor, 0.0f, -side * 0.3f);
        b.Collision().AddBox(L(sx, sh * 0.5f, sz), {sw, sh, sd}, yaw);
    }
    if (decaying) {
        // Plaster fallen away in patches, the dark laths and stone behind showing, a heap of it below.
        for (int k = 0; k < 1 + static_cast<int>(b.R(0.0f, 2.99f)); ++k) {
            const float side = b.Chance(0.5f) ? -1.0f : 1.0f;
            const float z = b.R(-d * 0.5f + 0.6f, d * 0.5f - 0.6f), y = b.R(0.8f, std::min(top - 0.5f, 4.0f));
            box(side * (w * 0.5f + 0.04f), y, z, {0.05f, b.R(0.5f, 1.1f), b.R(0.6f, 1.5f)}, Lit(glm::vec3(0.1f, 0.08f, 0.065f)), b.R(-0.3f, 0.3f));
            if (b.Chance(0.6f)) b.RubblePile(L(side * (w * 0.5f + 0.7f), 0.0f, z), 0.7f, 5, 0.1f);
        }
        // Ivy up a corner.
        if (b.Chance(0.5f)) {
            const float sx = b.Chance(0.5f) ? -1.0f : 1.0f, sz = b.Chance(0.5f) ? -1.0f : 1.0f;
            for (int k = 0; k < 7; ++k) {
                const float h = b.R(1.0f, std::min(top, 5.0f));
                box(sx * (w * 0.5f + 0.06f), h * 0.5f, sz * (d * 0.5f - b.R(0.1f, 1.4f)), {0.1f, h, b.R(0.3f, 0.7f)}, Lit(glm::vec3(0.05f, 0.09f, 0.04f) * b.R(0.8f, 1.3f)));
            }
        }
    }
    return glm::vec2(g.x, g.z) + face * (frontZ + 0.7f);
}

} // namespace

void Dreadwood(PropBuilder& b)
{
    const auto clearOfTown = [](glm::vec2 p, float margin) {
        return glm::distance(p, kDreadmere) > kDreadmereRadius + margin && glm::distance(p, kDreadmereHall) > 26.0f + margin;
    };
    const float reach = kDreadwoodRadius + 40.0f;

    // The trees, close-set: black twisted trees, tall dark pines, and dead ones standing bare among them.
    for (int i = 0; i < 16000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * reach;
        const glm::vec2 p = kDreadwood + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float dread = DreadwoodAt(p.x, p.y);
        if (dread < 0.25f || !b.Chance(0.3f * dread) || CoastDistance(p.x, p.y) < 7.0f) continue;
        if (TrailDistance(p.x, p.y) < 5.0f || !clearOfTown(p, 4.0f)) continue;
        const float kind = b.R(0.0f, 1.0f);
        if (kind < 0.35f) {
            GnarledTree(b, p);
        } else if (kind < 0.75f) {
            b.PineTree(At(p), b.R(12.0f, 22.0f));
        } else {
            b.DeadTree(At(p));
        }
    }
    // The floor: thorny undergrowth, grey stones, fallen trunks, pale toadstools, fog lying in the hollows, lone graves
    // with no names, and now and then a pair of eyes glinting red in the dark.
    for (int i = 0; i < 7000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * reach;
        const glm::vec2 p = kDreadwood + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float dread = DreadwoodAt(p.x, p.y);
        if (dread < 0.3f || CoastDistance(p.x, p.y) < 5.0f) continue;
        const float trail = TrailDistance(p.x, p.y);
        const float roll = b.R(0.0f, 1.0f);
        if (roll < 0.4f) {
            if (trail > 3.0f) b.Bush(At(p), b.R(0.5f, 1.3f));
        } else if (roll < 0.52f) {
            if (trail > 4.0f) b.Rock(At(p, 0.2f), b.R(0.5f, 1.8f), 0.3f, true);
        } else if (roll < 0.56f) {
            if (trail > 6.0f) {
                const float yaw = b.R(0.0f, kPi);
                const glm::vec2 e = p + glm::vec2(std::cos(yaw), std::sin(yaw)) * b.R(4.0f, 9.0f);
                if (TrailDistance(e.x, e.y) > 4.0f) b.Log(At(p, 0.35f), At(e, 0.35f), b.R(0.3f, 0.5f), Lit(glm::vec3(0.07f, 0.06f, 0.055f)), 7);
            }
        } else if (roll < 0.68f) {
            if (trail > 2.5f) { // pale toadstools
                for (int k = 0; k < 3; ++k) {
                    const glm::vec3 g = At(p + glm::vec2(b.R(-0.5f, 0.5f), b.R(-0.5f, 0.5f)));
                    const float h = b.R(0.1f, 0.35f);
                    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, h * 0.5f, 0.0f), {0.06f, h, 0.06f}), 5, Lit(glm::vec3(0.5f, 0.48f, 0.42f)));
                    b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, h, 0.0f), {0.3f, 0.12f, 0.3f}), 3, 6, Glow(glm::vec3(0.45f, 0.55f, 0.35f) * 0.5f));
                }
            }
        } else if (roll < 0.8f) {
            // Fog: low, faint banks of grey drifting between the trunks.
            b.Mesh().AddSphere(Transform(At(p, b.R(0.2f, 0.8f)), glm::vec3(b.R(2.0f, 4.0f), b.R(0.25f, 0.5f), b.R(2.0f, 4.0f)), b.R(0.0f, kPi)), 3, 7,
                Glow(kFogGlow * 0.09f));
        } else if (roll < 0.82f) {
            if (trail > 8.0f) { // eyes in the dark
                const float yaw = b.R(0.0f, 2.0f * kPi);
                const glm::vec2 side(std::cos(yaw) * 0.14f, std::sin(yaw) * 0.14f);
                const float y = b.R(0.5f, 1.4f);
                for (const float s : {-1.0f, 1.0f}) b.Mesh().AddSphere(Transform(At(p + side * s, y), glm::vec3(0.06f)), 3, 5, Glow(glm::vec3(2.4f, 0.2f, 0.1f)));
            }
        } else if (roll < 0.835f) {
            if (trail > 5.0f) b.Gravestone(At(p, -0.1f), b.R(0.0f, 2.0f * kPi));
        } else {
            b.GrassTuft(At(p));
        }
    }
    // Along the trail down from the farm: old lamp posts, few of them still lit, and dead stumps by the way.
    float along = 0.0f;
    int lamp = 0;
    for (std::size_t i = 0; i + 1 < std::size(kSouthTrail); ++i) {
        const glm::vec2 a = kSouthTrail[i], c = kSouthTrail[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 dir = (c - a) / len, across(dir.y, -dir.x);
        for (float t = 0.0f; t < len; t += 1.0f) {
            const float d = along + t;
            if (d < 30.0f || std::fmod(d, 26.0f) >= 1.0f) continue;
            const glm::vec2 p = a + dir * t;
            if (!clearOfTown(p, 2.0f)) continue;
            const float side = lamp % 2 == 0 ? 1.0f : -1.0f;
            if (lamp++ % 3 != 2) {
                GloomLamp(b, p + across * (3.4f * side), lamp % 3 == 1);
            } else {
                b.Log(At(p + across * (3.8f * side), -0.2f), At(p + across * (3.8f * side), b.R(0.8f, 1.8f)), b.R(0.25f, 0.4f), Lit(glm::vec3(0.06f)), 6);
            }
        }
        along += len;
    }
}

void Dreadmere(PropBuilder& b)
{
    const glm::vec2 T = kDreadmere;
    const glm::vec4 timber = Lit(glm::vec3(0.07f, 0.055f, 0.045f));
    const glm::vec4 iron = Lit(glm::vec3(0.05f, 0.05f, 0.055f));

    // The way in from the north: a timber gate over the road, its crossbeam hung with the town's sign and a lantern.
    {
        const glm::vec2 g0 = T + glm::vec2(0.0f, kDreadmereRadius + 4.0f);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec3 g = At(g0 + glm::vec2(side * 3.6f, 0.0f));
            b.SolidBox(g + glm::vec3(0.0f, 2.8f, 0.0f), {0.55f, 6.0f, 0.55f}, timber);
        }
        const glm::vec3 m = At(g0);
        b.Mesh().AddBox(Transform(m + glm::vec3(0.0f, 5.6f, 0.0f), {9.0f, 0.45f, 0.5f}, 0.0f, 0.0f, 0.03f), timber);
        // The sign, hanging crooked (one chain let out further than the other).
        constexpr float kTilt = -0.09f;
        const glm::vec3 board = m + glm::vec3(0.0f, 4.55f, 0.0f);
        b.Mesh().AddBox(Transform(board, {3.6f, 1.0f, 0.12f}, 0.0f, 0.0f, kTilt), Lit(glm::vec3(0.12f, 0.09f, 0.07f)));
        for (const float side : {-1.0f, 1.0f}) {
            const float hang = 0.5f - kTilt * side * 1.4f; // from the beam down to its corner
            b.Mesh().AddBox(m + glm::vec3(side * 1.4f, 5.4f - hang * 0.5f, 0.0f), {0.04f, hang, 0.04f}, iron);
        }
        // Its name, daubed on both faces in pale paint.
        constexpr float kPixel = 0.058f;
        const float width = (9.0f * 6.0f - 1.0f) * kPixel;
        const glm::vec3 paint(0.66f, 0.6f, 0.48f);
        SignText(b, "DREADMERE", board + glm::vec3(-width * 0.5f, 0.0f, 0.06f), {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, kPixel, paint, kTilt, board);
        SignText(b, "DREADMERE", board + glm::vec3(width * 0.5f, 0.0f, -0.06f), {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, kPixel, paint, kTilt, board);
        b.Mesh().AddBox(m + glm::vec3(3.0f, 4.9f, 0.0f), {0.35f, 0.45f, 0.35f}, Glow(kGloomLight));
        b.ColorLight(m + glm::vec3(3.0f, 4.8f, 0.0f), kGloomLight * 0.7f, 14.0f);
    }

    // The square: a black stone well in its middle, the gallows beside it, a statue weathered past knowing.
    b.Well(At(T));
    {
        const glm::vec3 g = At(T + glm::vec2(-8.0f, 6.0f));
        b.SolidBox(g + glm::vec3(0.0f, 0.3f, 0.0f), {4.0f, 0.6f, 3.0f}, timber); // the platform
        for (const float side : {-1.0f, 1.0f}) b.Beam(g + glm::vec3(side * 1.6f, 0.6f, 0.0f), g + glm::vec3(side * 1.6f, 4.2f, 0.0f), 0.22f, timber);
        b.Beam(g + glm::vec3(-1.9f, 4.1f, 0.0f), g + glm::vec3(1.9f, 4.1f, 0.0f), 0.22f, timber);
        b.Mesh().AddBox(g + glm::vec3(0.0f, 3.62f, 0.0f), {0.05f, 0.95f, 0.05f}, Lit(glm::vec3(0.25f, 0.2f, 0.14f))); // the rope
        // And someone left hanging from it: a sack over the head, ragged clothes, limbs gone slack, turning a little
        // on the rope, feet dangling over the trapdoor.
        {
            const float turn = 0.5f, sway = 0.06f;
            const glm::vec4 rag = Lit(glm::vec3(0.11f, 0.1f, 0.09f)), sack = Lit(glm::vec3(0.36f, 0.3f, 0.2f));
            const glm::vec4 trousers = Lit(glm::vec3(0.08f, 0.075f, 0.08f)), skin = Lit(glm::vec3(0.42f, 0.4f, 0.36f));
            const glm::vec3 top = g + glm::vec3(0.0f, 3.15f, 0.0f);
            const auto at = [&](float x, float y, float z) { // the body's own frame, turned and leaning on the rope
                const glm::vec3 q(x * std::cos(turn) + z * std::sin(turn), y, -x * std::sin(turn) + z * std::cos(turn));
                return top + glm::vec3(q.x + sway * (-y), q.y, q.z);
            };
            b.Mesh().AddCylinder(Transform(at(0.0f, -0.08f, 0.0f), {0.16f, 0.1f, 0.16f}), 8, Lit(glm::vec3(0.25f, 0.2f, 0.14f))); // the noose
            b.Mesh().AddSphere(Transform(at(0.0f, -0.32f, 0.03f), {0.46f, 0.5f, 0.46f}, turn, 0.0f, 0.35f), 4, 8, sack); // the head, lolling
            b.Mesh().AddCone(Transform(at(0.0f, -0.08f, 0.0f), {0.3f, 0.2f, 0.3f}, 0.0f, kPi), 6, sack); // the sack gathered at the neck
            b.Mesh().AddBox(Transform(at(0.0f, -0.9f, 0.0f), {0.5f, 0.66f, 0.3f}, turn, 0.0f, sway), rag);    // the body
            b.Mesh().AddBox(Transform(at(0.0f, -1.28f, 0.0f), {0.54f, 0.16f, 0.32f}, turn, 0.0f, sway), rag); // a ragged hem
            for (const float s : {-1.0f, 1.0f}) {
                b.Log(at(s * 0.3f, -0.62f, 0.0f), at(s * 0.34f, -1.28f, 0.04f), 0.07f, rag, 5); // arms, hanging slack
                b.Mesh().AddSphere(Transform(at(s * 0.34f, -1.34f, 0.04f), glm::vec3(0.1f)), 3, 5, skin);
                b.Log(at(s * 0.12f, -1.3f, 0.0f), at(s * 0.13f, -2.0f, s * 0.04f), 0.085f, trousers, 5); // legs
                b.Mesh().AddBox(Transform(at(s * 0.13f, -2.05f, s * 0.04f + 0.06f), {0.14f, 0.1f, 0.24f}, turn - s * 0.2f, 0.5f), rag); // feet, toes down
            }
            b.Mesh().AddBox(g + glm::vec3(0.0f, 0.61f, 0.0f), {0.9f, 0.03f, 0.9f}, Lit(glm::vec3(0.02f))); // the trapdoor, open beneath
        }
    }
    b.Statue(At(T + glm::vec2(8.0f, -7.0f)), b.R(0.0f, 2.0f * kPi), 3.2f);
    // Lamps about the square and along the streets.
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) / 8.0f * 2.0f * kPi + kPi / 8.0f;
        GloomLamp(b, T + glm::vec2(std::cos(a), std::sin(a)) * (kDreadmereSquare + 1.5f), i % 2 == 0);
    }
    for (const glm::vec2 dir : {glm::vec2(0.0f, 1.0f), glm::vec2(0.0f, -1.0f), glm::vec2(1.0f, 0.0f), glm::vec2(-1.0f, 0.0f)}) {
        const glm::vec2 across(dir.y, -dir.x);
        for (int k = 0; k < 2; ++k) {
            const float out = 28.0f + 18.0f * static_cast<float>(k);
            GloomLamp(b, T + dir * out + across * (k == 0 ? 3.6f : -3.6f), true);
        }
    }

    // The chapel, in the east of the town (-X), its door on the east street, and its graveyard behind, fenced in
    // iron, crowded with crooked stones.
    const glm::vec2 chapel = T + glm::vec2(-34.0f, -14.0f);
    b.Chapel(At(chapel), 0.0f); // its door to the north, on the street
    b.ColorLight(At(chapel, 3.0f), glm::vec3(0.8f, 0.7f, 1.2f) * 0.5f, 12.0f);
    const glm::vec2 yard = T + glm::vec2(-34.0f, -40.0f), half(11.0f, 8.0f);
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 c0 = yard + glm::vec2(i == 0 || i == 3 ? -half.x : half.x, i < 2 ? -half.y : half.y);
        const glm::vec2 c1 = yard + glm::vec2(i == 0 || i == 1 ? half.x : -half.x, i == 0 || i == 3 ? -half.y : half.y);
        b.Fence(At(c0), At(c1), 0.25f, 1.3f);
    }
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 6; ++c) {
            if (b.Chance(0.15f)) continue;
            const glm::vec2 p = yard + glm::vec2(-8.5f + 3.4f * static_cast<float>(c), -5.0f + 3.2f * static_cast<float>(r)) + glm::vec2(b.R(-0.4f, 0.4f), b.R(-0.3f, 0.3f));
            b.Gravestone(At(p, -0.1f), b.R(-0.25f, 0.25f));
        }
    }
    b.DeadTree(At(yard + glm::vec2(9.0f, 6.0f)));

    // The houses: dark timber, packed along the streets in each quarter, their doors turned to the street.
    struct Lot { glm::vec2 at; float w, d; };
    std::vector<Lot> lots;
    for (const glm::vec2 dir : {glm::vec2(0.0f, 1.0f), glm::vec2(0.0f, -1.0f), glm::vec2(1.0f, 0.0f), glm::vec2(-1.0f, 0.0f)}) {
        const glm::vec2 across(dir.y, -dir.x);
        for (const float side : {-1.0f, 1.0f}) {
            for (float out = kDreadmereSquare + 9.0f; out < kDreadmereRadius - 4.0f; out += b.R(10.5f, 12.5f)) {
                const float w = b.R(6.5f, 8.0f), d = b.R(6.0f, 7.0f);
                lots.push_back({T + dir * out + across * (side * (4.2f + d * 0.5f + 0.6f)), w, d});
            }
        }
    }
    // A second row behind, further from the streets.
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) / 4.0f * 2.0f * kPi + kPi * 0.25f;
        for (const float r : {24.0f, 42.0f}) {
            for (const float off : {-0.18f, 0.18f}) {
                const float aa = a + off * (r < 30.0f ? 1.6f : 1.0f);
                lots.push_back({T + glm::vec2(std::cos(aa), std::sin(aa)) * r, b.R(6.0f, 7.5f), b.R(5.5f, 6.5f)});
            }
        }
    }
    std::vector<glm::vec2> built;
    for (const Lot& lot : lots) {
        if (DreadmereStreetDistance(lot.at.x, lot.at.y) < 4.0f + lot.d * 0.5f) continue;
        if (glm::distance(lot.at, chapel) < 13.0f || glm::distance(lot.at, yard) < 16.0f) continue; // the chapel's ground
        const glm::vec2 fromHall = glm::abs(lot.at - kDreadmereHall);
        if (fromHall.x < kHallHalfWidth + 9.0f && fromHall.y < kHallHalfDepth + 13.0f) continue; // the town hall's
        bool crowded = false;
        for (const glm::vec2 o : built) crowded = crowded || glm::distance(o, lot.at) < 9.5f;
        if (crowded) continue;
        built.push_back(lot.at);
        // Face the nearer street: whichever axis through the town the lot is closer to.
        const glm::vec2 rel = lot.at - T;
        const glm::vec2 face = std::abs(rel.x) < std::abs(rel.y) ? glm::vec2(rel.x > 0.0f ? -1.0f : 1.0f, 0.0f) : glm::vec2(0.0f, rel.y > 0.0f ? -1.0f : 1.0f);
        const float yaw = std::atan2(face.x, face.y);
        // Not every house has fared the same. Most still stand, if tired; many are going to ruin by degrees; and here
        // and there one has been given up altogether and fallen in.
        const float roll = b.R(0.0f, 1.0f);
        const bool abandoned = roll < 0.1f;
        const bool decaying = !abandoned && roll < 0.6f;
        const glm::vec3 g = At(lot.at);
        if (abandoned) {
            b.House(g, yaw, lot.w, lot.d, PropBuilder::HouseState::Collapsed);
            const glm::vec3 X(face.y, 0.0f, -face.x), Z(face.x, 0.0f, face.y);
            b.RubblePile(g + X * b.R(-lot.w * 0.5f, lot.w * 0.5f) + Z * (lot.d * 0.5f + 1.5f), 1.6f, 10, 0.2f);
            b.DeadTree(g + X * (lot.w * 0.5f + 2.5f));
            continue; // no light in it, and nothing else to keep up
        }
        const glm::vec2 door = TownHouse(b, g, face, lot.w, lot.d, decaying);
        if (!decaying && b.Chance(0.5f)) {
            // The sounder houses: a low fence round a scrap of garden at the side, or a woodpile by the wall.
            const glm::vec3 X(face.y, 0.0f, -face.x), Z(face.x, 0.0f, face.y);
            const float side = b.Chance(0.5f) ? -1.0f : 1.0f, hw = lot.w * 0.5f + 0.6f, hd = lot.d * 0.5f;
            if (b.Chance(0.5f)) {
                b.Fence(g + X * (side * (hw + 0.4f)) + Z * hd, g + X * (side * (hw + 3.2f)) + Z * hd, 0.2f, 0.8f);
                b.Fence(g + X * (side * (hw + 3.2f)) + Z * hd, g + X * (side * (hw + 3.2f)) - Z * hd, 0.3f, 0.8f);
            } else {
                b.Woodpile(g + X * (side * (hw + 0.9f)), yaw + kPi * 0.5f);
            }
        }
        // A window lit dimly here and there, and a lantern by some of the doors.
        if (b.Chance(decaying ? 0.2f : 0.5f)) {
            const glm::vec2 side(face.y, -face.x);
            const glm::vec3 g = At(door + side * 1.6f);
            b.Mesh().AddBox(g + glm::vec3(0.0f, 2.3f, 0.0f), {0.3f, 0.4f, 0.3f}, Glow(kGloomLight * 0.8f));
            if (b.Chance(0.5f)) b.ColorLight(g + glm::vec3(0.0f, 2.3f, 0.0f), kGloomLight * 0.45f, 8.0f);
        }
    }
    // The odds and ends of a town that keeps its doors shut: barrels, crates, a cart with no horse, a stall with
    // nothing on it, crows' perches of bare black trees in the yards.
    for (int i = 0; i < 26; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(kDreadmereSquare + 2.0f, kDreadmereRadius);
        const glm::vec2 p = T + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (DreadmereStreetDistance(p.x, p.y) < 3.6f) continue;
        const glm::vec2 fromHall = glm::abs(p - kDreadmereHall);
        bool clear = glm::distance(p, chapel) > 9.0f && glm::distance(p, yard) > 13.0f && (fromHall.x > kHallHalfWidth + 4.0f || fromHall.y > kHallHalfDepth + 10.0f);
        for (const glm::vec2 o : built) clear = clear && glm::distance(o, p) > 6.0f;
        if (!clear) continue;
        const float roll = b.R(0.0f, 1.0f);
        if (roll < 0.35f) {
            b.Barrel(At(p), b.Chance(0.2f), 0.2f);
        } else if (roll < 0.65f) {
            b.Crate(At(p), b.R(0.7f, 1.0f), 0.2f);
        } else if (roll < 0.8f) {
            b.DeadTree(At(p));
        } else {
            b.Woodpile(At(p), b.R(0.0f, kPi));
        }
    }
    b.Cart(At(T + glm::vec2(10.0f, 10.0f)), 0.6f, 0.1f, true);
    TownHall(b);
    b.MarketStall(At(T + glm::vec2(-9.0f, -8.0f)), kPi * 0.25f, false);
    b.MarketStall(At(T + glm::vec2(9.5f, 8.5f) + glm::vec2(-1.0f, -6.0f)), -kPi * 0.75f, false);
}

void HeroesGuild(PropBuilder& b)
{
    const glm::vec2 G = kGuild;
    auto P = [&](float x, float z, float up = 0.0f) { return At(G + glm::vec2(x, z), up); };
    const float y0 = Ground(G.x, G.y);
    const glm::vec4 pale = Lit(glm::vec3(0.62f, 0.6f, 0.66f));
    const glm::vec4 paleDark = Lit(glm::vec3(0.46f, 0.44f, 0.52f));
    const glm::vec4 slate = Lit(glm::vec3(0.16f, 0.12f, 0.24f));
    const glm::vec4 gold = Lit(glm::vec3(0.55f, 0.4f, 0.1f));
    const glm::vec4 wood = b.WoodColor();

    // The ring of standing stones about the clearing, open to the north where the trail comes in, a gate there.
    for (int i = 0; i < 20; ++i) {
        const float a = static_cast<float>(i) / 20.0f * 2.0f * kPi;
        if (std::abs(std::remainder(a - kPi * 0.5f, 2.0f * kPi)) < 0.2f) continue;
        const glm::vec2 q(std::cos(a) * 41.0f, std::sin(a) * 41.0f);
        RuneStone(b, P(q.x, q.y), std::atan2(-q.x, -q.y), b.R(4.0f, 5.5f), i % 2 == 0 ? kCyan : kViolet);
    }
    Arch(b, G + glm::vec2(0.0f, 41.0f), {0.0f, -1.0f}, 3.4f, 7.0f);

    // The court: a pool, and over it the great crystal, turning slowly in the air (it doesn't, but it looks as if it might).
    {
        const glm::vec3 c = P(0.0f, 6.0f);
        b.Mesh().AddCylinder(Transform(c + glm::vec3(0.0f, 0.3f, 0.0f), {12.0f, 0.8f, 12.0f}), 28, pale);
        b.Mesh().AddDisc(c + glm::vec3(0.0f, 0.62f, 0.0f), 5.4f, 28, Glow(glm::vec3(0.05f, 0.25f, 0.35f)));
        b.Collision().AddCylinder({c.x, c.z}, 6.0f, c.y - 0.5f, c.y + 0.7f);
        b.Mesh().AddCylinder(Transform(c + glm::vec3(0.0f, 1.0f, 0.0f), {1.6f, 1.6f, 1.6f}), 8, paleDark);
        Crystal(b, c + glm::vec3(0.0f, 5.0f, 0.0f), 5.0f, 1.8f, kCyan * 1.3f);
        for (int i = 0; i < 3; ++i) {
            const float a = static_cast<float>(i) / 3.0f * 2.0f * kPi;
            Crystal(b, c + glm::vec3(std::cos(a) * 3.0f, 4.0f + static_cast<float>(i) * 0.6f, std::sin(a) * 3.0f), 1.0f, 0.4f, kViolet, a);
        }
        b.ColorLight(c + glm::vec3(0.0f, 5.0f, 0.0f), kCyan * 1.2f, 26.0f);
    }

    // The guild hall: long, tall, pale stone, open along its front (north) between columns, a spire over the middle.
    {
        constexpr float X = 15.0f, Zf = -18.0f, Zb = -34.0f, H = 12.0f, T = 0.9f;
        const float zc = (Zf + Zb) * 0.5f, depth = Zf - Zb;
        b.SolidBox(P(0.0f, Zb + T * 0.5f, H * 0.5f - 0.5f), {X * 2.0f, H + 1.0f, T}, pale);
        for (const float s : {-1.0f, 1.0f}) {
            b.SolidBox(P(s * (X - T * 0.5f), zc, H * 0.5f - 0.5f), {T, H + 1.0f, depth}, pale);
            b.SolidBox(P(s * (X - 2.5f), Zf - T * 0.5f, H * 0.5f - 0.5f), {5.0f, H + 1.0f, T}, pale); // the front's ends
        }
        // Dressing: a plinth, stone courses, buttresses down the sides and back, a cornice under the eaves.
        b.Mesh().AddBox(P(0.0f, zc, 0.15f), {X * 2.0f + 0.8f, 0.7f, depth + 0.8f}, paleDark);
        for (float y = 1.6f; y < H; y += 1.6f) {
            b.Mesh().AddBox(P(0.0f, Zb - 0.02f, y), {X * 2.0f + 0.05f, 0.07f, T + 0.08f}, paleDark);
            for (const float s : {-1.0f, 1.0f}) b.Mesh().AddBox(P(s * (X - T * 0.5f), zc, y), {T + 0.08f, 0.07f, depth + 0.02f}, paleDark);
        }
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {Zb + 0.6f, zc - 2.7f, zc + 2.7f}) {
                b.Mesh().AddBox(P(s * (X + 0.4f), z, H * 0.5f - 0.6f), {0.9f, H - 1.0f, 1.0f}, pale);
                b.Mesh().AddBox(Transform(P(s * (X + 0.4f), z, H - 0.6f), {0.9f, 0.6f, 1.0f}, 0.0f, 0.0f, s * 0.5f), paleDark);
            }
            for (const float x : {X * 0.5f, X - 1.0f}) b.Mesh().AddBox(P(s * x, Zb - 0.4f, H * 0.5f - 0.6f), {1.0f, H - 1.0f, 0.9f}, pale);
        }
        b.Mesh().AddBox(P(0.0f, zc, H + 0.95f), {X * 2.0f + 1.0f, 0.5f, depth + 1.0f}, paleDark);
        // Tall glowing lancet windows down each side.
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {zc - 5.4f, zc, zc + 5.4f}) {
                const glm::vec3 w = P(s * (X + 0.02f), z, 6.5f);
                b.Mesh().AddBox(w, {0.05f, 4.2f, 1.2f}, Glow(kCyan * 0.35f));
                b.Mesh().AddBox(w + glm::vec3(0.0f, 2.25f, 0.0f), {0.12f, 0.3f, 1.5f}, paleDark);
                b.Mesh().AddBox(w - glm::vec3(0.0f, 2.2f, 0.0f), {0.2f, 0.18f, 1.6f}, paleDark);
                b.Mesh().AddBox(w, {0.08f, 4.2f, 0.08f}, paleDark);
            }
        }
        // The front: columns, an entablature carved with glowing runes.
        for (const float x : {-8.0f, -4.0f, 0.0f, 4.0f, 8.0f}) {
            if (x == 0.0f) continue;
            const glm::vec3 g = P(x, Zf - 0.4f);
            b.Mesh().AddCylinder(Transform({g.x, y0 + H * 0.5f - 0.3f, g.z}, {1.1f, H, 1.1f}), 20, pale);
            b.Mesh().AddCylinder(Transform({g.x, y0 + 0.2f, g.z}, {1.7f, 0.4f, 1.7f}), 20, paleDark);
            b.Mesh().AddCylinder(Transform({g.x, y0 + 0.55f, g.z}, {1.4f, 0.3f, 1.4f}), 20, pale);
            b.Mesh().AddCylinder(Transform({g.x, y0 + H - 0.75f, g.z}, {1.45f, 0.35f, 1.45f}), 20, paleDark);
            b.Mesh().AddBox({g.x, y0 + H - 0.45f, g.z}, {1.7f, 0.3f, 1.7f}, pale);
            for (int f = 0; f < 10; ++f) {
                const float a = static_cast<float>(f) / 10.0f * 2.0f * kPi;
                b.Mesh().AddBox(Transform({g.x + std::cos(a) * 0.54f, y0 + H * 0.5f - 0.2f, g.z + std::sin(a) * 0.54f}, {0.05f, H - 2.0f, 0.1f}, -a), paleDark);
            }
            b.Collision().AddCylinder({g.x, g.z}, 0.6f, y0 - 0.5f, y0 + H);
        }
        b.Mesh().AddBox(P(0.0f, Zf - 0.4f, H + 0.4f), {X * 2.0f + 0.4f, 1.6f, 1.4f}, paleDark);
        for (int i = 0; i < 12; ++i) {
            b.Mesh().AddBox(P(-11.0f + static_cast<float>(i) * 2.0f, Zf - 1.15f, H + 0.4f), {1.1f, 0.18f, 0.05f}, Glow(kCyan));
        }
        // The roof, pitched, and the spire rising over the middle, crowned with a crystal you can see from the trail.
        const float rise = 6.0f, run = depth * 0.5f + 0.8f;
        const float slope = std::sqrt(rise * rise + run * run), angle = std::atan2(rise, run);
        for (const float s : {-1.0f, 1.0f}) {
            b.Mesh().AddBox(Transform(P(0.0f, zc + s * run * 0.5f, H + 1.2f + rise * 0.5f), {X * 2.0f + 1.6f, 0.4f, slope}, 0.0f, s * angle), slate);
            for (int c = 1; c < 8; ++c) {
                const float t = static_cast<float>(c) / 8.0f;
                const float shade = 0.85f + 0.1f * static_cast<float>(c % 3);
                b.Mesh().AddBox(Transform(P(0.0f, zc + s * run * (1.0f - t), H + 1.42f + rise * t), {X * 2.0f + 1.6f, 0.08f, 0.5f}, 0.0f, s * angle),
                    glm::vec4(glm::vec3(slate) * shade, slate.a));
            }
        }
        for (const float x : {-X, X}) {
            const glm::vec3 a = P(x, Zb, H + 1.2f), c = P(x, Zf, H + 1.2f), top = P(x, zc, H + 1.2f + rise);
            b.Mesh().AddTriangle({a.x, y0 + H + 1.2f, a.z}, {top.x, y0 + H + 1.2f + rise, top.z}, {c.x, y0 + H + 1.2f, c.z}, pale);
            b.Mesh().AddTriangle({a.x, y0 + H + 1.2f, a.z}, {c.x, y0 + H + 1.2f, c.z}, {top.x, y0 + H + 1.2f + rise, top.z}, pale);
        }
        const glm::vec3 sp = P(0.0f, zc);
        b.Mesh().AddBox({sp.x, y0 + H + rise + 4.0f, sp.z}, {4.4f, 8.0f, 4.4f}, pale);
        for (int i = 0; i < 4; ++i) b.Mesh().AddBox(Transform({sp.x, y0 + H + rise + 6.0f, sp.z}, {4.6f, 1.6f, 0.4f}, static_cast<float>(i) * kPi * 0.5f), Glow(kViolet * 0.7f));
        parts::PyramidRoof(b, {sp.x, y0 + H + rise + 8.0f, sp.z}, 5.4f / 2.84f, 5.4f / 2.84f, 10.0f, slate);
        Crystal(b, {sp.x, y0 + H + rise + 20.5f, sp.z}, 3.0f, 1.2f, kViolet * 1.5f);
        b.ColorLight({sp.x, y0 + H + rise + 20.0f, sp.z}, kViolet * 1.2f, 40.0f);
        // Within: a dais at the back with the guildmaster's chair, banners, long tables, braziers.
        b.SolidBox(P(0.0f, Zb + 2.6f, 0.25f), {14.0f, 0.5f, 3.6f}, paleDark);
        {
            const glm::vec3 t = P(0.0f, Zb + 1.9f, 0.5f);
            b.SolidBox(t + glm::vec3(0.0f, 0.6f, 0.0f), {1.6f, 1.2f, 1.2f}, gold);
            b.Mesh().AddBox(t + glm::vec3(0.0f, 2.2f, -0.45f), {1.8f, 3.2f, 0.3f}, slate);
            Crystal(b, t + glm::vec3(0.0f, 4.3f, -0.45f), 0.9f, 0.45f, kAmber);
        }
        for (const float x : {-11.0f, -7.0f, 7.0f, 11.0f}) b.Banner(P(x, Zb + T + 0.1f, 9.5f), 5.5f, 0.0f, 0.0f);
        for (const float x : {-8.0f, 8.0f}) {
            b.SolidBox(P(x, zc + 0.5f, 0.8f), {1.4f, 0.12f, 8.0f}, wood);
            for (const float s : {-1.0f, 1.0f}) b.SolidBox(P(x + s * 1.3f, zc + 0.5f, 0.4f), {0.45f, 0.1f, 7.6f}, wood);
            b.Mesh().AddBox(P(x, zc + 0.5f, 0.4f), {1.0f, 0.8f, 7.0f}, wood);
        }
        for (const float x : {-12.5f, 12.5f}) {
            const glm::vec3 g = P(x, Zb + 4.5f);
            b.SolidBox(g + glm::vec3(0.0f, 0.5f, 0.0f), {0.8f, 1.0f, 0.8f}, paleDark);
            b.Fire(g + glm::vec3(0.0f, 1.0f, 0.0f), 0.5f, 10.0f);
        }
    }

    // The mages' tower: tall, pale, its roof steep and violet, a crystal floating over it; rune bands round it.
    {
        const glm::vec3 g = P(-27.0f, -22.0f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 10.0f, 0.0f), {10.0f, 21.0f, 10.0f}), 16, pale);
        b.Collision().AddCylinder({g.x, g.z}, 5.0f, g.y - 0.5f, g.y + 20.0f);
        for (const float y : {6.0f, 13.0f}) b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, y, 0.0f), {10.3f, 0.4f, 10.3f}), 16, Glow(kCyan * 0.6f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 20.6f, 0.0f), {11.4f, 0.6f, 11.4f}), 16, paleDark);
        parts::ConeRoof(b, g + glm::vec3(0.0f, (26.0f) - (10.5f) * 0.5f, 0.0f), (11.0f) * 0.5f, 10.5f, Lit(glm::vec3(0.22f, 0.1f, 0.36f)), 16);
        Crystal(b, g + glm::vec3(0.0f, 33.5f, 0.0f), 2.4f, 1.0f, kCyan * 1.3f);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) / 6.0f * 2.0f * kPi;
            b.Mesh().AddBox(Transform(g + glm::vec3(std::cos(a) * 5.02f, 16.5f, std::sin(a) * 5.02f), {1.0f, 1.8f, 0.1f}, std::atan2(std::cos(a), std::sin(a))), Glow(kAmber * 0.8f));
        }
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.4f, 5.0f), {1.6f, 2.8f, 0.2f}), Lit(glm::vec3(0.16f, 0.1f, 0.06f)));
    }
    // The mages' rune circle on the lawn, crystals hanging over it.
    {
        const glm::vec3 c = P(-22.0f, 12.0f);
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) / 16.0f * 2.0f * kPi;
            b.Mesh().AddBox(Transform(c + glm::vec3(std::cos(a) * 4.5f, 0.04f, std::sin(a) * 4.5f), {0.9f, 0.05f, 0.25f}, -a), Glow(kCyan * 0.8f));
            if (i % 4 == 0) b.SolidBox(c + glm::vec3(std::cos(a) * 5.4f, 0.35f, std::sin(a) * 5.4f), {0.6f, 0.7f, 0.6f}, paleDark);
        }
        b.Mesh().AddDisc(c + glm::vec3(0.0f, 0.03f, 0.0f), 3.0f, 20, Glow(glm::vec3(0.1f, 0.25f, 0.45f)));
        for (int i = 0; i < 3; ++i) {
            const float a = static_cast<float>(i) / 3.0f * 2.0f * kPi + 0.4f;
            Crystal(b, c + glm::vec3(std::cos(a) * 1.6f, 2.4f + 0.3f * static_cast<float>(i), std::sin(a) * 1.6f), 0.9f, 0.4f, kViolet, a);
        }
        b.ColorLight(c + glm::vec3(0.0f, 2.0f, 0.0f), kViolet * 0.7f, 12.0f);
    }

    // The necromancers' tower: black, narrow, its top jagged, witch-fire green in its windows; their obelisk beside it.
    {
        const glm::vec4 black = Lit(glm::vec3(0.07f, 0.07f, 0.09f));
        const glm::vec3 g = P(27.0f, -22.0f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 9.0f, 0.0f), {9.0f, 19.0f, 9.0f}), 8, black);
        b.Collision().AddCylinder({g.x, g.z}, 4.5f, g.y - 0.5f, g.y + 18.0f);
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) / 8.0f * 2.0f * kPi;
            b.Mesh().AddCone(Transform(g + glm::vec3(std::cos(a) * 4.0f, 19.5f + (i % 2) * 0.8f, std::sin(a) * 4.0f), {1.0f, 2.4f + (i % 2) * 1.4f, 1.0f}), 4, black);
            if (i % 2 == 0) b.Mesh().AddBox(Transform(g + glm::vec3(std::cos(a) * 4.52f, 12.0f, std::sin(a) * 4.52f), {0.6f, 1.6f, 0.1f}, std::atan2(std::cos(a), std::sin(a))), Glow(kWitchGreen));
        }
        b.ColorLight(g + glm::vec3(0.0f, 21.0f, 0.0f), kWitchGreen * 0.7f, 18.0f);
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.4f, 4.5f), {1.4f, 2.8f, 0.2f}), Lit(glm::vec3(0.03f, 0.05f, 0.03f)));
        // The obelisk, skulls about its foot, green fire in a black bowl.
        const glm::vec3 o = P(33.0f, -11.0f);
        b.SolidBox(o + glm::vec3(0.0f, 0.4f, 0.0f), {2.0f, 0.8f, 2.0f}, black);
        b.Mesh().AddBox(o + glm::vec3(0.0f, 3.6f, 0.0f), {1.0f, 5.6f, 1.0f}, black);
        b.Mesh().AddCone(Transform(o + glm::vec3(0.0f, 6.9f, 0.0f), {1.1f, 1.0f, 1.1f}, kPi * 0.25f), 4, black);
        b.Collision().AddBox(o + glm::vec3(0.0f, 3.0f, 0.0f), {1.0f, 6.0f, 1.0f});
        for (int i = 0; i < 5; ++i) b.Mesh().AddBox(o + glm::vec3(-0.52f, 1.6f + static_cast<float>(i) * 0.9f, 0.0f), {0.04f, 0.5f, 0.3f}, Glow(kWitchGreen));
        for (int i = 0; i < 9; ++i) {
            const float a = static_cast<float>(i) / 9.0f * 2.0f * kPi;
            b.Mesh().AddSphere(Transform(o + glm::vec3(std::cos(a) * 2.2f, 0.18f, std::sin(a) * 2.2f), glm::vec3(0.34f, 0.3f, 0.36f), a), 3, 5,
                Lit(glm::vec3(0.75f, 0.72f, 0.62f)));
        }
        const glm::vec3 bowl = P(28.0f, -4.0f);
        b.Mesh().AddCylinder(Transform(bowl + glm::vec3(0.0f, 0.45f, 0.0f), {1.4f, 0.9f, 1.4f}), 8, black);
        b.Collision().AddCylinder({bowl.x, bowl.z}, 0.7f, bowl.y - 0.5f, bowl.y + 0.9f);
        for (int i = 0; i < 3; ++i) {
            b.Mesh().AddCone(Transform(bowl + glm::vec3(b.R(-0.2f, 0.2f), 1.3f + 0.15f * i, b.R(-0.2f, 0.2f)), {0.6f - 0.15f * i, 1.0f + 0.3f * i, 0.6f - 0.15f * i}, b.R(0.0f, kPi)), 5,
                Glow(kWitchGreen * (1.4f - 0.3f * i)));
        }
        b.ColorLight(bowl + glm::vec3(0.0f, 1.8f, 0.0f), kWitchGreen * 0.8f, 12.0f);
    }

    // The warriors' sparring ring: sand, a rope on posts round it, racks of spears and shields, straw men.
    {
        const glm::vec3 c = P(24.0f, 6.0f);
        b.Mesh().AddDisc(c + glm::vec3(0.0f, 0.04f, 0.0f), 7.0f, 24, Lit(glm::vec3(0.45f, 0.38f, 0.26f)));
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) / 12.0f * 2.0f * kPi, a2 = static_cast<float>(i + 1) / 12.0f * 2.0f * kPi;
            const glm::vec3 p0 = At(G + glm::vec2(24.0f + std::cos(a) * 7.3f, 6.0f + std::sin(a) * 7.3f));
            const glm::vec3 p1 = At(G + glm::vec2(24.0f + std::cos(a2) * 7.3f, 6.0f + std::sin(a2) * 7.3f));
            b.Beam(p0, p0 + glm::vec3(0.0f, 1.1f, 0.0f), 0.16f, wood);
            if (i != 9) b.Beam(p0 + glm::vec3(0.0f, 0.95f, 0.0f), p1 + glm::vec3(0.0f, 0.95f, 0.0f), 0.05f, Lit(glm::vec3(0.45f, 0.38f, 0.25f)));
        }
        const glm::vec3 rack = P(32.5f, 6.0f);
        b.Beam(rack + glm::vec3(0.0f, 1.2f, -1.5f), rack + glm::vec3(0.0f, 1.2f, 1.5f), 0.12f, wood);
        for (int i = 0; i < 4; ++i) b.Spear(P(32.6f, 4.8f + static_cast<float>(i) * 0.8f));
        b.Shield(P(31.7f, 3.0f, 1.0f));
        b.Shield(P(31.7f, 9.0f, 1.0f));
        for (const glm::vec2 d : {glm::vec2(19.0f, 0.0f), glm::vec2(29.0f, 0.5f)}) {
            const glm::vec3 g = P(d.x, d.y);
            b.Beam(g, g + glm::vec3(0.0f, 1.9f, 0.0f), 0.14f, wood);
            b.Beam(g + glm::vec3(-0.7f, 1.4f, 0.0f), g + glm::vec3(0.7f, 1.4f, 0.0f), 0.1f, wood);
            b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, 1.3f, 0.0f), {0.6f, 0.9f, 0.45f}), 4, 6, Lit(glm::vec3(0.5f, 0.42f, 0.2f)));
            b.Collision().AddCylinder({g.x, g.z}, 0.3f, g.y - 0.5f, g.y + 1.9f);
        }
    }

    // The archers' butts: straw targets at the clearing's edge, painted rings.
    for (const glm::vec2 d : {glm::vec2(27.0f, 21.0f), glm::vec2(25.5f, 27.0f)}) {
        const glm::vec3 g = P(d.x, d.y);
        const float yaw = std::atan2(-1.0f, 0.0f) + kPi * 0.5f; // facing back across the court (-X)
        b.Beam(g + glm::vec3(0.3f, 0.0f, -0.5f), g + glm::vec3(0.0f, 1.8f, 0.0f), 0.12f, wood);
        b.Beam(g + glm::vec3(0.3f, 0.0f, 0.5f), g + glm::vec3(0.0f, 1.8f, 0.0f), 0.12f, wood);
        const glm::vec3 c = g + glm::vec3(-0.1f, 1.3f, 0.0f);
        b.Mesh().AddCylinder(Transform(c, {1.6f, 0.3f, 1.6f}, yaw, 0.0f, kPi * 0.5f), 14, Lit(glm::vec3(0.55f, 0.47f, 0.25f)));
        b.Mesh().AddCylinder(Transform(c + glm::vec3(-0.06f, 0.0f, 0.0f), {1.0f, 0.3f, 1.0f}, yaw, 0.0f, kPi * 0.5f), 14, Lit(glm::vec3(0.5f, 0.1f, 0.08f)));
        b.Mesh().AddCylinder(Transform(c + glm::vec3(-0.1f, 0.0f, 0.0f), {0.4f, 0.3f, 0.4f}, yaw, 0.0f, kPi * 0.5f), 10, Lit(glm::vec3(0.7f, 0.6f, 0.2f)));
        b.Collision().AddCylinder({g.x, g.z}, 0.7f, g.y - 0.5f, g.y + 2.0f);
        for (int i = 0; i < 3; ++i) b.Arrow(c + glm::vec3(-0.25f, b.R(-0.4f, 0.4f), b.R(-0.4f, 0.4f)), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    // The bards' fire near the gate: logs to sit on round it.
    {
        const glm::vec3 c = P(-12.0f, 27.0f);
        b.Fire(c, 0.8f, 14.0f);
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast<float>(i) / 4.0f * 2.0f * kPi + 0.4f;
            const glm::vec2 m(std::cos(a) * 2.8f, std::sin(a) * 2.8f), t(-std::sin(a) * 1.1f, std::cos(a) * 1.1f);
            b.Log(At(G + glm::vec2(-12.0f, 27.0f) + m - t, 0.25f), At(G + glm::vec2(-12.0f, 27.0f) + m + t, 0.25f), 0.25f, wood, 7);
        }
    }

    // Crystal lamps round the court, banners on poles about the lawn.
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) / 10.0f * 2.0f * kPi + 0.31f;
        const glm::vec2 q(std::cos(a) * 28.5f, std::sin(a) * 28.5f);
        if (std::abs(q.x) < 4.0f && q.y > 0.0f) continue;
        CrystalLamp(b, G + q, i % 3 == 0);
    }
    for (const glm::vec2 q : {glm::vec2(-7.0f, 36.0f), glm::vec2(7.0f, 36.0f), glm::vec2(-36.0f, 0.0f), glm::vec2(36.0f, -2.0f)}) {
        const glm::vec3 g = P(q.x, q.y);
        b.Beam(g, g + glm::vec3(0.0f, 7.0f, 0.0f), 0.18f, wood);
        b.Banner(g + glm::vec3(0.0f, 6.8f, 0.0f), 3.5f, std::atan2(-q.x, -q.y), 0.0f);
    }
}

} // namespace mv::wood
