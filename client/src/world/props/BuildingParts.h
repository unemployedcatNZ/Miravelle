#pragma once

// Pieces shared by the town's buildings: a building's own frame to place boxes in, and the finer parts of a house
// (tiled roofs, framed windows with shutters, plank doors) built from it.
#include "world/props/PropBuilder.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace mv::parts {

inline glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
inline glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
constexpr float kPi = glm::pi<float>();

// A building's own frame: positions and boxes given in local coordinates (front along +Z), turned and placed.
struct Frame {
    PropBuilder& b;
    glm::mat4 L;
    float yaw;
    Frame(PropBuilder& builder, const glm::vec3& g, float y) : b(builder), L(glm::rotate(glm::translate(glm::mat4(1.0f), g), y, glm::vec3(0, 1, 0))), yaw(y) {}
    glm::vec3 P(float x, float y, float z) const { return glm::vec3(L * glm::vec4(x, y, z, 1.0f)); }
    void Box(float x, float y, float z, const glm::vec3& size, const glm::vec4& color, float turn = 0.0f, float pitch = 0.0f, float roll = 0.0f) const
    {
        b.Mesh().AddBox(Transform(P(x, y, z), size, yaw + turn, pitch, roll), color);
    }
    void Solid(float x, float y, float z, const glm::vec3& size, const glm::vec4& color) const { b.SolidBox(P(x, y, z), size, color, yaw); }
    // A pitched roof over a box `w` x `d` (half sizes) from `eaves` up to `ridge`, its ridge along local X; gables filled.
    void GableRoof(float w, float d, float eaves, float ridge, const glm::vec4& tiles, const glm::vec4& gable, float overhang = 0.5f) const
    {
        const float rise = ridge - eaves, run = d + overhang;
        const float slope = std::sqrt(rise * rise + run * run), angle = std::atan2(rise, run);
        const float width = w * 2.0f + overhang * 2.0f;
        // Laid in courses, each lapping the one below, over an underlay; shaded by place, so it needs no random numbers.
        const glm::vec3 at = P(0.0f, 0.0f, 0.0f);
        std::mt19937 shade(static_cast<unsigned>(std::abs(at.x * 97.0f + at.z * 61.0f + eaves * 13.0f)));
        std::uniform_real_distribution<float> vary(0.86f, 1.12f);
        const glm::vec3 tile(tiles);
        const int courses = std::max(3, static_cast<int>(slope / 0.5f));
        const float step = slope / static_cast<float>(courses);
        for (const float side : {-1.0f, 1.0f}) {
            Box(0.0f, eaves + rise * 0.5f - 0.1f, side * run * 0.5f, {width - 0.04f, 0.16f, slope}, glm::vec4(tile * 0.55f, tiles.a), 0.0f, side * angle);
            for (int c = 0; c < courses; ++c) {
                const float along = (static_cast<float>(c) + 0.5f) * step;
                Box(0.0f, ridge - along * std::sin(angle) + 0.02f, side * along * std::cos(angle), {width, 0.1f, step * 1.12f},
                    glm::vec4(tile * vary(shade) * (1.0f - 0.05f * static_cast<float>(c % 2)), tiles.a), 0.0f, side * (angle + 0.07f));
            }
            for (const float x : {-width * 0.5f + 0.06f, width * 0.5f - 0.06f}) {
                Box(x, eaves + rise * 0.5f + 0.02f, side * run * 0.5f, {0.12f, 0.34f, slope + 0.1f}, glm::vec4(tile * 0.6f, tiles.a), 0.0f, side * angle);
            }
        }
        Box(0.0f, ridge + 0.06f, 0.0f, {width + 0.1f, 0.22f, 0.34f}, glm::vec4(tile * 0.75f, tiles.a));
        for (const float x : {-w, w}) {
            const glm::vec3 a = P(x, eaves, -d), c = P(x, eaves, d), top = P(x, ridge, 0.0f);
            b.Mesh().AddTriangle(a, top, c, gable);
            b.Mesh().AddTriangle(a, c, top, gable);
        }
    }
    // A hipped roof: four slopes up to a point (a pyramid over the box).
    void HipRoof(float w, float d, float eaves, float height, const glm::vec4& tiles) const
    {
        b.Mesh().AddCone(Transform(P(0.0f, eaves + height * 0.5f, 0.0f), {w * 2.0f * 1.42f, height, d * 2.0f * 1.42f}, yaw + kPi * 0.25f), 4, tiles);
        // Raised hips along its four edges, lead flashing along the eaves, and a finial at the top.
        const glm::vec3 apex = P(0.0f, eaves + height, 0.0f);
        const glm::vec4 hip(glm::vec3(tiles) * 0.7f, tiles.a);
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-1.0f, 1.0f}) b.Beam(P(sx * w, eaves - 0.02f, sz * d), apex, 0.2f, hip);
        }
        Box(0.0f, eaves + 0.04f, 0.0f, {w * 2.0f + 0.2f, 0.14f, d * 2.0f + 0.2f}, hip);
        b.Mesh().AddCylinder(Transform(apex + glm::vec3(0.0f, 0.45f, 0.0f), {0.08f, 0.9f, 0.08f}), 6, glm::vec4(0.5f, 0.38f, 0.12f, 1.0f));
        b.Mesh().AddSphere(Transform(apex + glm::vec3(0.0f, 0.95f, 0.0f), glm::vec3(0.22f)), 3, 6, glm::vec4(0.55f, 0.4f, 0.1f, 1.0f));
    }
};

// The finer parts of a town house, in a Frame whose front faces +Z.
struct Trim {
    const Frame& f;
    std::mt19937& rng;
    float R(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
    bool Chance(float p) { return R(0.0f, 1.0f) < p; }

    // A pitched roof laid in courses of tiles, each course lapping the one below, with a ridge cap and bargeboards.
    void TiledRoof(float w, float d, float eaves, float ridge, const glm::vec3& tile, const glm::vec4& gable, const glm::vec4& board, float overhang, bool gables = true)
    {
        const float rise = ridge - eaves, run = d + overhang;
        const float slope = std::sqrt(rise * rise + run * run), angle = std::atan2(rise, run);
        const float width = w * 2.0f + overhang * 2.0f;
        const int courses = std::max(3, static_cast<int>(slope / 0.42f));
        const float step = slope / static_cast<float>(courses);
        for (const float side : {-1.0f, 1.0f}) {
            // An underlay so no light shows between the courses.
            f.Box(0.0f, eaves + rise * 0.5f - 0.08f, side * run * 0.5f, {width - 0.04f, 0.12f, slope}, Lit(tile * 0.55f), 0.0f, side * angle);
            for (int c = 0; c < courses; ++c) {
                const float along = (static_cast<float>(c) + 0.5f) * step; // from the ridge down
                const float z = side * along * std::cos(angle), y = ridge - along * std::sin(angle);
                const float shade = R(0.86f, 1.12f) * (1.0f - 0.05f * static_cast<float>(c % 2));
                f.Box(0.0f, y + 0.02f, z, {width + R(-0.02f, 0.02f), 0.09f, step * 1.12f}, Lit(tile * shade), 0.0f, side * (angle + 0.07f));
            }
            // Bargeboards along the gable's edges.
            for (const float x : {-w - overhang + 0.06f, w + overhang - 0.06f}) {
                f.Box(x, eaves + rise * 0.5f + 0.02f, side * run * 0.5f, {0.1f, 0.3f, slope + 0.1f}, board, 0.0f, side * angle);
            }
        }
        f.Box(0.0f, ridge + 0.06f, 0.0f, {width + 0.1f, 0.2f, 0.32f}, Lit(tile * 0.75f)); // the ridge cap
        for (const float x : {-w, w}) {
            if (!gables) break;
            const glm::vec3 a = f.P(x, eaves, -d), c = f.P(x, eaves, d), top = f.P(x, ridge, 0.0f);
            f.b.Mesh().AddTriangle(a, top, c, gable);
            f.b.Mesh().AddTriangle(a, c, top, gable);
        }
    }

    // A window: glass set back in a frame, crossed by mullions, a sill under it and shutters either side.
    void Window(float x, float y, float z, float w, float h, const glm::vec4& glass, const glm::vec4& frame, const glm::vec4& sill,
        const glm::vec4* shutter)
    {
        f.Box(x, y, z - 0.02f, {w, h, 0.06f}, glass);
        f.Box(x, y + h * 0.5f + 0.05f, z + 0.04f, {w + 0.2f, 0.1f, 0.12f}, frame);
        f.Box(x, y - h * 0.5f - 0.05f, z + 0.04f, {w + 0.2f, 0.1f, 0.12f}, frame);
        for (const float s : {-1.0f, 1.0f}) f.Box(x + s * (w * 0.5f + 0.05f), y, z + 0.04f, {0.1f, h, 0.12f}, frame);
        f.Box(x, y, z + 0.02f, {0.05f, h, 0.05f}, frame);
        f.Box(x, y + h * 0.12f, z + 0.02f, {w, 0.05f, 0.05f}, frame);
        f.Box(x, y - h * 0.5f - 0.13f, z + 0.12f, {w + 0.34f, 0.08f, 0.26f}, sill);
        if (shutter) {
            for (const float s : {-1.0f, 1.0f}) {
                const float sx = x + s * (w * 0.75f + 0.12f);
                f.Box(sx, y, z + 0.06f, {w * 0.5f, h + 0.06f, 0.05f}, *shutter);
                // Two battens across each.
                for (const float by : {-h * 0.3f, h * 0.3f}) f.Box(sx, y + by, z + 0.1f, {w * 0.5f - 0.04f, 0.07f, 0.04f}, Lit(glm::vec3(*shutter) * 0.7f));
            }
        }
        if (Chance(0.35f)) { // a box of flowers on the sill
            f.Box(x, y - h * 0.5f - 0.02f, z + 0.2f, {w + 0.1f, 0.18f, 0.2f}, Lit(glm::vec3(0.22f, 0.12f, 0.06f)));
            static const glm::vec3 kFlowers[] = {{0.7f, 0.12f, 0.12f}, {0.75f, 0.6f, 0.1f}, {0.6f, 0.25f, 0.6f}, {0.8f, 0.75f, 0.7f}};
            const glm::vec3 bloom = kFlowers[static_cast<int>(R(0.0f, 3.99f))];
            for (int k = 0; k < 4; ++k) {
                const float fx = x - w * 0.4f + w * 0.8f * (static_cast<float>(k) / 3.0f);
                f.Box(fx, y - h * 0.5f + 0.12f, z + 0.2f, {0.2f, 0.16f, 0.16f}, Lit(glm::vec3(0.12f, 0.28f, 0.08f)));
                f.Box(fx + R(-0.04f, 0.04f), y - h * 0.5f + 0.22f, z + 0.22f, {0.1f, 0.1f, 0.1f}, Lit(bloom * R(0.85f, 1.15f)));
            }
        }
    }

    // A plank door in a stone surround, with a step before it and iron straps across it.
    void Door(float x, float z, const glm::vec4& wood, const glm::vec4& stone)
    {
        f.Box(x, 1.15f, z - 0.02f, {0.95f, 2.3f, 0.08f}, wood);
        for (int k = 0; k < 4; ++k) f.Box(x - 0.36f + 0.24f * static_cast<float>(k), 1.15f, z + 0.03f, {0.03f, 2.25f, 0.03f}, Lit(glm::vec3(wood) * 0.6f));
        for (const float sy : {0.55f, 1.75f}) f.Box(x, sy, z + 0.04f, {0.8f, 0.07f, 0.03f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
        f.Box(x + 0.32f, 1.1f, z + 0.06f, {0.06f, 0.06f, 0.06f}, Lit(glm::vec3(0.5f, 0.38f, 0.12f)));
        f.Box(x, 2.42f, z + 0.05f, {1.35f, 0.24f, 0.16f}, stone);
        for (const float s : {-1.0f, 1.0f}) f.Box(x + s * 0.58f, 1.15f, z + 0.05f, {0.2f, 2.3f, 0.16f}, stone);
        f.Box(x, 0.06f, z + 0.3f, {1.3f, 0.14f, 0.5f}, stone);
    }
};


// A round tower's stonework: a sloping footing, a course of stone every few metres and corbels under its top.
inline void TowerStonework(PropBuilder& b, const glm::vec3& foot, float radius, float height, const glm::vec3& stone)
{
    b.Mesh().AddTaper(Transform(foot + glm::vec3(0.0f, 0.9f, 0.0f), {radius * 2.5f, 2.2f, radius * 2.5f}), 20, 0.82f, Lit(stone * 0.8f));
    for (float y = 2.6f; y < height - 1.2f; y += 2.4f) {
        b.Mesh().AddCylinder(Transform(foot + glm::vec3(0.0f, y, 0.0f), {radius * 2.06f, 0.14f, radius * 2.06f}), 20, Lit(stone * 0.78f));
    }
    const int corbels = std::max(10, static_cast<int>(radius * 4.0f));
    for (int i = 0; i < corbels; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(corbels);
        const glm::vec3 at = foot + glm::vec3(std::cos(a) * radius * 1.04f, height - 0.45f, std::sin(a) * radius * 1.04f);
        b.Mesh().AddBox(Transform(at, {0.34f, 0.7f, 0.5f}, std::atan2(-std::cos(a), -std::sin(a))), Lit(stone * 0.88f));
    }
}

// A tall conical roof laid in rings of tiles, each lapping the one above it, with a flared eave. `base` is the middle of
// its foot; `radius` how far out the eave reaches.
inline void ConeRoof(PropBuilder& b, const glm::vec3& base, float radius, float height, const glm::vec4& tile, int segments = 18)
{
    const glm::vec3 c(tile);
    b.Mesh().AddTaper(Transform(base + glm::vec3(0.0f, 0.12f, 0.0f), {radius * 2.12f, 0.3f, radius * 2.12f}), segments, 0.94f, Lit(c * 0.7f));
    const int tiers = std::max(5, static_cast<int>(height / 1.0f));
    for (int t = 0; t < tiers; ++t) {
        const float f0 = static_cast<float>(t) / static_cast<float>(tiers), f1 = static_cast<float>(t + 1) / static_cast<float>(tiers);
        const float y0 = height * f0 - (t > 0 ? 0.15f : 0.0f), y1 = height * f1;
        const float r0 = radius * (1.0f - f0) * 1.04f + (t == 0 ? 0.0f : 0.02f), r1 = radius * (1.0f - f1);
        const float shade = (t % 2 == 0 ? 1.0f : 0.88f) * (0.92f + 0.16f * f1);
        b.Mesh().AddTaper(Transform(base + glm::vec3(0.0f, (y0 + y1) * 0.5f, 0.0f), {r0 * 2.0f, y1 - y0, r0 * 2.0f}), segments,
            std::max(r1 / r0, 0.02f), Lit(c * shade));
    }
}

// A four-sided pyramid roof with raised hips, lead along its eaves and a finial. `base` is the middle of its foot;
// `hx`, `hz` its half-sizes there.
inline void PyramidRoof(PropBuilder& b, const glm::vec3& base, float hx, float hz, float height, const glm::vec4& tile, float yaw = 0.0f)
{
    b.Mesh().AddCone(Transform(base + glm::vec3(0.0f, height * 0.5f, 0.0f), {hx * 2.0f * 1.42f, height, hz * 2.0f * 1.42f}, yaw + kPi * 0.25f), 4, tile);
    const glm::vec3 apex = base + glm::vec3(0.0f, height, 0.0f);
    const glm::vec4 hip(glm::vec3(tile) * 0.7f, tile.a);
    const float c = std::cos(yaw), s = std::sin(yaw);
    auto at = [&](float x, float z) { return base + glm::vec3(x * c + z * s, 0.0f, -x * s + z * c); };
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) b.Beam(at(sx * hx, sz * hz) - glm::vec3(0.0f, 0.02f, 0.0f), apex, std::max(0.12f, hx * 0.04f), hip);
    }
    b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 0.05f, 0.0f), {hx * 2.0f + 0.2f, 0.14f, hz * 2.0f + 0.2f}, yaw), hip);
    b.Mesh().AddCylinder(Transform(apex + glm::vec3(0.0f, 0.45f, 0.0f), {0.08f, 0.9f, 0.08f}), 6, glm::vec4(0.5f, 0.38f, 0.12f, 1.0f));
    b.Mesh().AddSphere(Transform(apex + glm::vec3(0.0f, 0.95f, 0.0f), glm::vec3(0.22f)), 3, 6, glm::vec4(0.55f, 0.4f, 0.1f, 1.0f));
}

} // namespace mv::parts
