#include "world/mainland/Whisperwood.h"

#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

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
        if (TrailDistance(p.x, p.y) < 5.0f || HeadlandCoastDistance(p.x, p.y) < 6.0f) continue;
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

} // namespace mv::wood
