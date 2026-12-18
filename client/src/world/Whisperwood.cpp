#include "Whisperwood.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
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
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, h * 0.5f, 0.0f), {r * 0.3f, h, r * 0.3f}), 5, Lit(glm::vec3(0.55f, 0.52f, 0.45f)));
        b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, h, 0.0f), {r * 1.6f, r * 0.7f, r * 1.6f}), 3, 6, Glow(cap));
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
        b.Mesh().AddSphere(Transform(c, glm::vec3(b.R(5.5f, 8.0f), b.R(3.5f, 5.0f), b.R(5.5f, 8.0f)), b.R(0.0f, kPi)), 4, 7, leaf);
        // Moss hanging down from the bough.
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 m = c + glm::vec3(b.R(-2.0f, 2.0f), -b.R(1.5f, 2.5f), b.R(-2.0f, 2.0f));
            b.Mesh().AddBox(Transform(m, {0.12f, b.R(1.5f, 3.0f), 0.12f}), Lit(glm::vec3(0.16f, 0.2f, 0.1f)));
        }
    }
    b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, h + 2.5f, 0.0f), glm::vec3(b.R(8.0f, 11.0f), b.R(5.0f, 7.0f), b.R(8.0f, 11.0f))), 4, 8, leaf);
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
        if (std::abs(std::remainder(mid - kPi, 2.0f * kPi)) < 0.22f) continue; // the gate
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
        // The front: columns, an entablature carved with glowing runes.
        for (const float x : {-8.0f, -4.0f, 0.0f, 4.0f, 8.0f}) {
            if (x == 0.0f) continue;
            const glm::vec3 g = P(x, Zf - 0.4f);
            b.Mesh().AddCylinder(Transform({g.x, y0 + H * 0.5f - 0.3f, g.z}, {1.1f, H, 1.1f}), 10, pale);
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
        }
        for (const float x : {-X, X}) {
            const glm::vec3 a = P(x, Zb, H + 1.2f), c = P(x, Zf, H + 1.2f), top = P(x, zc, H + 1.2f + rise);
            b.Mesh().AddTriangle({a.x, y0 + H + 1.2f, a.z}, {top.x, y0 + H + 1.2f + rise, top.z}, {c.x, y0 + H + 1.2f, c.z}, pale);
            b.Mesh().AddTriangle({a.x, y0 + H + 1.2f, a.z}, {c.x, y0 + H + 1.2f, c.z}, {top.x, y0 + H + 1.2f + rise, top.z}, pale);
        }
        const glm::vec3 sp = P(0.0f, zc);
        b.Mesh().AddBox({sp.x, y0 + H + rise + 4.0f, sp.z}, {4.4f, 8.0f, 4.4f}, pale);
        for (int i = 0; i < 4; ++i) b.Mesh().AddBox(Transform({sp.x, y0 + H + rise + 6.0f, sp.z}, {4.6f, 1.6f, 0.4f}, static_cast<float>(i) * kPi * 0.5f), Glow(kViolet * 0.7f));
        b.Mesh().AddCone(Transform({sp.x, y0 + H + rise + 13.0f, sp.z}, {5.4f, 10.0f, 5.4f}, kPi * 0.25f), 4, slate);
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
        b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 26.0f, 0.0f), {11.0f, 10.5f, 11.0f}), 16, Lit(glm::vec3(0.22f, 0.1f, 0.36f)));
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
