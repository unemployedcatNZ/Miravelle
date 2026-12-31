#pragma once

// Pieces and colours the abbey and its church share.

#include "world/props/BuildingParts.h"

#include <array>
#include <cmath>

namespace mv::dawnwatch {

using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;
inline const glm::vec3 kStone{0.40f, 0.355f, 0.275f}; // pale stone the colour of early light,
inline const glm::vec3 kTrim{0.49f, 0.44f, 0.345f};  // the finer stone of its carving,
inline const glm::vec3 kGold{0.55f, 0.32f, 0.065f};   // and gilding the weather hasn't got to yet
inline const glm::vec3 kLinen{0.62f, 0.58f, 0.50f};
inline const glm::vec3 kIron{0.05f, 0.048f, 0.045f};
inline const glm::vec3 kDark{0.016f, 0.015f, 0.018f};
inline const glm::vec3 kFlame{2.5f, 1.45f, 0.36f};    // the flame that never went out
inline const glm::vec3 kDawnLight{1.9f, 1.25f, 0.5f};

// The church's own measurements, in the abbey's frame: +z out of the great door, toward the causeway.
inline constexpr float W = 11.0f, kFront = 14.0f, kBack = -26.0f; // the middles of its walls

using Holes = std::array<glm::vec2, 2>; // the openings above one spot of a wall, each from x up to y

inline float Pointed(float d, float half, float spring, float rise) // the height of a pointed arch `d` from its middle; 0 past its sides
{
    const float t = std::abs(d) / half;
    return t >= 1.0f ? 0.0f : spring + rise * std::sqrt(1.0f - t * t) * (1.0f - 0.25f * t);
}

// A wall of dressed stone from a to c, built up in narrow strips so that it can be pierced by any opening and broken down
// to any line. `top(t)` is how high it stands `t` metres along, `holes(t)` what's open there.
template <typename Top, typename Open>
void Stonework(const Frame& f, glm::vec2 a, glm::vec2 c, float thick, float tall, const Top& top, const Open& holes)
{
    PropBuilder& b = f.b;
    const float len = glm::distance(a, c);
    const int n = static_cast<int>(std::round(len / 0.5f));
    const float w = len / static_cast<float>(n);
    const glm::vec2 dir = (c - a) / len;
    const float yaw = std::atan2(-dir.y, dir.x);
    const auto block = [&](float t, float wide, float y0, float y1, float deep, const glm::vec4& color) {
        if (y1 - y0 < 0.08f) return;
        const glm::vec2 p = a + dir * t;
        f.Box(p.x, (y0 + y1) * 0.5f, p.y, {wide, y1 - y0, deep}, color, yaw);
    };
    // Where it's broken it breaks in whole courses, a few stones wide.
    std::vector<float> height(static_cast<std::size_t>(n));
    float jag = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) * w, h = top(t);
        if (i % 2 == 0) jag = b.R(-0.5f, 0.4f);
        height[static_cast<std::size_t>(i)] = h >= tall ? h : std::max(0.4f, std::round((h + jag) / 0.42f) * 0.42f);
    }
    const auto open = [&](float t, float y0, float y1) {
        for (const glm::vec2 hole : holes(t)) if (hole.y > hole.x && y1 > hole.x && y0 < hole.y) return true;
        return false;
    };
    for (int i = 0; i < n; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) * w, h = height[static_cast<std::size_t>(i)];
        float y = -0.6f;
        for (const glm::vec2 hole : holes(t)) {
            if (hole.y <= hole.x) continue;
            block(t, w + 0.005f, y, std::min(hole.x, h), thick, Lit(kStone));
            y = hole.y;
        }
        block(t, w + 0.005f, y, h, thick, Lit(kStone));
    }
    // Single stones standing a little proud of the face, lighter or darker than their neighbours, and a plinth at its foot.
    for (int i = 0; i < static_cast<int>(len * tall * 0.85f); ++i) {
        const float t = b.R(0.6f, len - 0.6f), wide = b.R(0.5f, 1.1f), y = 0.42f * std::floor(b.R(1.0f, tall / 0.42f)), shade = b.R(0.76f, 1.13f);
        const std::size_t at = std::min(static_cast<std::size_t>(t / w), height.size() - 1);
        const float low = std::min(height[at > 0 ? at - 1 : 0], height[std::min(at + 1, height.size() - 1)]);
        if (y + 0.45f > std::min(height[at], low) || open(t, y, y + 0.4f) || open(t - wide * 0.5f, y, y + 0.4f) || open(t + wide * 0.5f, y, y + 0.4f)) continue;
        block(t, wide, y + 0.02f, y + 0.4f, thick + 0.05f, Lit(kStone * shade));
    }
    for (int i = 0; i < n; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) * w;
        if (!open(t, 0.0f, 0.7f)) block(t, w + 0.005f, -0.6f, std::min(0.7f, height[static_cast<std::size_t>(i)]), thick + 0.3f, Lit(kStone * 0.72f));
    }
    // Solid a metre at a time, except where there's a way through.
    for (int i = 0; i < n; i += 2) {
        const float t = static_cast<float>(i + 1) * w, wide = std::min(2.0f * w, len - static_cast<float>(i) * w);
        if (open(t - w * 0.5f, 0.0f, 0.4f) || open(t + w * 0.5f, 0.0f, 0.4f)) continue;
        const float h = std::max(height[static_cast<std::size_t>(i)], height[std::min(static_cast<std::size_t>(i) + 1, height.size() - 1)]);
        const glm::vec2 p = a + dir * (static_cast<float>(i) * w + wide * 0.5f);
        b.Collision().AddBox(f.P(p.x, h * 0.5f - 0.5f, p.y), {wide, h + 1.0f, thick}, f.yaw + yaw);
    }
}

// The order's sign: a rising sun of twelve rays, standing on local XY.
inline void Sun(const Frame& f, float x, float y, float z, float radius, const glm::vec4& disc, const glm::vec4& rays, float depth = 0.08f)
{
    MeshBuilder& m = f.b.Mesh();
    m.AddCylinder(Transform(f.P(x, y, z), {radius * 1.05f, depth, radius * 1.05f}, f.yaw, kPi * 0.5f), 24, disc);
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f, len = radius * (i % 2 == 0 ? 0.52f : 0.34f), mid = radius * 0.58f + len * 0.5f;
        m.AddCone(Transform(f.P(x + std::sin(a) * mid, y + std::cos(a) * mid, z), {radius * 0.24f, len, depth * 0.8f}, f.yaw, 0.0f, -a), 4, rays);
    }
}

// A long banner of the order, white with a gold sun, torn and faded, hanging against local +Z.
inline void Banner(const Frame& f, float x, float top, float z, float wide, float len)
{
    PropBuilder& b = f.b;
    const float phase = b.R(0.0f, 6.0f);
    const auto at = [&](float u, float v) {
        const float torn = 1.0f - 0.16f * std::max(0.0f, std::sin(u * 7.0f + phase)) - 0.09f * std::abs(std::sin(u * 19.0f + phase));
        return f.P(x + (u - 0.5f) * wide * (1.0f - 0.06f * v), top - len * torn * v, z + 0.13f * v * std::sin(u * 5.0f + v * 6.0f + phase) + 0.12f * v);
    };
    const float wear = b.R(0.75f, 1.0f);
    b.Mesh().AddCloth(18, 14, at, Lit(kLinen * wear), Lit(kLinen * wear * 0.8f));
    for (const float side : {0.0f, 0.88f}) { // gold borders
        b.Mesh().AddCloth(2, 14, [&](float u, float v) { return at(side + u * 0.12f, v * 0.97f) + f.P(0, 0, 0.02f) - f.P(0, 0, 0); }, Lit(kGold * 0.75f * wear), Lit(kGold * 0.5f));
    }
    b.Beam(f.P(x - wide * 0.56f, top + 0.04f, z), f.P(x + wide * 0.56f, top + 0.04f, z), 0.1f, Lit(kIron));
    Sun(f, x, top - len * 0.36f, z + 0.16f, wide * 0.27f, Lit(kGold * wear), Lit(kGold * wear), 0.05f);
}

// A great sword, its point at `tip` and its blade running back up along `up`.
inline void Sword(PropBuilder& b, const glm::mat4& L, float size, const glm::vec4& blade, const glm::vec4& hilt, const glm::vec4& grip = Lit({0.12f, 0.06f, 0.03f}))
{
    const auto box = [&](glm::vec3 at, glm::vec3 s, const glm::vec4& c) { b.Mesh().AddBox(L * Transform(at * size, s * size), c); };
    box({0.0f, 0.55f, 0.0f}, {0.12f, 1.1f, 0.03f}, blade);
    box({0.0f, 0.6f, 0.0f}, {0.03f, 0.95f, 0.045f}, glm::vec4(glm::vec3(blade) * 0.7f, blade.a));
    box({0.0f, 1.12f, 0.0f}, {0.46f, 0.07f, 0.08f}, hilt);
    box({0.0f, 1.28f, 0.0f}, {0.06f, 0.28f, 0.06f}, grip);
    b.Mesh().AddSmoothSphere(L * Transform(glm::vec3(0.0f, 1.46f, 0.0f) * size, glm::vec3(0.12f * size)), 6, 10, hilt);
}

enum class Fate { Whole, Headless, Fallen };

// A knight of the order in stone, hands folded on the sword that stands before him. `size`: his height in metres.
inline void Knight(PropBuilder& b, const glm::vec3& g, float yaw, float size, Fate fate)
{
    const Frame f(b, g, yaw);
    const float s = size / 2.0f, plinth = 0.42f * size;
    const glm::vec3 tone = kTrim * b.R(0.72f, 0.95f);
    f.Solid(0.0f, plinth * 0.5f - 0.2f, 0.0f, {0.62f * size, plinth + 0.4f, 0.62f * size}, Lit(kStone * 0.82f));
    for (const float y : {0.05f * size, plinth}) f.Box(0.0f, y, 0.0f, {0.72f * size, 0.07f * size, 0.72f * size}, Lit(kStone * 0.95f));
    Sun(f, 0.0f, plinth * 0.55f, 0.32f * size, 0.1f * size, Lit(kGold * 0.7f), Lit(kGold * 0.7f), 0.02f * size);
    glm::mat4 L = glm::translate(f.L, {0.0f, plinth, 0.0f});
    if (fate == Fate::Fallen) { // off his plinth, face down beside it
        const float way = b.R(0.7f, 1.4f);
        L = f.L * glm::rotate(glm::mat4(1.0f), way, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1.0f), {0.0f, 0.2f * s, 0.5f * size}) * glm::rotate(glm::mat4(1.0f), 1.5f, glm::vec3(1, 0, 0));
        for (int i = 0; i < 2; ++i) {
            const glm::vec4 at = L * glm::vec4(0.0f, (0.5f + 0.9f * static_cast<float>(i)) * s, 0.0f, 1.0f);
            b.Collision().AddCylinder({at.x, at.z}, 0.5f * s, g.y - 0.3f, g.y + 0.5f * s);
        }
    } else {
        b.Collision().AddCylinder({g.x, g.z}, 0.33f * size, g.y, g.y + plinth + size);
    }
    const glm::vec4 stone = Lit(tone), shade = Lit(tone * 0.8f);
    MeshBuilder& m = b.Mesh();
    const auto put = [&](glm::vec3 at, glm::vec3 scale) { return L * Transform(at * s, scale * s); };
    for (const float x : {-0.17f, 0.17f}) {
        m.AddTaper(put({x, 0.42f, 0.0f}, {0.25f, 0.84f, 0.27f}), 10, 1.15f, shade);
        m.AddBox(put({x, 0.06f, 0.07f}, {0.22f, 0.12f, 0.4f}), stone);
        m.AddSmoothSphere(put({x, 0.5f, 0.06f}, {0.27f, 0.22f, 0.27f}), 6, 10, stone);
    }
    m.AddTaper(put({0.0f, 0.85f, 0.0f}, {0.78f, 0.6f, 0.56f}), 14, 0.72f, stone);              // the skirts of his surcoat
    m.AddTaper(put({0.0f, 1.3f, 0.0f}, {0.56f, 0.52f, 0.42f}), 14, 1.36f, stone);               // breast
    m.AddSmoothSphere(put({0.0f, 1.5f, 0.0f}, {0.72f, 0.3f, 0.44f}), 8, 14, stone);
    m.AddCylinder(put({0.0f, 1.1f, 0.0f}, {0.6f, 0.07f, 0.44f}), 14, shade);                   // belt
    for (const float x : {-1.0f, 1.0f}) {
        m.AddSmoothSphere(put({x * 0.39f, 1.53f, 0.0f}, {0.42f, 0.24f, 0.44f}), 8, 12, stone);  // pauldrons
        const auto P = [&](glm::vec3 at) { return glm::vec3(L * glm::vec4(at * s, 1.0f)); };
        b.Log(P({x * 0.43f, 1.45f, 0.02f}), P({x * 0.4f, 1.14f, 0.16f}), 0.115f * s, stone, 9);
        b.Log(P({x * 0.4f, 1.14f, 0.16f}), P({x * 0.06f, 1.12f, 0.4f}), 0.1f * s, shade, 9);
        m.AddSmoothSphere(put({x * 0.4f, 1.14f, 0.16f}, glm::vec3(0.25f)), 6, 10, stone);
        m.AddSmoothSphere(put({x * 0.05f, 1.13f, 0.41f}, glm::vec3(0.17f)), 6, 10, stone);
    }
    Sword(b, L * glm::translate(glm::mat4(1.0f), {0.0f, 0.0f, 0.42f * s}), 0.8f * s, Lit(tone * 0.9f), stone, shade);
    m.AddCloth(12, 10, [&](float u, float v) { // the cloak down his back
        const float side = 2.0f * u - 1.0f;
        return glm::vec3(L * glm::vec4(glm::vec3(side * (0.38f + 0.14f * v), 1.58f - 1.5f * v, -0.2f - 0.16f * v + 0.12f * side * side + 0.03f * v * std::cos(u * 25.0f)) * s, 1.0f));
    }, shade, shade);
    if (fate == Fate::Headless) {
        m.AddTaper(put({0.02f, 1.68f, 0.0f}, {0.22f, 0.14f, 0.22f}), 7, 0.6f, shade);
        return;
    }
    m.AddCylinder(put({0.0f, 1.8f, 0.0f}, {0.33f, 0.36f, 0.36f}), 12, stone); // the great helm
    m.AddSmoothSphere(put({0.0f, 1.98f, 0.0f}, {0.33f, 0.14f, 0.36f}), 6, 12, stone);
    m.AddBox(put({0.0f, 1.85f, 0.155f}, {0.2f, 0.035f, 0.05f}), Lit(kDark));
    m.AddBox(put({0.0f, 1.8f, 0.18f}, {0.035f, 0.3f, 0.04f}), shade);
}

// Tumbled blocks of the abbey's own stone.
inline void Rubble(PropBuilder& b, const glm::vec3& g, float radius, int count, bool solid = false)
{
    for (int i = 0; i < count; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = std::sqrt(b.R(0.0f, 1.0f)), size = b.R(0.3f, 0.85f) * (1.15f - 0.5f * r);
        const glm::vec3 at = g + glm::vec3(std::cos(a) * r * radius, size * 0.25f + (1.0f - r) * radius * 0.34f, std::sin(a) * r * radius);
        b.Mesh().AddBox(Transform(at, {size * b.R(0.9f, 1.6f), size * b.R(0.6f, 0.9f), size}, b.R(0.0f, kPi), b.R(-0.4f, 0.4f), b.R(-0.4f, 0.4f)), Lit(kStone * b.R(0.7f, 1.08f)));
    }
    if (solid) b.Collision().AddCylinder({g.x, g.z}, radius * 0.75f, g.y - 0.3f, g.y + 1.1f);
}

// A pointed arch between two places, drawn in lengths of moulded stone. `reach`: how much of it, from `from`, still stands.
inline void Rib(PropBuilder& b, const glm::vec3& from, const glm::vec3& to, float rise, float width, const glm::vec4& color, float reach = 1.0f)
{
    constexpr int kSteps = 16;
    const auto at = [&](int i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        return glm::mix(from, to, t) + glm::vec3(0.0f, Pointed(t * 2.0f - 1.0f, 1.0001f, 0.0f, rise), 0.0f);
    };
    for (int i = 0; i < kSteps; ++i) {
        if ((static_cast<float>(i) + 1.0f) / kSteps > reach) break;
        b.Beam(at(i), at(i + 1), width, color);
    }
}

// A clustered column. `stands`: how much of its height is left.
inline void Column(PropBuilder& b, const glm::vec3& g, float height, float stands, float radius)
{
    const float h = height * stands;
    MeshBuilder& m = b.Mesh();
    m.AddCylinder(Transform(g + glm::vec3(0, 0.2f, 0), {radius * 3.0f, 0.5f, radius * 3.0f}), 8, Lit(kStone * 0.8f));
    m.AddCylinder(Transform(g + glm::vec3(0, 0.55f, 0), {radius * 2.5f, 0.24f, radius * 2.5f}), 16, Lit(kTrim * 0.9f));
    m.AddCylinder(Transform(g + glm::vec3(0, h * 0.5f, 0), {radius * 1.7f, h, radius * 1.7f}), 14, Lit(kStone * 1.02f));
    for (int i = 0; i < 4; ++i) {
        const float a = kPi * 0.5f * static_cast<float>(i) + kPi * 0.25f, up = stands < 1.0f ? h - b.R(0.0f, 0.5f) : h;
        m.AddCylinder(Transform(g + glm::vec3(std::cos(a) * radius * 0.85f, up * 0.5f, std::sin(a) * radius * 0.85f), {radius * 0.6f, up, radius * 0.6f}), 8, Lit(kTrim * 0.92f));
    }
    b.Collision().AddCylinder({g.x, g.z}, radius * 1.3f, g.y - 0.5f, g.y + h);
    if (stands < 1.0f) {
        m.AddTaper(Transform(g + glm::vec3(0.03f, h + 0.12f, 0.02f), {radius * 1.5f, 0.34f, radius * 1.4f}, b.R(0.0f, 3.0f), 0.18f), 7, 0.55f, Lit(kStone * 0.85f));
        return;
    }
    m.AddTaper(Transform(g + glm::vec3(0, h - 0.3f, 0), {radius * 1.9f, 0.6f, radius * 1.9f}), 12, 1.6f, Lit(kTrim));
    m.AddCylinder(Transform(g + glm::vec3(0, h - 0.66f, 0), {radius * 2.3f, 0.12f, radius * 2.3f}), 14, Lit(kGold * 0.8f));
    m.AddCylinder(Transform(g + glm::vec3(0, h + 0.1f, 0), {radius * 3.3f, 0.24f, radius * 3.3f}), 8, Lit(kTrim));
}

// The order's fire: tall and steady, and gold rather than red.
inline void GoldenFlame(PropBuilder& b, const glm::vec3& at, float scale, float light)
{
    for (int i = 0; i < 9; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f, h = b.R(0.6f, 1.1f) * scale;
        b.Mesh().AddTaper(Transform(at + glm::vec3(std::cos(a) * 0.26f * scale, h * 0.5f, std::sin(a) * 0.26f * scale), {0.3f * scale, h, 0.3f * scale}, a, b.R(-0.15f, 0.15f), b.R(-0.15f, 0.15f)), 7, 0.03f, Glow(kFlame * glm::vec3(0.8f, 0.55f, 0.35f)));
    }
    for (int i = 0; i < 3; ++i) b.Mesh().AddCone(Transform(at + glm::vec3(b.R(-0.1f, 0.1f) * scale, 0.7f * scale, b.R(-0.1f, 0.1f) * scale), {0.34f * scale, 1.4f * scale, 0.34f * scale}, static_cast<float>(i)), 7, Glow(kFlame * 1.25f));
    b.ColorLight(at + glm::vec3(0.0f, 0.9f * scale, 0.0f), kDawnLight * light, 7.0f + 7.0f * light);
}

void Church(const Frame& f);

} // namespace mv::dawnwatch
