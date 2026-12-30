#include "Dawnwatch.h"

#include "BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <array>
#include <cmath>

namespace mv::dawnwatch {

namespace {

using namespace mainland;
using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;

const glm::vec3 kStone{0.40f, 0.355f, 0.275f}; // pale stone the colour of early light,
const glm::vec3 kTrim{0.49f, 0.44f, 0.345f};  // the finer stone of its carving,
const glm::vec3 kGold{0.55f, 0.32f, 0.065f};   // and gilding the weather hasn't got to yet
const glm::vec3 kSlate{0.085f, 0.13f, 0.19f};
const glm::vec3 kSteel{0.42f, 0.43f, 0.45f};
const glm::vec3 kLinen{0.62f, 0.58f, 0.50f};
const glm::vec3 kIron{0.05f, 0.048f, 0.045f};
const glm::vec3 kDark{0.016f, 0.015f, 0.018f};
const glm::vec3 kFlame{2.5f, 1.45f, 0.36f};    // the flame that never went out
const glm::vec3 kDawnLight{1.9f, 1.25f, 0.5f};

// The church's own measurements, in the abbey's frame: +z out of the great door, toward the causeway.
constexpr float W = 11.0f, kFront = 14.0f, kBack = -26.0f; // the middles of its walls
constexpr float kEaves = 11.0f;
constexpr float kWallX = 36.0f, kWallBack = -33.0f;

using Holes = std::array<glm::vec2, 2>; // the openings above one spot of a wall, each from x up to y

glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }
glm::vec4 Steady(const glm::vec3& c) { return glm::vec4(c, 0.5f); }

float Pointed(float d, float half, float spring, float rise) // the height of a pointed arch `d` from its middle; 0 past its sides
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
void Sun(const Frame& f, float x, float y, float z, float radius, const glm::vec4& disc, const glm::vec4& rays, float depth = 0.08f)
{
    MeshBuilder& m = f.b.Mesh();
    m.AddCylinder(Transform(f.P(x, y, z), {radius * 1.05f, depth, radius * 1.05f}, f.yaw, kPi * 0.5f), 24, disc);
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f, len = radius * (i % 2 == 0 ? 0.52f : 0.34f), mid = radius * 0.58f + len * 0.5f;
        m.AddCone(Transform(f.P(x + std::sin(a) * mid, y + std::cos(a) * mid, z), {radius * 0.24f, len, depth * 0.8f}, f.yaw, 0.0f, -a), 4, rays);
    }
}

// A long banner of the order, white with a gold sun, torn and faded, hanging against local +Z.
void Banner(const Frame& f, float x, float top, float z, float wide, float len)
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
void Sword(PropBuilder& b, const glm::mat4& L, float size, const glm::vec4& blade, const glm::vec4& hilt, const glm::vec4& grip = Lit({0.12f, 0.06f, 0.03f}))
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
void Knight(PropBuilder& b, const glm::vec3& g, float yaw, float size, Fate fate)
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
void Rubble(PropBuilder& b, const glm::vec3& g, float radius, int count, bool solid = false)
{
    for (int i = 0; i < count; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = std::sqrt(b.R(0.0f, 1.0f)), size = b.R(0.3f, 0.85f) * (1.15f - 0.5f * r);
        const glm::vec3 at = g + glm::vec3(std::cos(a) * r * radius, size * 0.25f + (1.0f - r) * radius * 0.34f, std::sin(a) * r * radius);
        b.Mesh().AddBox(Transform(at, {size * b.R(0.9f, 1.6f), size * b.R(0.6f, 0.9f), size}, b.R(0.0f, kPi), b.R(-0.4f, 0.4f), b.R(-0.4f, 0.4f)), Lit(kStone * b.R(0.7f, 1.08f)));
    }
    if (solid) b.Collision().AddCylinder({g.x, g.z}, radius * 0.75f, g.y - 0.3f, g.y + 1.1f);
}

// A pointed arch between two places, drawn in lengths of moulded stone. `reach`: how much of it, from `from`, still stands.
void Rib(PropBuilder& b, const glm::vec3& from, const glm::vec3& to, float rise, float width, const glm::vec4& color, float reach = 1.0f)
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
void Column(PropBuilder& b, const glm::vec3& g, float height, float stands, float radius)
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
void GoldenFlame(PropBuilder& b, const glm::vec3& at, float scale, float light)
{
    for (int i = 0; i < 9; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f, h = b.R(0.6f, 1.1f) * scale;
        b.Mesh().AddTaper(Transform(at + glm::vec3(std::cos(a) * 0.26f * scale, h * 0.5f, std::sin(a) * 0.26f * scale), {0.3f * scale, h, 0.3f * scale}, a, b.R(-0.15f, 0.15f), b.R(-0.15f, 0.15f)), 7, 0.03f, Glow(kFlame * glm::vec3(0.8f, 0.55f, 0.35f)));
    }
    for (int i = 0; i < 3; ++i) b.Mesh().AddCone(Transform(at + glm::vec3(b.R(-0.1f, 0.1f) * scale, 0.7f * scale, b.R(-0.1f, 0.1f) * scale), {0.34f * scale, 1.4f * scale, 0.34f * scale}, static_cast<float>(i)), 7, Glow(kFlame * 1.25f));
    b.ColorLight(at + glm::vec3(0.0f, 0.9f * scale, 0.0f), kDawnLight * light, 7.0f + 7.0f * light);
}

// A lantern of the Pilgrims' Road: an iron crook on a stone foot. Every other one is still lit.
void Lantern(PropBuilder& b, const glm::vec3& g, float yaw, bool lit)
{
    const Frame f(b, g, yaw);
    const glm::vec4 iron = Lit(kIron * 1.4f);
    f.Solid(0.0f, 0.15f, 0.0f, {0.5f, 0.9f, 0.5f}, Lit(kStone * 0.85f));
    b.Beam(f.P(0, 0.8f, 0), f.P(0, 3.3f, 0), 0.11f, iron);
    b.Beam(f.P(0, 3.25f, 0), f.P(0, 3.45f, 0.75f), 0.08f, iron);
    b.Beam(f.P(0, 2.7f, 0), f.P(0, 3.38f, 0.5f), 0.05f, iron);
    b.Beam(f.P(0, 3.42f, 0.72f), f.P(0, 3.1f, 0.72f), 0.03f, iron);
    f.Box(0, 2.85f, 0.72f, {0.26f, 0.4f, 0.26f}, lit ? Glow(kFlame * 0.8f) : Lit(kDark));
    for (const float y : {2.63f, 3.07f}) f.Box(0, y, 0.72f, {0.36f, 0.06f, 0.36f}, Lit(kGold * 0.5f));
    b.Mesh().AddCone(Transform(f.P(0, 3.2f, 0.72f), {0.46f, 0.24f, 0.46f}, yaw + kPi * 0.25f), 4, iron);
    if (lit) b.ColorLight(f.P(0, 2.8f, 0.9f), kDawnLight * 0.95f, 12.0f);
}

template <typename F>
void AlongRoad(float first, float step, const F& place)
{
    float next = first;
    int index = 0;
    for (std::size_t i = 0; i + 1 < std::size(kPilgrimsRoad); ++i) {
        const glm::vec2 from = kPilgrimsRoad[i], to = kPilgrimsRoad[i + 1];
        const float len = glm::distance(from, to);
        for (; next < len; next += step) place(from + (to - from) * (next / len), (to - from) / len, index++);
        next -= len;
    }
}

void Road(PropBuilder& b)
{
    // The board where it leaves the avenue: a gilded sun, still bright, and an arrow under it.
    {
        const Frame f(b, At({943.6f, -51.6f}), kPi * 0.5f + 0.25f);
        for (const float x : {-0.8f, 0.8f}) b.Beam(f.P(x, -0.4f, 0.0f), f.P(x, 2.8f, 0.0f), 0.17f, b.WoodColor(0.1f));
        f.Box(0.0f, 2.0f, 0.1f, {2.0f, 1.3f, 0.1f}, b.WoodColor(0.0f));
        Sun(f, 0.0f, 2.2f, 0.18f, 0.36f, Lit(kGold * 1.2f), Lit(kGold * 1.2f));
        f.Box(0.05f, 1.55f, 0.17f, {0.8f, 0.09f, 0.04f}, Lit(kGold));
        for (const float s : {-1.0f, 1.0f}) f.Box(-0.33f, 1.55f + s * 0.09f, 0.17f, {0.3f, 0.08f, 0.04f}, Lit(kGold), 0.0f, 0.0f, s * 0.75f);
        b.Collision().AddBox(f.P(0.0f, 1.2f, 0.0f), {2.0f, 2.8f, 0.3f}, f.yaw);
    }
    AlongRoad(16.0f, 21.0f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        const float coast = CoastDistance(p.x, p.y);
        if (glm::distance(p, kDawnwatch) < 42.0f || (coast < 12.0f && coast > -14.0f)) return;
        const float side = i % 2 == 0 ? 1.0f : -1.0f, off = coast < 0.0f ? kCausewayHalf - 0.35f : 3.9f;
        const glm::vec2 out = glm::vec2(-dir.y, dir.x) * side, at = p + out * off;
        Lantern(b, {at.x, tutorial::TerrainHeight(p.x, p.y), at.y}, std::atan2(-out.x, -out.y), i % 4 != 2);
    });
    // The causeway: paved, walled at the knee, faced with great blocks down into the water.
    const float level = tutorial::kSeaLevel + 1.5f;
    AlongRoad(0.0f, 1.9f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        if (CoastDistance(p.x, p.y) > -13.0f) return;
        const Frame f(b, {p.x, level, p.y}, std::atan2(dir.x, dir.y));
        f.Box(0.0f, -0.45f, 0.0f, {kCausewayHalf * 2.0f + 1.2f, 0.9f, 2.05f}, Lit(kStone * 0.7f));
        for (int k = 0; k < 4; ++k) {
            const float x = -2.55f + 1.7f * static_cast<float>(k) + (i % 2 == 0 ? 0.3f : -0.3f);
            f.Box(x, 0.0f, 0.0f, {1.62f, 0.09f + b.R(0.0f, 0.03f), 1.82f}, Lit(kStone * b.R(0.72f, 0.98f)), b.R(-0.02f, 0.02f));
        }
        for (const float s : {-1.0f, 1.0f}) {
            const float x = s * (kCausewayHalf + 0.25f);
            f.Box(x, -4.2f, 0.0f, {0.9f, 8.0f, 2.05f}, Lit(kStone * 0.42f));
            f.Box(x, -0.55f, 0.0f, {1.0f, 1.1f, 2.05f}, Lit(kStone * b.R(0.62f, 0.75f)));
            b.Collision().AddBox(f.P(x, -0.1f, 0.0f), {0.6f, 1.2f, 2.0f}, f.yaw);
            const float wall = b.Chance(0.14f) ? 0.22f : 0.62f;
            f.Box(x, wall * 0.5f, 0.0f, {0.56f, wall, 1.94f}, Lit(kStone * b.R(0.78f, 1.0f)));
            if (wall > 0.5f) f.Box(x, wall + 0.05f, 0.0f, {0.7f, 0.12f, 1.96f}, Lit(kTrim * b.R(0.8f, 0.95f)));
            if (i % 6 == 0) { // cutwaters
                f.Box(s * (kCausewayHalf + 0.9f), -2.9f, 0.0f, {1.5f, 5.6f, 1.5f}, Lit(kStone * 0.6f), kPi * 0.25f);
                b.Mesh().AddCone(Transform(f.P(s * (kCausewayHalf + 0.9f), 0.15f, 0.0f), {2.1f, 0.6f, 2.1f}, f.yaw), 4, Lit(kStone * 0.75f));
            }
            if (b.Chance(0.4f)) b.Rock(f.P(s * b.R(5.6f, 8.0f), -1.6f, b.R(-0.9f, 0.9f)), b.R(0.8f, 2.0f), 0.35f);
        }
    });
    // Knights keep both ends of it: two on the shore, two on the island, and one of those has fallen.
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec2 dir = glm::normalize(kPilgrimsRoad[4] - kPilgrimsRoad[3]), shore = glm::vec2(867.0f, -106.5f) + glm::vec2(-dir.y, dir.x) * s * 6.0f;
        Knight(b, At(shore, -0.1f), std::atan2(-dir.x, -dir.y), 3.6f, Fate::Whole);
        Knight(b, At({747.0f, kDawnwatch.y + s * 6.4f}, -0.1f), kPi * 0.5f, 3.6f, s > 0.0f ? Fate::Fallen : Fate::Whole);
    }
}

void Walls(const Frame& f)
{
    PropBuilder& b = f.b;
    constexpr float kHigh = 5.8f, kGate = 2.7f, kTower = 2.7f;
    const auto none = [](float) { return Holes{}; };
    const auto run = [&](glm::vec2 a, glm::vec2 c, float phase, bool wrecked) {
        // Whole for a stretch, then down to the height of a man or less.
        const auto top = [=](float t) {
            const float breach = std::sin(t * 0.17f + phase) + 0.5f * std::sin(t * 0.41f + phase * 2.0f);
            return glm::mix(kHigh, 0.9f, glm::smoothstep(wrecked ? 0.1f : 0.65f, wrecked ? 0.8f : 1.25f, breach));
        };
        Stonework(f, a, c, 1.5f, kHigh, top, none);
        const float len = glm::distance(a, c);
        const glm::vec2 dir = (c - a) / len;
        const float yaw = std::atan2(-dir.y, dir.x);
        for (float t = 1.0f; t < len - 0.5f; t += 1.9f) {
            const glm::vec2 p = a + dir * t;
            if (top(t - 0.6f) >= kHigh - 0.01f && top(t + 0.6f) >= kHigh - 0.01f) {
                f.Box(p.x, kHigh + 0.4f, p.y, {1.05f, 0.9f, 1.5f}, Lit(kStone * b.R(0.88f, 1.05f)), yaw);
                f.Box(p.x, kHigh + 0.9f, p.y, {1.2f, 0.14f, 1.7f}, Lit(kTrim * 0.9f), yaw);
            } else if (top(t) < 3.0f && b.Chance(0.5f)) {
                const glm::vec2 out = glm::vec2(-dir.y, dir.x) * (b.Chance(0.5f) ? 1.9f : -1.9f);
                Rubble(b, f.P(p.x + out.x, 0.0f, p.y + out.y), 1.5f, 9);
            }
        }
    };
    run({-kWallX, kDawnwatchGate}, {-kGate - kTower * 2.0f, kDawnwatchGate}, 4.1f, false);
    run({kGate + kTower * 2.0f, kDawnwatchGate}, {kWallX, kDawnwatchGate}, 5.2f, false);
    run({-kWallX, kWallBack}, {-kWallX, kDawnwatchGate}, 0.6f, false);
    run({kWallX, kWallBack}, {kWallX, kDawnwatchGate}, 2.4f, true);
    run({-kWallX, kWallBack}, {kWallX, kWallBack}, 1.2f, true);
    // Round turrets at the corners, each fallen as far as it has fallen.
    for (const auto& [x, z, high] : {std::array{-kWallX, kDawnwatchGate, 9.0f}, {kWallX, kDawnwatchGate, 4.2f}, {-kWallX, kWallBack, 5.6f}, {kWallX, kWallBack, 7.6f}}) {
        const glm::vec3 g = f.P(x, 0.0f, z);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0, high * 0.5f - 0.5f, 0), {5.4f, high + 1.0f, 5.4f}), 18, Lit(kStone * 0.96f));
        b.Mesh().AddTaper(Transform(g + glm::vec3(0, 0.4f, 0), {6.6f, 2.2f, 6.6f}), 18, 0.84f, Lit(kStone * 0.75f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0, high * 0.62f, 0), {5.65f, 0.26f, 5.65f}), 18, Lit(kTrim * 0.9f));
        b.Collision().AddCylinder({g.x, g.z}, 2.9f, g.y - 1.0f, g.y + high + 1.0f);
        for (int i = 0; i < 9; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f, h = high > 8.0f ? 1.1f : b.R(-0.2f, 1.9f);
            if (h > 0.1f) b.Mesh().AddBox(Transform(g + glm::vec3(std::cos(a) * 2.3f, high + h * 0.5f, std::sin(a) * 2.3f), {0.7f, h, 1.05f}, -a), Lit(kStone * b.R(0.85f, 1.05f)));
        }
        if (high > 8.0f) parts::ConeRoof(b, g + glm::vec3(0, high + 1.05f, 0), 3.2f, 5.6f, Lit(kSlate));
        else Rubble(b, f.P(x * 0.87f, 0.0f, z * 0.86f), 2.2f, 16, true);
    }

    // The gatehouse: two square towers and the arch between them, one side of it open to the sky.
    for (const float s : {-1.0f, 1.0f}) {
        const float x = s * (kGate + kTower), high = s < 0.0f ? 11.5f : 8.4f;
        f.Solid(x, high * 0.5f - 0.5f, kDawnwatchGate, {kTower * 2.0f, high + 1.0f, 6.0f}, Lit(kStone));
        f.Box(x, 0.3f, kDawnwatchGate, {kTower * 2.0f + 0.5f, 1.6f, 6.5f}, Lit(kStone * 0.74f));
        for (const float y : {4.0f, 7.9f}) f.Box(x, y, kDawnwatchGate, {kTower * 2.0f + 0.3f, 0.26f, 6.3f}, Lit(kTrim * 0.92f));
        for (int i = 0; i < 26; ++i) {
            const float y = 0.42f * std::floor(b.R(3.0f, (high - 0.6f) / 0.42f));
            f.Box(x + b.R(-2.0f, 2.0f), y + 0.2f, kDawnwatchGate + (b.Chance(0.5f) ? 3.0f : -3.0f), {b.R(0.5f, 1.1f), 0.38f, 0.08f}, Lit(kStone * b.R(0.76f, 1.12f)));
        }
        for (const float z : {3.02f, -3.02f}) {
            f.Box(x, 6.0f, kDawnwatchGate + z, {0.42f, 1.9f, 0.06f}, Lit(kDark));
            f.Box(x, 7.05f, kDawnwatchGate + z, {0.8f, 0.2f, 0.14f}, Lit(kTrim));
        }
        if (s < 0.0f) {
            for (const float cx : {-2.2f, 0.0f, 2.2f}) for (const float cz : {-2.5f, 2.5f}) f.Box(x + cx, high + 0.5f, kDawnwatchGate + cz, {1.1f, 1.1f, 1.0f}, Lit(kStone * b.R(0.9f, 1.04f)));
            for (const float cx : {-2.2f, 2.2f}) f.Box(x + cx, high + 0.5f, kDawnwatchGate, {1.0f, 1.1f, 1.1f}, Lit(kStone * 0.97f));
        } else {
            for (int i = 0; i < 12; ++i) {
                const float h = b.R(0.3f, 2.4f);
                f.Box(x + (i % 2 == 0 ? 2.2f : -2.2f) * (i < 8 ? 1.0f : b.R(-1.0f, 1.0f)), high + h * 0.5f, kDawnwatchGate + b.R(-2.5f, 2.5f), {b.R(0.7f, 1.0f), h, b.R(0.8f, 1.3f)}, Lit(kStone * b.R(0.8f, 1.05f)));
            }
        }
        const Frame face(b, f.P(x, 0.0f, kDawnwatchGate + 3.05f), f.yaw);
        Banner(face, 0.0f, s < 0.0f ? 9.9f : 7.6f, 0.12f, 1.9f, s < 0.0f ? 6.2f : 4.4f);
        // Braziers of the old fire either side of the way in.
        const glm::vec3 g = f.P(s * 4.0f, 0.0f, kDawnwatchGate + 5.0f);
        b.Mesh().AddTaper(Transform(g + glm::vec3(0, 0.55f, 0), {0.8f, 1.3f, 0.8f}), 10, 0.6f, Lit(kStone * 0.9f));
        b.Mesh().AddTaper(Transform(g + glm::vec3(0, 1.35f, 0), {0.6f, 0.45f, 0.6f}), 12, 1.9f, Lit(kGold * 0.55f));
        b.Collision().AddCylinder({g.x, g.z}, 0.5f, g.y - 0.3f, g.y + 1.6f);
        if (s < 0.0f) GoldenFlame(b, g + glm::vec3(0, 1.5f, 0), 0.62f, 1.0f);
    }
    for (int i = 0; i < 11; ++i) { // the arch itself
        const float x = -kGate + 0.245f + 0.49f * static_cast<float>(i), low = Pointed(x, kGate + 0.02f, 3.3f, 2.0f);
        const float high = 7.8f - std::max(0.0f, x - 0.3f) * 0.75f;
        f.Box(x, (low + high) * 0.5f, kDawnwatchGate, {0.5f, high - low, 4.4f}, Lit(kStone * 0.97f));
    }
    Rib(b, f.P(-kGate, 3.3f, kDawnwatchGate + 2.3f), f.P(kGate, 3.3f, kDawnwatchGate + 2.3f), 2.0f, 0.42f, Lit(kTrim));
    Sun(f, 0.0f, 6.55f, kDawnwatchGate + 2.3f, 0.85f, Lit(kGold * 1.15f), Lit(kGold * 1.15f), 0.2f);
    const glm::vec4 iron = Lit(kIron * 1.5f); // the portcullis, jammed most of the way up
    for (float x = -2.4f; x < 2.5f; x += 0.48f) b.Beam(f.P(x, 3.5f, kDawnwatchGate + 1.0f), f.P(x, Pointed(x, kGate + 0.3f, 3.3f, 2.0f) + 0.3f, kDawnwatchGate + 1.0f), 0.09f, iron);
    b.Beam(f.P(-2.6f, 3.9f, kDawnwatchGate + 1.0f), f.P(2.6f, 3.9f, kDawnwatchGate + 1.0f), 0.1f, iron);
}

void Towers(const Frame& f)
{
    PropBuilder& b = f.b;
    constexpr float kHalf = 3.7f, zc = kFront - 3.2f;
    for (const float s : {-1.0f, 1.0f}) {
        const float x = s * (W + kHalf - 0.2f), high = s < 0.0f ? 23.0f : 9.4f;
        f.Solid(x, high * 0.5f - 0.5f, zc, {kHalf * 2.0f, high + 1.0f, kHalf * 2.0f}, Lit(kStone * 0.98f));
        f.Box(x, 0.4f, zc, {kHalf * 2.0f + 0.7f, 1.8f, kHalf * 2.0f + 0.7f}, Lit(kStone * 0.72f));
        for (float y = 5.6f; y < high; y += 5.8f) f.Box(x, y, zc, {kHalf * 2.0f + 0.4f, 0.3f, kHalf * 2.0f + 0.4f}, Lit(kTrim * 0.92f));
        for (const float cx : {-1.0f, 1.0f}) {
            for (const float cz : {-1.0f, 1.0f}) { // buttresses climbing the corners, stepping in as they go
                for (int k = 0; k < 3; ++k) {
                    const float top = std::min(high - 0.4f, 7.0f + 6.2f * static_cast<float>(k)), out = 0.62f - 0.18f * static_cast<float>(k);
                    f.Box(x + cx * (kHalf - 0.35f), top * 0.5f, zc + cz * (kHalf - 0.35f), {1.2f + out, top, 1.2f + out}, Lit(kStone * 0.9f));
                }
            }
        }
        for (int i = 0; i < static_cast<int>(high * 9.0f); ++i) {
            const float y = 0.42f * std::floor(b.R(4.0f, (high - 0.6f) / 0.42f)) + 0.2f, at = b.R(-2.3f, 2.3f), side = b.Chance(0.5f) ? 1.0f : -1.0f, shade = b.R(0.76f, 1.12f);
            if (std::abs(at) < 1.3f) continue;
            if (b.Chance(0.5f)) f.Box(x + at, y, zc + side * kHalf, {b.R(0.5f, 1.0f), 0.38f, 0.07f}, Lit(kStone * shade));
            else f.Box(x + side * kHalf, y, zc + at, {0.07f, 0.38f, b.R(0.5f, 1.0f)}, Lit(kStone * shade));
        }
        for (float y = 8.4f; y + 2.0f < high; y += 5.8f) { // tall blind lancets
            for (int k = 0; k < 4; ++k) {
                const Frame face(b, f.P(x, 0.0f, zc), f.yaw + kPi * 0.5f * static_cast<float>(k));
                face.Box(0.0f, y, kHalf + 0.02f, {1.05f, 3.2f, 0.08f}, Lit(kDark));
                Rib(b, face.P(-0.62f, y + 1.3f, kHalf + 0.08f), face.P(0.62f, y + 1.3f, kHalf + 0.08f), 0.85f, 0.2f, Lit(kTrim));
                for (const float side : {-0.62f, 0.62f}) face.Box(side, y - 0.15f, kHalf + 0.08f, {0.2f, 3.1f, 0.2f}, Lit(kTrim * 0.95f));
                face.Box(0.0f, y - 1.75f, kHalf + 0.12f, {1.6f, 0.18f, 0.36f}, Lit(kTrim * 0.85f));
            }
        }
        if (s < 0.0f) {
            // The belfry, open on four sides, its bell still hung, under a blue spire with a gold sun at the point.
            f.Box(x, high + 0.1f, zc, {kHalf * 2.0f + 0.9f, 0.5f, kHalf * 2.0f + 0.9f}, Lit(kTrim));
            for (int k = 0; k < 4; ++k) {
                const Frame face(b, f.P(x, 0.0f, zc), f.yaw + kPi * 0.5f * static_cast<float>(k));
                face.Box(kHalf - 0.6f, high + 2.4f, kHalf - 0.6f, {1.2f, 4.4f, 1.2f}, Lit(kStone));
                face.Box(0.0f, high + 0.9f, kHalf - 0.4f, {5.0f, 1.2f, 0.3f}, Lit(kStone * 0.9f));
                face.Box(0.0f, high + 2.6f, kHalf - 0.5f, {0.34f, 3.8f, 0.34f}, Lit(kTrim));
                for (const float side : {-1.0f, 1.0f}) Rib(b, face.P(side * 0.15f, high + 3.3f, kHalf - 0.5f), face.P(side * 2.5f, high + 3.3f, kHalf - 0.5f), 1.0f, 0.26f, Lit(kTrim));
                face.Box(0.0f, high + 4.75f, kHalf - 0.6f, {7.4f, 0.7f, 1.2f}, Lit(kStone));
                b.Mesh().AddCone(Transform(face.P(kHalf - 0.6f, high + 6.6f, kHalf - 0.6f), {1.5f, 2.8f, 1.5f}, f.yaw + kPi * 0.25f), 4, Lit(kTrim * 0.9f));
            }
            b.Mesh().AddTaper(Transform(f.P(x, high + 2.6f, zc), {2.3f, 1.9f, 2.3f}), 18, 0.5f, Lit(kGold * 0.6f));
            b.Mesh().AddCylinder(Transform(f.P(x, high + 1.7f, zc), {2.45f, 0.16f, 2.45f}), 18, Lit(kGold * 0.8f));
            b.Beam(f.P(x - 3.0f, high + 3.8f, zc), f.P(x + 3.0f, high + 3.8f, zc), 0.3f, b.WoodColor(0.1f));
            parts::PyramidRoof(b, f.P(x, high + 5.1f, zc), 3.7f, 3.7f, 11.5f, Lit(kSlate), f.yaw);
            Sun(f, x, high + 18.0f, zc, 0.95f, Lit(kGold * 1.3f), Lit(kGold * 1.3f), 0.14f);
        } else {
            // Its twin came down across the graves: a jagged stump, and the stone of it lying where it fell.
            for (int i = 0; i < 26; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) / 26.0f, c = std::cos(a), si = std::sin(a), square = 3.1f / std::max(std::abs(c), std::abs(si));
                const float h = 0.42f * std::floor((2.4f + 2.6f * std::sin(a * 2.0f + 2.4f) + b.R(-0.6f, 0.9f)) / 0.42f);
                if (h > 0.3f) f.Box(x + c * square, high + h * 0.5f, zc + si * square, {1.15f, h, 1.15f}, Lit(kStone * b.R(0.84f, 1.05f)));
            }
            for (int i = 0; i < 7; ++i) {
                const float t = static_cast<float>(i);
                Rubble(b, f.P(x + 5.6f + t * 1.9f, 0.0f, zc - 1.0f - t * 0.5f + b.R(-1.0f, 1.0f)), 2.6f - 0.18f * t, 17, true);
            }
            b.Mesh().AddTaper(Transform(f.P(x + 12.5f, 0.75f, zc - 4.4f), {2.3f, 1.9f, 2.3f}, 0.4f, 1.25f, 0.3f), 18, 0.5f, Lit({0.13f, 0.14f, 0.09f})); // its bell
        }
    }
}

void Church(const Frame& f)
{
    PropBuilder& b = f.b;
    // The west front: the great door under a rose window in the shape of the order's sun, one shoulder of the gable gone.
    constexpr float kDoor = 2.7f, kRoseY = 11.3f, kRose = 3.2f;
    {
        const auto gable = [](float t) {
            const float x = t - W, whole = 19.6f - std::abs(x) * 0.72f;
            return x > 4.4f ? std::min(whole - 0.4f, 15.0f - (x - 4.4f) * 0.95f) : whole;
        };
        Stonework(f, {-W, kFront}, {W, kFront}, 1.5f, 19.7f, gable, [&](float t) {
            const float x = t - W, d = std::abs(x);
            Holes h{};
            if (d < kDoor) h[0] = {-1.0f, Pointed(x, kDoor, 3.7f, 2.4f)};
            if (d < kRose) h[1] = {kRoseY - std::sqrt(kRose * kRose - d * d), kRoseY + std::sqrt(kRose * kRose - d * d)};
            return h;
        });
        for (int i = 0; i < 26; ++i) { // coping up the gable, as far as it goes
            const float x = -W + 0.6f * static_cast<float>(i), y = gable(x + W);
            if (x < 4.2f) f.Box(x, y + 0.08f, kFront, {0.75f, 0.24f, 1.9f}, Lit(kTrim), 0.0f, 0.0f, x < 0.0f ? 0.62f : -0.62f);
        }
        for (const float z : {0.85f, -0.85f}) {
            const float face = kFront + z;
            for (int k = 0; k < (z > 0.0f ? 3 : 1); ++k) { // the door's mouldings, one inside another
                const float grow = 0.12f + 0.42f * static_cast<float>(k), out = face + 0.28f * static_cast<float>(k == 0 ? 0 : k) * 0.5f;
                Rib(b, f.P(-kDoor - grow, 3.7f, out), f.P(kDoor + grow, 3.7f, out), 2.4f + grow, 0.32f, Lit(kTrim * (1.0f - 0.08f * static_cast<float>(k))));
                for (const float s : {-1.0f, 1.0f}) f.Box(s * (kDoor + grow), 1.85f, out, {0.32f, 3.8f, 0.32f}, Lit(kTrim * (1.0f - 0.08f * static_cast<float>(k))));
            }
            for (int i = 0; i < 32; ++i) { // the rose's rim
                const float a = 2.0f * kPi * static_cast<float>(i) / 32.0f;
                f.Box(std::sin(a) * kRose, kRoseY + std::cos(a) * kRose, face, {0.68f, 0.46f, 0.34f}, Lit(kTrim), 0.0f, 0.0f, -a);
            }
        }
        for (int i = 0; i < 12; ++i) { // its tracery, and what glass is left in it
            const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f, n = a + kPi / 12.0f;
            const auto P = [&](float angle, float r) { return f.P(std::sin(angle) * r, kRoseY + std::cos(angle) * r, kFront); };
            if (i != 4) b.Beam(P(a, 0.85f), P(a, 3.1f), 0.2f, Lit(kTrim * 0.95f));
            b.Beam(P(a, 0.9f), P(a + kPi / 6.0f, 0.9f), 0.22f, Lit(kTrim));
            if (i == 4 || i == 3) continue;
            b.Beam(P(a, 2.45f), P(n, 3.0f), 0.13f, Lit(kTrim * 0.9f));
            b.Beam(P(n, 3.0f), P(a + kPi / 6.0f, 2.45f), 0.13f, Lit(kTrim * 0.9f));
            if (i == 7 || i == 10) continue;
            const glm::vec3 glass = i % 2 == 0 ? glm::vec3(1.25f, 0.62f, 0.1f) : glm::vec3(1.0f, 0.86f, 0.42f);
            const glm::vec3 p0 = P(a + 0.05f, 0.95f), p1 = P(a + kPi / 6.0f - 0.05f, 0.95f), p2 = P(a + 0.04f, 2.45f), p3 = P(a + kPi / 6.0f - 0.04f, 2.45f), p4 = P(n, 2.95f);
            for (const auto& [u, v, w] : {std::array{p0, p1, p3}, {p0, p3, p2}, {p2, p3, p4}}) {
                b.Mesh().AddTriangle(u, v, w, Steady(glass * 0.6f));
                b.Mesh().AddTriangle(u, w, v, Steady(glass * 0.6f));
            }
        }
        b.Mesh().AddCylinder(Transform(f.P(0.0f, kRoseY, kFront), {1.7f, 0.16f, 1.7f}, f.yaw, kPi * 0.5f), 24, Steady({1.35f, 0.8f, 0.2f}));
        // The doors, one leaning in its frame, the other flat on the threshold's edge.
        const Frame leaf(b, f.P(-kDoor + 0.1f, 0.0f, kFront - 0.9f), f.yaw + 1.75f);
        leaf.Box(1.25f, 2.2f, 0.0f, {2.5f, 4.4f, 0.16f}, b.WoodColor(0.15f), 0.0f, 0.0f, 0.03f);
        for (const float y : {0.9f, 2.4f, 3.8f}) leaf.Box(1.2f, y, 0.0f, {2.3f, 0.14f, 0.22f}, Lit(kGold * 0.5f), 0.0f, 0.0f, 0.03f);
        for (const float s : {-1.0f, 1.0f}) Banner(f, s * 6.6f, 10.4f, kFront + 0.95f, 2.2f, 6.6f);
        for (int k = 0; k < 3; ++k) f.Box(0.0f, 0.05f - 0.04f * static_cast<float>(k), kFront + 1.2f + 0.7f * static_cast<float>(k), {8.0f + static_cast<float>(k), 0.1f, 1.0f}, Lit(kTrim * (0.9f - 0.07f * static_cast<float>(k))));
    }
    // The long walls: a tall lancet to each bay between buttresses, broken down in the middle on both sides.
    constexpr float kBay = 5.0f;
    for (const float s : {-1.0f, 1.0f}) {
        const auto top = [s](float t) {
            const float dip = s < 0.0f ? 1.0f - glm::smoothstep(4.0f, 11.0f, std::abs(t - 24.0f)) : 1.0f - glm::smoothstep(5.0f, 13.0f, std::abs(t - 12.0f));
            return glm::mix(kEaves, s < 0.0f ? 3.2f : 2.3f, dip);
        };
        Stonework(f, {s * W, kFront}, {s * W, kBack}, 1.1f, kEaves, top, [](float t) {
            Holes h{};
            const float d = std::fmod(t, kBay) - kBay * 0.5f;
            if (t > 7.5f && std::abs(d) < 1.05f) h[0] = {2.6f, Pointed(d, 1.05f, 7.0f, 1.8f)};
            return h;
        });
        for (int i = 1; i <= 8; ++i) {
            const float z = kFront - kBay * static_cast<float>(i), t = kBay * static_cast<float>(i), h = std::min(9.0f, top(t) - 0.3f);
            if (t < 7.0f) continue;
            f.Solid(s * (W + 1.0f), h * 0.35f - 0.3f, z, {1.5f, h * 0.7f + 0.6f, 1.1f}, Lit(kStone * 0.9f));
            f.Box(s * (W + 0.75f), h * 0.5f, z, {0.9f, h, 0.95f}, Lit(kStone * 0.93f));
            f.Box(s * (W + 1.0f), h * 0.7f + 0.1f, z, {1.7f, 0.2f, 1.25f}, Lit(kTrim * 0.9f), 0.0f, 0.0f, s * -0.3f);
        }
        for (int i = 1; i < 8; ++i) {
            const float t = kBay * (static_cast<float>(i) + 0.5f), z = kFront - t;
            if (t < 7.5f) continue;
            f.Box(s * W, 2.55f, z, {1.5f, 0.22f, 2.5f}, Lit(kTrim * 0.9f));
            if (top(t) < 9.0f) continue;
            const Frame side(b, f.P(s * W, 0.0f, z), f.yaw + kPi * 0.5f);
            side.Box(0.0f, 5.3f, 0.0f, {0.16f, 5.4f, 0.22f}, Lit(kTrim));
            for (const float y : {4.4f, 6.2f}) side.Box(0.0f, y, 0.0f, {2.1f, 0.1f, 0.14f}, Lit(kTrim * 0.9f));
            for (const float o : {-0.5f, 0.5f}) for (const float o2 : {-0.5f, 0.5f}) Rib(b, side.P(o - 0.5f, 6.9f, o2), side.P(o + 0.5f, 6.9f, o2), 0.9f, 0.12f, Lit(kTrim));
            for (int k = 0; k < 6; ++k) {
                if (b.Chance(0.55f)) continue;
                const glm::vec3 glass = k % 3 == 0 ? glm::vec3(0.12f, 0.34f, 0.7f) : k % 3 == 1 ? glm::vec3(1.0f, 0.55f, 0.12f) : glm::vec3(0.85f, 0.78f, 0.5f);
                side.Box(k % 2 == 0 ? -0.5f : 0.5f, 3.5f + 1.8f * static_cast<float>(k / 2), 0.0f, {0.9f, 1.66f, 0.05f}, Steady(glass * 0.42f));
            }
        }
    }
    // The east wall: three great lancets looking out to sea, where the sun comes up behind the altar.
    Stonework(f, {-W, kBack}, {W, kBack}, 1.2f, 18.0f, [](float t) {
        const float x = t - W;
        return x < -6.0f ? 8.0f + (x + 11.0f) * 0.9f : 18.0f - std::abs(x) * 0.62f;
    }, [](float t) {
        Holes h{};
        const float x = t - W;
        if (std::abs(x) < 1.9f) h[0] = {3.4f, Pointed(x, 1.9f, 10.6f, 3.0f)};
        for (const float at : {-5.6f, 5.6f}) if (std::abs(x - at) < 1.35f) h[0] = {3.4f, Pointed(x - at, 1.35f, 8.4f, 2.1f)};
        return h;
    });
    for (const auto& [x, half, spring, rise] : {std::array{0.0f, 1.9f, 10.6f, 3.0f}, {-5.6f, 1.35f, 8.4f, 2.1f}, {5.6f, 1.35f, 8.4f, 2.1f}}) {
        Rib(b, f.P(x - half, spring, kBack + 0.7f), f.P(x + half, spring, kBack + 0.7f), rise, 0.3f, Lit(kTrim));
        for (const float s : {-1.0f, 1.0f}) f.Box(x + s * half, (spring + 3.4f) * 0.5f, kBack + 0.7f, {0.3f, spring - 3.4f, 0.3f}, Lit(kTrim));
        f.Box(x, 3.35f, kBack, {half * 2.0f + 0.7f, 0.24f, 1.7f}, Lit(kTrim * 0.92f));
        f.Box(x, (3.4f + spring) * 0.5f + 0.4f, kBack, {0.18f, spring - 2.4f, 0.2f}, Lit(kTrim));
        for (float y = 5.0f; y < spring; y += 1.9f) f.Box(x, y, kBack, {half * 2.0f, 0.12f, 0.14f}, Lit(kTrim * 0.9f));
        for (float y = 3.5f; y < spring - 1.0f; y += 1.9f) {
            for (const float s : {-1.0f, 1.0f}) if (b.Chance(0.4f)) f.Box(x + s * half * 0.5f, y + 0.7f, kBack, {half * 0.92f, 1.5f, 0.05f}, Steady(glm::vec3(1.1f, 0.62f, 0.14f) * 0.5f));
        }
    }

    // The nave's columns, hard by the walls, and the two ribs of the vault that never fell.
    static constexpr float kStand[2][7] = {{1.0f, 1.0f, 0.22f, 0.45f, 1.0f, 1.0f, 1.0f}, {0.35f, 0.14f, 1.0f, 1.0f, 0.6f, 1.0f, 1.0f}};
    constexpr float kTall = 8.8f, kColumnX = 8.5f;
    for (int side = 0; side < 2; ++side) {
        const float s = side == 0 ? -1.0f : 1.0f;
        for (int i = 0; i < 7; ++i) {
            const float z = 9.0f - 5.0f * static_cast<float>(i);
            Column(b, f.P(s * kColumnX, 0.0f, z), kTall, kStand[side][i], 0.48f);
            if (i < 6 && kStand[side][i] >= 1.0f && kStand[side][i + 1] >= 1.0f) Rib(b, f.P(s * kColumnX, kTall + 0.2f, z), f.P(s * kColumnX, kTall + 0.2f, z - 5.0f), 1.9f, 0.5f, Lit(kTrim * 0.95f));
        }
    }
    for (const float z : {-21.0f, -16.0f}) Rib(b, f.P(-kColumnX, kTall + 0.2f, z), f.P(kColumnX, kTall + 0.2f, z), 6.4f, 0.62f, Lit(kTrim * 0.95f));
    Rib(b, f.P(-kColumnX, kTall + 0.2f, 9.0f), f.P(kColumnX, kTall + 0.2f, 9.0f), 6.4f, 0.62f, Lit(kTrim * 0.95f), 0.42f);
    Rib(b, f.P(kColumnX, kTall + 0.2f, -1.0f), f.P(-kColumnX, kTall + 0.2f, -1.0f), 6.4f, 0.62f, Lit(kTrim * 0.95f), 0.32f);
    b.Beam(f.P(0.0f, kTall + 6.6f, -21.0f), f.P(0.0f, kTall + 6.6f, -16.0f), 0.55f, Lit(kTrim * 0.95f));
    b.Beam(f.P(0.0f, kTall + 6.6f, -21.0f), f.P(0.0f, 16.2f, kBack), 0.5f, Lit(kTrim * 0.95f));
    for (const auto& [x, z, turn] : {std::array{-9.6f, -3.4f, 0.3f}, {9.5f, 6.6f, 0.1f}, {9.4f, 1.6f, 1.2f}, {-9.4f, 1.4f, 0.8f}}) { // drums of the rest
        b.Mesh().AddCylinder(Transform(f.P(x, 0.42f, z), {0.95f, 1.5f, 0.95f}, f.yaw + turn, kPi * 0.5f), 14, Lit(kStone * 0.95f));
        b.Collision().AddCylinder({f.P(x, 0, z).x, f.P(x, 0, z).z}, 0.6f, f.P(0, 0, 0).y - 0.2f, f.P(0, 0, 0).y + 0.9f);
        Rubble(b, f.P(x, 0.0f, z + 0.8f), 0.9f, 7);
    }

    // The floor: pale flags, cracked and grown through, with a gilded sun laid into the middle of them.
    f.Box(0.0f, -0.08f, (kFront + kBack) * 0.5f, {W * 2.0f, 0.18f, kFront - kBack}, Lit({0.17f, 0.16f, 0.10f}));
    for (int i = 0; i < 13; ++i) {
        for (int k = 0; k < 24; ++k) {
            const float x = -9.6f + 1.6f * static_cast<float>(i), z = kFront - 1.6f - 1.6f * static_cast<float>(k);
            if (b.Chance(0.1f)) {
                if (b.Chance(0.7f)) b.GrassTuft(f.P(x + b.R(-0.4f, 0.4f), 0.0f, z + b.R(-0.4f, 0.4f)));
                continue;
            }
            const bool aisle = i >= 5 && i <= 7;
            f.Box(x, 0.03f, z, {1.55f, 0.05f, 1.55f}, Lit((aisle ? kTrim * 0.95f : kStone * 0.72f) * b.R(0.82f, 1.08f)), b.R(-0.015f, 0.015f));
        }
    }
    {
        const glm::vec3 c = f.P(0.0f, 0.062f, -4.0f);
        const Frame flat(b, c, f.yaw);
        b.Mesh().AddDisc(c, 1.7f, 28, Lit(kGold * 0.95f));
        b.Mesh().AddDisc(c + glm::vec3(0, 0.004f, 0), 1.35f, 28, Lit(kTrim));
        b.Mesh().AddDisc(c + glm::vec3(0, 0.008f, 0), 1.1f, 28, Lit(kGold * 1.1f));
        for (int i = 0; i < 16; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 16.0f, len = i % 2 == 0 ? 2.5f : 1.5f, half = i % 2 == 0 ? 0.32f : 0.24f;
            const auto P = [&](float r, float o) { return flat.P(std::sin(a) * r + std::cos(a) * o, 0.006f, std::cos(a) * r - std::sin(a) * o); };
            b.Mesh().AddTriangle(P(1.85f, -half), P(1.85f + len, 0.0f), P(1.85f, half), Lit(kGold * (i % 2 == 0 ? 1.0f : 0.75f)));
            b.Mesh().AddTriangle(P(1.85f, -half), P(1.85f, half), P(1.85f + len, 0.0f), Lit(kGold * (i % 2 == 0 ? 1.0f : 0.75f)));
        }
    }

    // The altar, split down the middle by the sword that was driven into it. The fire behind it still burns.
    for (int k = 0; k < 2; ++k) f.Solid(0.0f, 0.08f + 0.16f * static_cast<float>(k), -22.6f - 0.5f * static_cast<float>(k), {11.0f - 1.6f * static_cast<float>(k), 0.2f, 5.4f - 1.0f * static_cast<float>(k)}, Lit(kTrim * (0.85f + 0.08f * static_cast<float>(k))));
    for (const float s : {-1.0f, 1.0f}) {
        f.Box(s * 0.86f, 0.85f, -22.9f, {1.6f, 1.05f, 1.3f}, Lit(kTrim), 0.0f, 0.0f, s * 0.045f);
        f.Box(s * 0.9f, 1.42f, -22.9f, {1.85f, 0.18f, 1.6f}, Lit(kTrim * 1.08f), 0.0f, 0.0f, s * 0.045f);
        f.Box(s * 0.86f, 1.18f, -22.22f, {1.5f, 0.1f, 0.06f}, Lit(kGold), 0.0f, 0.0f, s * 0.045f);
        const glm::vec3 stand = f.P(s * 3.9f, 0.3f, -23.4f); // tall candlesticks
        b.Mesh().AddCylinder(Transform(stand + glm::vec3(0, 0.9f, 0), {0.12f, 1.8f, 0.12f}), 8, Lit(kGold * 0.8f));
        b.Mesh().AddTaper(Transform(stand + glm::vec3(0, 0.1f, 0), {0.6f, 0.2f, 0.6f}), 10, 0.5f, Lit(kGold * 0.6f));
        b.Mesh().AddTaper(Transform(stand + glm::vec3(0, 1.85f, 0), {0.3f, 0.2f, 0.3f}), 10, 1.8f, Lit(kGold * 0.8f));
        b.Candle(stand + glm::vec3(0, 1.95f, 0), 0.6f, 0.09f);
        b.Collision().AddCylinder({stand.x, stand.z}, 0.25f, stand.y - 0.3f, stand.y + 2.0f);
    }
    Sun(f, 0.0f, 0.86f, -22.2f, 0.34f, Lit(kGold * 1.2f), Lit(kGold * 1.2f));
    b.Collision().AddBox(f.P(0.0f, 0.8f, -22.9f), {3.7f, 1.6f, 1.7f}, f.yaw);
    Sword(b, f.L * glm::translate(glm::mat4(1.0f), {0.0f, 0.85f, -22.9f}) * glm::rotate(glm::mat4(1.0f), 0.05f, glm::vec3(0, 0, 1)), 1.75f, Steady({1.05f, 0.92f, 0.62f}), Lit(kGold * 1.4f));
    {
        const glm::vec3 g = f.P(0.0f, 0.3f, -24.7f);
        b.Mesh().AddTaper(Transform(g + glm::vec3(0, 0.6f, 0), {1.5f, 1.3f, 1.5f}), 12, 0.6f, Lit(kTrim));
        b.Mesh().AddTaper(Transform(g + glm::vec3(0, 1.5f, 0), {1.1f, 0.6f, 1.1f}), 16, 2.0f, Lit(kGold * 0.85f));
        b.Collision().AddCylinder({g.x, g.z}, 0.95f, g.y - 0.3f, g.y + 1.8f);
        GoldenFlame(b, g + glm::vec3(0, 1.7f, 0), 1.35f, 1.6f);
    }
    for (const float s : {-1.0f, 1.0f}) {
        Knight(b, f.P(s * 8.7f, 0.0f, -23.6f), f.yaw - s * 0.35f, 2.5f, s > 0.0f ? Fate::Whole : Fate::Headless);
        b.ColorLight(f.P(s * 6.0f, 4.0f, -6.0f), kDawnLight * 0.55f, 14.0f);
    }
}

void Yard(const Frame& f)
{
    PropBuilder& b = f.b;
    // The paved way from the gate to the door, between the order's knights: some still standing.
    for (int k = 0; k < 11; ++k) {
        for (int i = 0; i < 4; ++i) {
            if (!b.Chance(0.12f)) f.Box(-2.4f + 1.6f * static_cast<float>(i) + b.R(-0.05f, 0.05f), 0.0f, 16.6f + 1.7f * static_cast<float>(k), {1.5f, 0.09f, 1.6f}, Lit(kStone * b.R(0.74f, 1.0f)), b.R(-0.04f, 0.04f));
        }
    }
    static constexpr Fate kFates[2][3] = {{Fate::Whole, Fate::Headless, Fate::Whole}, {Fate::Fallen, Fate::Whole, Fate::Headless}};
    for (int side = 0; side < 2; ++side) {
        const float s = side == 0 ? -1.0f : 1.0f;
        for (int i = 0; i < 3; ++i) Knight(b, f.P(s * 6.0f, 0.0f, 18.6f + 4.4f * static_cast<float>(i)), f.yaw - s * kPi * 0.5f, 2.3f, kFates[side][i]);
    }
    // The founder, five times the height of a man. His head came down first.
    Knight(b, f.P(-22.5f, 0.0f, 22.5f), f.yaw + 0.55f, 9.6f, Fate::Headless);
    {
        const glm::vec3 g = f.P(-14.6f, 0.45f, 27.6f);
        const glm::mat4 L = glm::translate(glm::mat4(1.0f), g) * glm::rotate(glm::mat4(1.0f), f.yaw + 0.5f, glm::vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), -0.75f, glm::vec3(1, 0, 0)) * glm::rotate(glm::mat4(1.0f), 0.35f, glm::vec3(0, 0, 1));
        b.Mesh().AddCylinder(L * Transform({0, 0, 0}, {1.7f, 1.8f, 1.85f}), 16, Lit(kTrim * 0.85f));
        b.Mesh().AddSmoothSphere(L * Transform({0, 0.9f, 0}, {1.7f, 0.75f, 1.85f}), 8, 16, Lit(kTrim * 0.85f));
        b.Mesh().AddBox(L * Transform({0, 0.25f, 0.86f}, {1.2f, 0.17f, 0.2f}), Lit(kDark));
        b.Mesh().AddBox(L * Transform({0, 0.0f, 0.92f}, {0.17f, 1.6f, 0.14f}), Lit(kTrim * 0.7f));
        b.Collision().AddCylinder({g.x, g.z}, 1.15f, g.y - 1.0f, g.y + 1.2f);
        Rubble(b, g + glm::vec3(1.6f, -0.45f, 0.8f), 1.3f, 8);
    }

    // The order's dead, each under the sword they carried.
    for (int row = 0; row < 7; ++row) {
        for (int k = 0; k < 5; ++k) {
            const float x = 17.5f + 3.4f * static_cast<float>(k), z = -26.0f + 4.0f * static_cast<float>(row);
            if (z > -1.0f && x > 17.0f) continue; // where the tower fell
            if (b.Chance(0.08f)) continue;
            const glm::vec3 g = f.P(x + b.R(-0.15f, 0.15f), 0.0f, z + b.R(-0.15f, 0.15f));
            const Frame grave(b, g, f.yaw + b.R(-0.06f, 0.06f));
            b.Mesh().AddSmoothSphere(Transform(grave.P(0, 0.0f, 1.0f), {1.05f, 0.5f, 2.3f}, grave.yaw), 6, 12, Lit(glm::vec3(0.13f, 0.17f, 0.05f) * b.R(0.85f, 1.15f)));
            for (int i = 0; i < 6; ++i) grave.Box(i % 2 == 0 ? -0.6f : 0.6f, 0.06f, 0.2f + 0.75f * static_cast<float>(i / 2), {0.24f, 0.2f, 0.5f}, Lit(kStone * b.R(0.75f, 1.0f)), b.R(-0.2f, 0.2f));
            grave.Box(0.0f, 0.12f, -0.25f, {0.8f, 0.3f, 0.5f}, Lit(kStone * 0.85f));
            Sword(b, grave.L * glm::translate(glm::mat4(1.0f), {0, 0.12f, -0.25f}) * glm::rotate(glm::mat4(1.0f), b.R(-0.14f, 0.14f), glm::vec3(0, 0, 1)) * glm::rotate(glm::mat4(1.0f), b.R(-0.1f, 0.1f), glm::vec3(1, 0, 0)), 0.95f, Lit(glm::mix(kSteel, glm::vec3(0.2f, 0.1f, 0.05f), b.R(0.1f, 0.6f)) * 0.8f), Lit(kGold * b.R(0.5f, 0.9f)));
            b.Collision().AddCylinder({g.x, g.z}, 0.35f, g.y - 0.3f, g.y + 1.4f);
            if (b.Chance(0.3f)) b.Bush(grave.P(b.R(-0.4f, 0.4f), 0.05f, 1.9f), 0.4f);
        }
    }

    // The training yard: a ring of sand, the posts they practised on, racks nobody has cleared.
    {
        const glm::vec3 c = f.P(24.0f, 0.02f, 24.0f);
        b.Mesh().AddDisc(c, 6.2f, 32, Lit({0.42f, 0.34f, 0.22f}));
        for (int i = 0; i < 26; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 26.0f;
            if (!b.Chance(0.15f)) b.Mesh().AddBox(Transform(c + glm::vec3(std::cos(a) * 6.3f, 0.06f, std::sin(a) * 6.3f), {0.5f, 0.26f, 1.36f}, -a), Lit(kStone * b.R(0.75f, 1.0f)));
        }
        for (const auto& [x, z, lean] : {std::array{22.0f, 22.0f, 0.05f}, {26.5f, 22.5f, 0.3f}, {24.2f, 27.0f, -0.1f}}) {
            const glm::mat4 L = f.L * glm::translate(glm::mat4(1.0f), {x, 0.0f, z}) * glm::rotate(glm::mat4(1.0f), lean, glm::vec3(0, 0, 1));
            const glm::vec4 wood = b.WoodColor(0.1f), straw = Lit({0.42f, 0.32f, 0.13f});
            b.Mesh().AddCylinder(L * Transform({0, 0.9f, 0}, {0.16f, 1.9f, 0.16f}), 8, wood);
            b.Mesh().AddBox(L * Transform({0, 1.35f, 0}, {1.4f, 0.12f, 0.12f}), wood);
            b.Mesh().AddTaper(L * Transform({0, 1.15f, 0}, {0.5f, 0.85f, 0.42f}), 10, 1.15f, straw);
            b.Mesh().AddSmoothSphere(L * Transform({0, 1.85f, 0}, glm::vec3(0.36f)), 7, 10, straw);
            b.Mesh().AddCylinder(L * Transform({0.62f, 1.25f, 0.12f}, {0.7f, 0.07f, 0.7f}, 0.0f, kPi * 0.5f), 16, Lit(kLinen * 0.7f));
            b.Mesh().AddCylinder(L * Transform({0.62f, 1.25f, 0.17f}, {0.3f, 0.06f, 0.3f}, 0.0f, kPi * 0.5f), 12, Lit(kGold * 0.8f));
            const glm::vec3 g = f.P(x, 0, z);
            b.Collision().AddCylinder({g.x, g.z}, 0.35f, g.y - 0.2f, g.y + 2.0f);
        }
        const Frame rack(b, f.P(32.6f, 0.0f, 22.0f), f.yaw - kPi * 0.5f);
        for (const float x : {-1.6f, 1.6f}) b.Beam(rack.P(x, 0, 0), rack.P(x, 1.5f, 0), 0.14f, b.WoodColor(0.1f));
        for (const float y : {0.5f, 1.35f}) b.Beam(rack.P(-1.7f, y, 0), rack.P(1.7f, y, 0), 0.1f, b.WoodColor(0.1f));
        b.Collision().AddBox(rack.P(0, 0.7f, 0), {3.6f, 1.6f, 0.5f}, rack.yaw);
        for (float x = -1.2f; x < 1.4f; x += 0.6f) {
            if (!b.Chance(0.2f)) Sword(b, rack.L * glm::translate(glm::mat4(1.0f), {x, 0.02f, 0.42f}) * glm::rotate(glm::mat4(1.0f), -0.24f, glm::vec3(1, 0, 0)), 1.0f, Lit(kSteel * b.R(0.6f, 0.95f)), Lit(kGold * 0.6f));
        }
    }

    // The cloister, down the church's other side: an arcade round a square of grass and a dry well-head, half of it fallen.
    {
        constexpr float x0 = -31.0f, x1 = -16.5f, z0 = -26.0f, z1 = 2.0f, kHigh = 2.9f;
        const auto side = [&](glm::vec2 a, glm::vec2 c, auto&& stands) {
            const float len = glm::distance(a, c);
            const int n = static_cast<int>(std::round(len / 2.4f));
            for (int i = 0; i <= n; ++i) {
                const glm::vec2 p = glm::mix(a, c, static_cast<float>(i) / static_cast<float>(n)), q = glm::mix(a, c, static_cast<float>(i + 1) / static_cast<float>(n));
                const float up = stands(i), next = i < n ? stands(i + 1) : 0.0f;
                Column(b, f.P(p.x, 0.0f, p.y), kHigh, up, 0.2f);
                if (up < 1.0f || next < 1.0f) continue;
                Rib(b, f.P(p.x, kHigh + 0.2f, p.y), f.P(q.x, kHigh + 0.2f, q.y), 1.0f, 0.3f, Lit(kTrim));
                const glm::vec2 m = (p + q) * 0.5f, d = glm::normalize(q - p);
                f.Box(m.x, kHigh + 1.55f, m.y, {2.42f, 0.5f, 0.6f}, Lit(kStone), std::atan2(-d.y, d.x));
                f.Box(m.x, kHigh + 1.86f, m.y, {2.46f, 0.16f, 0.85f}, Lit(kTrim * 0.92f), std::atan2(-d.y, d.x));
            }
        };
        const auto broken = [&](int from, int to, float left) { return [=](int i) { return i >= from && i <= to ? left + 0.13f * static_cast<float>((i * 7) % 4) : 1.0f; }; };
        side({x0, z1}, {x1, z1}, broken(4, 5, 0.3f));
        side({x0, z0}, {x1, z0}, broken(0, 3, 0.2f));
        side({x0, z0 + 2.4f}, {x0, z1 - 2.4f}, broken(0, 4, 0.25f));
        side({x1, z0 + 2.4f}, {x1, z1 - 2.4f}, broken(6, 7, 0.4f));
        const glm::vec3 g = f.P((x0 + x1) * 0.5f, 0.0f, (z0 + z1) * 0.5f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0, 0.35f, 0), {4.4f, 1.0f, 4.4f}), 8, Lit(kStone * 0.85f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0, 0.86f, 0), {4.8f, 0.2f, 4.8f}), 8, Lit(kTrim * 0.95f));
        b.Mesh().AddDisc(g + glm::vec3(0, 0.98f, 0), 1.85f, 20, StillWater({0.05f, 0.10f, 0.10f}));
        b.Mesh().AddTaper(Transform(g + glm::vec3(0, 1.5f, 0), {0.8f, 1.9f, 0.8f}), 10, 0.6f, Lit(kTrim * 0.9f));
        Sun(Frame(b, g, f.yaw + 0.4f), 0.0f, 3.0f, 0.0f, 0.55f, Lit(kGold * 1.1f), Lit(kGold * 1.1f), 0.12f);
        b.Collision().AddCylinder({g.x, g.z}, 2.35f, g.y - 0.5f, g.y + 1.1f);
        for (const float s : {-1.0f, 1.0f}) f.Solid((x0 + x1) * 0.5f, 0.4f, (z0 + z1) * 0.5f + s * 5.4f, {2.4f, 0.8f, 0.6f}, Lit(kTrim * 0.85f)); // benches
        b.BroadleafTree(f.P(x0 + 4.0f, 0.0f, z1 - 4.6f), 7.5f);
        Rubble(b, f.P(x0 + 1.0f, 0.0f, z0 + 5.0f), 1.8f, 14);
        Rubble(b, f.P(x0 - 0.5f, 0.0f, z0 + 10.0f), 1.5f, 11);
        Rubble(b, f.P(x1 + 0.5f, 0.0f, z1 - 7.0f), 1.3f, 9);
    }

    // Grass and flowers have the run of the place now.
    const auto built = [&](glm::vec2 p) {
        return (std::abs(p.x) < W + 8.0f && p.y > 6.0f && p.y < kFront + 3.5f) || (std::abs(p.x) < W + 2.3f && p.y > kBack - 1.2f && p.y < kFront + 3.0f) ||
               (std::abs(p.x) < 3.4f && p.y > kFront) || glm::distance(p, {24.0f, 24.0f}) < 6.8f;
    };
    for (int i = 0; i < 1500; ++i) {
        const glm::vec2 p(b.R(-kWallX + 1.2f, kWallX - 1.2f), b.R(kWallBack + 1.2f, kDawnwatchGate - 1.2f));
        if (built(p)) continue;
        if (i % 26 == 0) b.Bush(f.P(p.x, 0.0f, p.y), b.R(0.4f, 0.8f));
        else b.GrassTuft(f.P(p.x, 0.0f, p.y));
    }
}

// The island outside the walls: turf, a few trees the wind has left standing.
void Turf(PropBuilder& b)
{
    for (int i = 0; i < 1900; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = b.R(38.0f, 76.0f);
        const glm::vec2 v(std::cos(a) * r, std::sin(a) * r), p = kDawnwatch + v;
        const bool inside = v.x > kWallBack - 4.0f && v.x < kDawnwatchGate + 4.5f && std::abs(v.y) < kWallX + 4.0f;
        if (inside || DawnwatchCoast(p.x, p.y) < 1.5f || PilgrimsRoadDistance(p.x, p.y) < 4.5f) continue;
        if (i % 48 == 0 && PilgrimsRoadDistance(p.x, p.y) > 11.0f) b.PineTree(At(p, -0.1f), b.R(5.0f, 8.5f));
        else if (i % 21 == 0) b.Bush(At(p), b.R(0.5f, 1.1f));
        else if (i % 33 == 0) b.Rock(At(p, 0.1f), b.R(0.5f, 1.4f), 0.05f);
        else b.GrassTuft(At(p));
    }
}

} // namespace

bool Clears(glm::vec2 p, float margin) { return p.x < 960.0f && PilgrimsRoadDistance(p.x, p.y) < 3.2f + margin; }

void Abbey(PropBuilder& b)
{
    Road(b);
    const Frame f(b, {kDawnwatch.x, kDawnwatchLevel, kDawnwatch.y}, kPi * 0.5f); // its front, +Z, looks west down the causeway
    Walls(f);
    Towers(f);
    Church(f);
    Yard(f);
    Turf(b);
}

} // namespace mv::dawnwatch
