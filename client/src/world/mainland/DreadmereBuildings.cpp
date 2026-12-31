#include "world/mainland/DreadmereBuildings.h"
#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Dreadmere's town hall and its crowded, crooked houses.
namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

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

} // namespace mv::wood
