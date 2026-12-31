#pragma once

// Pieces and colours the hospital and its grounds share.

#include "world/props/BuildingParts.h"

#include <cmath>

namespace mv::greymarsh {

using parts::Frame;
using parts::kPi;
using parts::Lit;
inline const glm::vec3 kBrick{0.185f, 0.135f, 0.115f}; // soot-stained brick,
inline const glm::vec3 kDressed{0.33f, 0.325f, 0.29f}; // the paler stone round its openings,
inline const glm::vec3 kIron{0.045f, 0.045f, 0.048f};
inline const glm::vec3 kRust{0.15f, 0.07f, 0.035f};
inline const glm::vec3 kLinen{0.42f, 0.40f, 0.33f};
inline const glm::vec3 kDark{0.012f, 0.014f, 0.016f};
inline const glm::vec3 kPale{0.35f, 1.5f, 1.25f};      // the light that's still burning, though nobody lit it
inline const glm::vec3 kColdLight{0.42f, 1.25f, 1.2f};
inline glm::vec4 Steady(const glm::vec3& c) { return glm::vec4(c, 0.5f); } // a glow that never flickers

// Its emblem: a green cross on a pale disc. Not lit from anywhere, but it shows at night.
inline void Emblem(const Frame& f, float x, float y, float z, float size)
{
    f.b.Mesh().AddCylinder(Transform(f.P(x, y, z), {size * 1.5f, 0.1f, size * 1.5f}, f.yaw, kPi * 0.5f), 24, Lit(kDressed));
    const glm::vec4 green = Steady({0.16f, 1.0f, 0.66f});
    f.Box(x, y, z + 0.08f, {size, size * 0.3f, 0.06f}, green);
    f.Box(x, y, z + 0.08f, {size * 0.3f, size, 0.06f}, green);
}

// An iron bedstead, its head against local -Z. `state`: 0 made, 1 stripped to a stained mattress, 2 thrown on its side.
inline void Bed(PropBuilder& b, const glm::vec3& g, float yaw, int state)
{
    const Frame turned(b, g, yaw);
    if (state == 2) b.Collision().AddBox(turned.P(0.0f, 0.5f, 0.0f), {1.2f, 1.0f, 2.1f}, yaw);
    const float roll = state == 2 ? 1.35f : 0.0f;
    const glm::mat4 L = turned.L * glm::translate(glm::mat4(1.0f), {0.0f, state == 2 ? 0.52f : 0.0f, 0.0f}) * glm::rotate(glm::mat4(1.0f), roll, glm::vec3(0, 0, 1));
    const auto box = [&](glm::vec3 at, glm::vec3 size, const glm::vec4& c, float pitch = 0.0f) { b.Mesh().AddBox(L * Transform(at, size, 0.0f, pitch), c); };
    const auto P = [&](float x, float y, float z) { return glm::vec3(L * glm::vec4(x, y, z, 1.0f)); };
    const glm::vec4 iron = Lit(glm::mix(kIron * 1.6f, kRust, b.R(0.0f, 0.7f)));
    for (const float z : {-1.0f, 1.0f}) {
        const float h = z < 0.0f ? 1.25f : 0.9f;
        for (const float x : {-0.48f, 0.48f}) {
            b.Beam(P(x, 0.0f, z), P(x, h, z), 0.07f, iron);
            b.Mesh().AddSphere(L * Transform({x, h + 0.03f, z}, glm::vec3(0.12f)), 4, 7, iron);
        }
        b.Beam(P(-0.48f, h, z), P(0.48f, h, z), 0.06f, iron);
        for (float x = -0.32f; x < 0.4f; x += 0.16f) b.Beam(P(x, 0.45f, z), P(x, h, z), 0.035f, iron);
    }
    for (const float x : {-0.48f, 0.48f}) b.Beam(P(x, 0.42f, -1.0f), P(x, 0.42f, 1.0f), 0.07f, iron);
    if (state != 2) b.Collision().AddBox(turned.P(0.0f, 0.35f, 0.0f), {1.1f, 0.8f, 2.1f}, yaw);
    box({0.0f, 0.53f, 0.0f}, {0.9f, 0.2f, 1.9f}, Lit(kLinen * b.R(0.55f, 0.8f)));
    if (b.Chance(0.5f)) box({b.R(-0.15f, 0.15f), 0.635f, b.R(-0.4f, 0.4f)}, {0.5f, 0.02f, 0.6f}, Lit({0.1f, 0.045f, 0.03f})); // a stain best not asked about
    if (state == 0) {
        box({0.0f, 0.68f, -0.7f}, {0.62f, 0.15f, 0.36f}, Lit(kLinen * 1.1f), 0.12f);
        b.Mesh().AddCloth(10, 10, [&](float u, float v) { // the blanket, hanging off one side
            const float x = -0.75f + 1.25f * u, drop = std::max(0.0f, std::abs(x) - 0.46f);
            return P(x < -0.46f ? -0.5f - 0.1f * drop : x, 0.66f - drop * 1.6f + 0.015f * std::sin(v * 17.0f + u * 5.0f), -0.35f + 1.3f * v);
        }, Lit(kLinen * glm::vec3(0.5f, 0.62f, 0.6f)), Lit(kLinen * 0.4f));
    }
}

// A wicker-backed chair on two great wheels, turned to face nobody.
inline void WheeledChair(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    const glm::vec4 iron = Lit(kRust * 0.8f), wood = b.WoodColor(0.1f);
    b.Collision().AddBox(f.P(0.0f, 0.5f, 0.0f), {0.9f, 1.2f, 1.0f}, yaw);
    f.Box(0.0f, 0.62f, 0.05f, {0.6f, 0.08f, 0.6f}, wood);
    f.Box(0.0f, 1.05f, -0.28f, {0.6f, 0.85f, 0.07f}, wood, 0.0f, -0.12f);
    f.Box(0.0f, 0.2f, 0.62f, {0.5f, 0.05f, 0.28f}, wood);
    for (const float s : {-1.0f, 1.0f}) {
        f.Box(s * 0.34f, 0.9f, 0.05f, {0.07f, 0.06f, 0.6f}, wood);
        b.Beam(f.P(s * 0.26f, 0.6f, 0.3f), f.P(s * 0.22f, 0.2f, 0.6f), 0.05f, iron);
        const glm::vec3 hub = f.P(s * 0.42f, 0.46f, -0.05f);
        for (int i = 0; i < 14; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 14.0f, c = 2.0f * kPi * static_cast<float>(i + 1) / 14.0f;
            const glm::vec3 rim = f.P(s * 0.42f, 0.46f + 0.44f * std::cos(a), -0.05f + 0.44f * std::sin(a));
            b.Beam(rim, f.P(s * 0.42f, 0.46f + 0.44f * std::cos(c), -0.05f + 0.44f * std::sin(c)), 0.05f, iron);
            if (i % 2 == 0) b.Beam(hub, rim, 0.022f, iron);
        }
    }
}

void Lane(PropBuilder& b);
void Grounds(const Frame& f);

// What grows out on the marsh beyond the railings.
void Marsh(PropBuilder& b);

} // namespace mv::greymarsh
