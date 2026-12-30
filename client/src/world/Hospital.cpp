#include "Hospital.h"

#include "BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <array>
#include <cmath>

namespace mv::greymarsh {

namespace {

using namespace mainland;
using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;

const glm::vec3 kBrick{0.185f, 0.135f, 0.115f}; // soot-stained brick,
const glm::vec3 kDressed{0.33f, 0.325f, 0.29f}; // the paler stone round its openings,
const glm::vec3 kSlate{0.075f, 0.085f, 0.095f};
const glm::vec3 kPlaster{0.27f, 0.34f, 0.29f};  // and the ward's old green paint
const glm::vec3 kIron{0.045f, 0.045f, 0.048f};
const glm::vec3 kRust{0.15f, 0.07f, 0.035f};
const glm::vec3 kLinen{0.42f, 0.40f, 0.33f};
const glm::vec3 kDark{0.012f, 0.014f, 0.016f};
const glm::vec3 kPale{0.35f, 1.5f, 1.25f};      // the light that's still burning, though nobody lit it
const glm::vec3 kColdLight{0.42f, 1.25f, 1.2f};

// The hospital's own measurements, in its frame: x across the front, +z out of the doors.
constexpr float W = kHospitalWard.x + 0.5f, D = kHospitalWard.y + 0.5f; // the middles of the ward's walls
constexpr float kThick = 1.0f, kTall = 9.6f, kRidge = 15.4f;
constexpr float kDoor = 2.3f; // half the doorway's width
constexpr float kFenceX = 47.0f, kFenceBack = -25.0f, kFenceFront = 40.0f;

glm::vec4 Steady(const glm::vec3& c) { return glm::vec4(c, 0.5f); } // a glow that never flickers
glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }
glm::vec4 Brick(PropBuilder& b) { return Lit(kBrick * b.R(0.86f, 1.12f)); }

// Its emblem: a green cross on a pale disc. Not lit from anywhere, but it shows at night.
void Emblem(const Frame& f, float x, float y, float z, float size)
{
    f.b.Mesh().AddCylinder(Transform(f.P(x, y, z), {size * 1.5f, 0.1f, size * 1.5f}, f.yaw, kPi * 0.5f), 24, Lit(kDressed));
    const glm::vec4 green = Steady({0.16f, 1.0f, 0.66f});
    f.Box(x, y, z + 0.08f, {size, size * 0.3f, 0.06f}, green);
    f.Box(x, y, z + 0.08f, {size * 0.3f, size, 0.06f}, green);
}

// A wall of the ward from a to c, `out` the way it faces: brick bays between piers, a real opening on each floor of
// every bay. `standing(t)` is how high it still stands `t` metres along. Bays inside the doorway (about x = 0) are left out.
template <typename F>
void WardWall(const Frame& f, glm::vec2 a, glm::vec2 c, glm::vec2 out, const F& standing, bool door)
{
    PropBuilder& b = f.b;
    const float len = glm::distance(a, c);
    const int bays = static_cast<int>(std::round(len / 3.45f));
    const float bay = len / static_cast<float>(bays), pier = 1.25f, open = bay - pier;
    const glm::vec2 dir = (c - a) / len;
    const float yaw = std::atan2(-dir.y, dir.x);
    // A block of the wall `w` wide about `t` metres along, from y0 up to y1 or as high as the wall still stands.
    const auto block = [&](float t, float w, float y0, float y1, float top, const glm::vec4& color, float deep = kThick, float shift = 0.0f) {
        y1 = std::min(y1, top);
        if (y1 - y0 < 0.12f) return;
        const glm::vec2 p = a + dir * t + out * shift;
        f.Box(p.x, (y0 + y1) * 0.5f, p.y, {w, y1 - y0, deep}, color, yaw);
    };
    for (int i = 0; i <= bays; ++i) {
        const float t = bay * static_cast<float>(i);
        const glm::vec2 p = a + dir * t;
        if (door && std::abs(p.x) < kDoor) continue;
        const float top = std::min(kTall, standing(t) + (standing(t) < kTall ? b.R(-0.4f, 0.8f) : 0.0f));
        block(t, pier, -0.6f, kTall, top, Brick(b));
        block(t, pier * 0.6f, -0.6f, kTall - 0.8f, top, Lit(kBrick * 0.8f), 0.4f, kThick * 0.5f + 0.1f);
        block(t, pier - 0.02f, 0.0f, 3.9f, top, Lit(kPlaster * b.R(0.7f, 1.0f)), 0.06f, -kThick * 0.5f - 0.02f);
        const glm::vec3 g = f.P(p.x, 0.0f, p.y);
        b.Collision().AddBox(g + glm::vec3(0.0f, top * 0.5f - 0.5f, 0.0f), {pier, top + 1.0f, kThick}, f.yaw + yaw);
        if (top < kTall - 0.3f) { // loose courses along the break
            for (int k = 0; k < 3; ++k) block(t + b.R(-0.4f, 0.4f), b.R(0.3f, 0.6f), top - 0.1f, top + b.R(0.15f, 0.5f), kTall, Brick(b), b.R(0.5f, 0.95f));
        }
    }
    for (int i = 0; i < bays; ++i) {
        const float t = bay * (static_cast<float>(i) + 0.5f);
        const glm::vec2 p = a + dir * t;
        if (door && std::abs(p.x) < kDoor) continue;
        const float top = std::min(kTall, standing(t) + (standing(t) < kTall ? b.R(-0.9f, 0.5f) : 0.0f));
        block(t, open, -0.6f, 1.25f, top, Brick(b));
        block(t, open, 4.0f, 5.5f, top, Brick(b));
        block(t, open, 8.1f, kTall, top, Brick(b));
        block(t, open, 0.0f, 1.2f, top, Lit(kPlaster * glm::vec3(0.55f, 0.62f, 0.55f)), 0.06f, -kThick * 0.5f - 0.02f);
        block(t, open, 4.1f, 5.4f, top, Lit(kPlaster * b.R(0.75f, 1.0f)), 0.06f, -kThick * 0.5f - 0.02f);
        const glm::vec3 g = f.P(p.x, 0.0f, p.y);
        const float solid = std::min(top, kTall);
        b.Collision().AddBox(g + glm::vec3(0.0f, solid * 0.5f - 0.5f, 0.0f), {open, solid + 1.0f, kThick}, f.yaw + yaw);
        for (const auto& [low, high] : {std::array{1.25f, 4.0f}, std::array{5.5f, 8.1f}}) {
            if (top < high + 0.2f) continue;
            block(t, open + 0.3f, low - 0.12f, low + 0.06f, top, Lit(kDressed * b.R(0.75f, 1.0f)), kThick + 0.35f); // sill
            block(t, open + 0.3f, high - 0.05f, high + 0.24f, top, Lit(kDressed * b.R(0.75f, 1.0f)), kThick + 0.2f); // lintel
            for (float x = -open * 0.25f; x < open * 0.3f; x += open * 0.25f) { // what's left of the sashes
                if (!b.Chance(0.25f)) block(t + x, 0.07f, low, b.Chance(0.3f) ? (low + high) * 0.5f : high, top, Lit(kDressed * 0.5f), 0.08f);
            }
            for (const float up : {0.36f, 0.68f}) {
                if (!b.Chance(0.3f)) block(t, open, glm::mix(low, high, up) - 0.08f, glm::mix(low, high, up) + 0.05f, top, Lit(kDressed * 0.5f), 0.08f);
            }
            if (low < 2.0f && b.Chance(0.3f)) { // boarded over, once
                for (int k = 0; k < 3; ++k) {
                    const glm::vec2 q = p + out * (kThick * 0.5f + 0.08f);
                    if (!b.Chance(0.2f)) f.Box(q.x, low + 0.5f + 0.85f * static_cast<float>(k), q.y, {open + 0.7f, 0.3f, 0.07f}, b.WoodColor(0.25f), yaw, 0.0f, b.R(-0.16f, 0.16f));
                }
            }
        }
    }
    if (len < 30.0f) return;
    for (float t = 0.0f; t < len - 1.0f; t += 2.0f) { // the string course between the floors, and the cornice
        const float at = t + 1.0f, top = standing(at);
        if (door && std::abs((a + dir * at).x) < kDoor + 1.0f) continue;
        block(at, 2.02f, 4.62f, 4.92f, top - 0.8f, Lit(kDressed * 0.8f), 0.3f, kThick * 0.5f + 0.1f);
        if (top >= kTall) block(at, 2.02f, kTall - 0.35f, kTall, kTall, Lit(kDressed * 0.85f), 0.5f, kThick * 0.5f + 0.15f);
    }
}

// An iron bedstead, its head against local -Z. `state`: 0 made, 1 stripped to a stained mattress, 2 thrown on its side.
void Bed(PropBuilder& b, const glm::vec3& g, float yaw, int state)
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

// A torn curtain on its rail, running `len` metres along local Z from g: they hung between the beds.
void Curtain(PropBuilder& b, const glm::vec3& g, float yaw, float len)
{
    const Frame f(b, g, yaw);
    for (const float z : {0.0f, len}) b.Beam(f.P(0.0f, 0.0f, z), f.P(0.0f, 2.35f, z), 0.06f, Lit(kIron * 1.4f));
    b.Beam(f.P(0.0f, 2.3f, 0.0f), f.P(0.0f, 2.3f, len), 0.05f, Lit(kIron * 1.4f));
    const float drawn = b.R(0.5f, 0.95f), phase = b.R(0.0f, 6.0f);
    const glm::vec3 c = kLinen * glm::vec3(0.8f, 0.95f, 0.88f) * b.R(0.65f, 1.0f);
    b.Mesh().AddCloth(26, 6, [&](float u, float v) {
        const float hem = 1.75f - 0.55f * std::max(0.0f, std::sin(u * 9.0f + phase)) - 0.2f * std::abs(std::sin(u * 31.0f + phase));
        return f.P(0.09f * std::sin(u * 40.0f * drawn) * (0.5f + 0.5f * v), 2.27f - hem * v, u * drawn * len);
    }, Lit(c), Lit(c * 0.75f));
}

// Glass-fronted shelves of old medicine, back against local -Z. Something in a few of the bottles still shines.
void Cabinet(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    const glm::vec4 wood = b.WoodColor(0.3f);
    b.Collision().AddBox(f.P(0.0f, 1.1f, 0.0f), {1.9f, 2.3f, 0.6f}, yaw);
    f.Box(0.0f, 1.15f, -0.24f, {1.9f, 2.3f, 0.08f}, wood);
    for (const float x : {-0.92f, 0.92f}) f.Box(x, 1.15f, 0.0f, {0.08f, 2.3f, 0.56f}, wood);
    for (int s = 0; s < 5; ++s) {
        const float y = 0.08f + 0.55f * static_cast<float>(s);
        f.Box(0.0f, y, 0.0f, {1.84f, 0.06f, 0.54f}, wood);
        if (s == 4) continue;
        static const glm::vec3 kGlass[] = {{0.05f, 0.13f, 0.08f}, {0.13f, 0.06f, 0.02f}, {0.04f, 0.07f, 0.13f}, {0.22f, 0.23f, 0.2f}};
        for (float x = -0.75f; x < 0.8f; x += 0.19f) {
            if (b.Chance(0.3f)) continue;
            const float h = b.R(0.16f, 0.34f), r = b.R(0.09f, 0.14f), z = b.R(-0.06f, 0.14f);
            const glm::vec4 c = b.Chance(0.1f) ? Glow(kPale * 0.35f) : Lit(kGlass[static_cast<int>(b.R(0.0f, 3.99f))]);
            b.Mesh().AddCylinder(Transform(f.P(x, y + 0.03f + h * 0.5f, z), {r, h, r}), 8, c);
            b.Mesh().AddCylinder(Transform(f.P(x, y + 0.06f + h, z), {r * 0.45f, 0.08f, r * 0.45f}), 6, Lit(kRust));
        }
    }
}

// A wicker-backed chair on two great wheels, turned to face nobody.
void WheeledChair(PropBuilder& b, const glm::vec3& g, float yaw)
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

// The surgeon's table, straps hanging, under a lamp of cold light that still burns.
void Theatre(const Frame& f, float x, float z)
{
    PropBuilder& b = f.b;
    const glm::vec4 steel = Lit({0.24f, 0.25f, 0.25f}), iron = Lit(kIron);
    f.Solid(x, 0.45f, z, {0.5f, 0.9f, 1.1f}, iron);
    f.Solid(x, 0.95f, z, {1.0f, 0.12f, 2.2f}, steel);
    f.Box(x, 1.02f, z + 0.1f, {0.8f, 0.02f, 1.3f}, Lit({0.12f, 0.03f, 0.022f}));
    for (const float at : {-0.5f, 0.35f}) f.Box(x, 1.0f, z + at, {1.06f, 0.09f, 0.12f}, Lit(kRust * 0.7f));
    b.Beam(f.P(x - 1.1f, 0.0f, z - 0.9f), f.P(x - 1.1f, 2.9f, z - 0.9f), 0.09f, iron);
    b.Beam(f.P(x - 1.1f, 2.9f, z - 0.9f), f.P(x, 3.0f, z), 0.08f, iron);
    b.Mesh().AddTaper(Transform(f.P(x, 2.85f, z), {1.1f, 0.35f, 1.1f}), 16, 0.35f, iron);
    b.Mesh().AddCylinder(Transform(f.P(x, 2.67f, z), {0.9f, 0.05f, 0.9f}), 16, Glow(kPale * 0.9f));
    b.ColorLight(f.P(x, 2.3f, z + 0.3f), kColdLight * 1.5f, 11.0f);
    f.Solid(x + 1.5f, 0.45f, z - 0.3f, {0.6f, 0.9f, 0.9f}, Lit(kIron * 1.8f)); // the tray, and what was on it
    for (int i = 0; i < 6; ++i) f.Box(x + 1.32f + 0.07f * static_cast<float>(i), 0.92f, z - 0.3f + b.R(-0.1f, 0.1f), {0.025f, 0.02f, b.R(0.25f, 0.45f)}, steel, b.R(-0.2f, 0.2f));
}

// A lamp of the lane: a leaning iron post. Some of them still burn, a sick pale green.
void PaleLamp(PropBuilder& b, const glm::vec3& g, float yaw, bool lit)
{
    const Frame f(b, g, yaw);
    const float lean = b.R(-0.35f, 0.35f);
    const glm::vec3 top = f.P(lean, 3.0f, 0.0f);
    b.Beam(f.P(0.0f, -0.4f, 0.0f), top, 0.12f, Lit(glm::mix(kIron, kRust, 0.4f)));
    b.Mesh().AddTaper(Transform(f.P(0.0f, 0.2f, 0.0f), {0.5f, 0.5f, 0.5f}), 8, 0.4f, Lit(kIron));
    b.Mesh().AddBox(Transform(top + glm::vec3(0.0f, 0.22f, 0.0f), {0.28f, 0.42f, 0.28f}, yaw), lit ? Glow(kPale) : Lit(kDark));
    for (const float up : {0.0f, 0.44f}) b.Mesh().AddBox(Transform(top + glm::vec3(0.0f, up, 0.0f), {0.38f, 0.06f, 0.38f}, yaw), Lit(kIron));
    b.Mesh().AddCone(Transform(top + glm::vec3(0.0f, 0.62f, 0.0f), {0.5f, 0.32f, 0.5f}, yaw + kPi * 0.25f), 4, Lit(kIron));
    b.Collision().AddCylinder({g.x, g.z}, 0.16f, g.y - 0.3f, g.y + 3.0f);
    if (lit) b.ColorLight(top, kColdLight * 1.2f, 12.0f);
}

// Railings from a to c (in the hospital's frame), stone piers along them; `broken` the share of them down or leaning.
void Railings(const Frame& f, glm::vec2 a, glm::vec2 c, float broken)
{
    PropBuilder& b = f.b;
    const float len = glm::distance(a, c);
    const int n = std::max(1, static_cast<int>(std::round(len / 6.0f)));
    const glm::vec2 dir = (c - a) / len;
    const float yaw = std::atan2(-dir.y, dir.x), step = len / static_cast<float>(n);
    const glm::vec4 iron = Lit(glm::mix(kIron, kRust, 0.3f));
    for (int i = 0; i <= n; ++i) {
        const glm::vec2 p = a + dir * (step * static_cast<float>(i));
        f.Solid(p.x, 1.0f, p.y, {0.7f, 2.6f, 0.7f}, Lit(kBrick * b.R(0.8f, 1.05f)));
        f.Box(p.x, 2.38f, p.y, {0.92f, 0.18f, 0.92f}, Lit(kDressed * 0.8f));
        if (i == n) break;
        if (b.Chance(broken)) continue; // gone altogether
        const glm::vec2 m = p + dir * (step * 0.5f);
        const float lean = b.Chance(broken) ? b.R(0.15f, 0.4f) * (b.Chance(0.5f) ? 1.0f : -1.0f) : 0.0f;
        const Frame s(b, f.P(m.x, 0.0f, m.y), f.yaw + yaw);
        b.Collision().AddBox(s.P(0.0f, 1.0f, 0.0f), {step - 0.6f, 2.4f, 0.3f}, s.yaw);
        const auto lift = [&](float x, float y) { return s.P(x, y * std::cos(lean), y * std::sin(lean)); };
        const float half = step * 0.5f - 0.35f;
        for (const float y : {0.35f, 1.75f}) b.Beam(lift(-half, y), lift(half, y), 0.07f, iron);
        for (float x = -half + 0.2f; x < half; x += 0.32f) {
            if (b.Chance(0.07f)) continue;
            b.Beam(lift(x, 0.05f), lift(x, 2.0f), 0.045f, iron);
            b.Mesh().AddCone(Transform(lift(x, 2.1f), {0.11f, 0.24f, 0.11f}), 4, iron);
        }
    }
}

// A wing: a long two-storey range under a slate roof, shut up, a pale light moving behind a window or two. Its middle is
// at x, z in the hospital's frame; it runs along Z.
void Wing(const Frame& f, float x, float z, float halfWidth, float halfLength)
{
    PropBuilder& b = f.b;
    constexpr float kEaves = 8.4f;
    const Frame w(b, f.P(x, 0.0f, z), f.yaw + kPi * 0.5f); // local X along its length
    w.Solid(0.0f, kEaves * 0.5f - 0.5f, 0.0f, {halfLength * 2.0f, kEaves + 1.0f, halfWidth * 2.0f}, Lit(kBrick));
    w.Box(0.0f, 0.3f, 0.0f, {halfLength * 2.0f + 0.4f, 1.4f, halfWidth * 2.0f + 0.4f}, Lit(kBrick * 0.65f));
    w.Box(0.0f, 4.7f, 0.0f, {halfLength * 2.0f + 0.3f, 0.28f, halfWidth * 2.0f + 0.3f}, Lit(kDressed * 0.8f));
    w.Box(0.0f, kEaves - 0.2f, 0.0f, {halfLength * 2.0f + 0.5f, 0.4f, halfWidth * 2.0f + 0.5f}, Lit(kDressed * 0.85f));
    w.GableRoof(halfLength, halfWidth, kEaves, kEaves + 5.2f, Lit(kSlate), Lit(kBrick * 0.92f), 0.55f);
    for (const float s : {-1.0f, 1.0f}) { // chimneys, one of them short of its pots
        w.Box(s * halfLength * 0.5f, kEaves + 5.2f, 0.4f, {1.5f, 3.4f, 1.0f}, Lit(kBrick * 0.85f));
        w.Box(s * halfLength * 0.5f, kEaves + 6.9f, 0.4f, {1.75f, 0.25f, 1.25f}, Lit(kDressed * 0.7f));
        if (s > 0.0f) for (const float at : {-0.4f, 0.4f}) b.Mesh().AddTaper(Transform(w.P(s * halfLength * 0.5f + at, kEaves + 7.4f, 0.4f), {0.42f, 0.8f, 0.42f}), 10, 0.75f, Lit(kRust * 1.4f));
    }
    const auto window = [&](const Frame& face, float at, float y, float depth) {
        const float r = b.R(0.0f, 1.0f);
        face.Box(at, y, depth + 0.05f, {1.8f, 2.7f, 0.16f}, Lit(kDressed * b.R(0.7f, 0.95f)));
        face.Box(at, y, depth + 0.1f, {1.36f, 2.3f, 0.12f}, r < 0.13f ? Steady(kPale * 0.6f) : Lit(kDark));
        face.Box(at, y - 1.42f, depth + 0.16f, {2.1f, 0.18f, 0.45f}, Lit(kDressed * 0.75f));
        face.Box(at, y, depth + 0.17f, {0.07f, 2.3f, 0.06f}, Lit(kDressed * 0.5f));
        for (const float up : {-0.4f, 0.4f}) face.Box(at, y + up, depth + 0.17f, {1.36f, 0.06f, 0.06f}, Lit(kDressed * 0.5f));
        if (r > 0.62f) {
            for (int k = 0; k < 3; ++k) {
                if (!b.Chance(0.25f)) face.Box(at, y - 0.8f + 0.8f * static_cast<float>(k), depth + 0.26f, {2.0f, 0.28f, 0.07f}, b.WoodColor(0.3f), 0.0f, 0.0f, b.R(-0.2f, 0.2f));
            }
        }
    };
    const Frame back(b, w.P(0.0f, 0.0f, 0.0f), w.yaw + kPi), left(b, w.P(0.0f, 0.0f, 0.0f), w.yaw - kPi * 0.5f), right(b, w.P(0.0f, 0.0f, 0.0f), w.yaw + kPi * 0.5f);
    for (const float y : {2.5f, 6.45f}) {
        for (float at = -halfLength + 2.2f; at < halfLength - 1.0f; at += 3.5f) {
            window(w, at, y, halfWidth);
            window(back, at, y, halfWidth);
        }
        for (const float at : {-3.2f, 0.0f, 3.2f}) {
            window(left, at, y, halfLength);
            window(right, at, y, halfLength);
        }
    }
    // Ivy, dead on the wall it climbed.
    for (int i = 0; i < 60; ++i) {
        const float up = b.R(0.2f, 1.0f), at = halfLength * 0.55f + b.R(-1.0f, 1.0f) * (3.6f - 2.4f * up);
        w.Box(at, up * up * 8.0f, -halfWidth - 0.1f, {b.R(0.3f, 0.8f), b.R(0.3f, 0.8f), 0.12f}, Lit(glm::vec3(0.05f, 0.055f, 0.03f) * b.R(0.7f, 1.4f)), 0.0f, 0.0f, b.R(0.0f, 1.5f));
    }
}

// The tower over the doors: the way in passes under it, the clock on its front stopped at ten to three.
void ClockTower(const Frame& f)
{
    PropBuilder& b = f.b;
    constexpr float kHalf = 4.6f, z0 = D - 0.5f, z1 = D + 5.5f, kHigh = 19.5f, zm = (z0 + z1) * 0.5f, deep = z1 - z0;
    for (const float s : {-1.0f, 1.0f}) {
        const float x = s * (kDoor + kHalf) * 0.5f, w = kHalf - kDoor;
        f.Solid(x, 2.3f, zm, {w, 5.8f, deep}, Brick(b));
        f.Box(x, 0.2f, zm, {w + 0.3f, 1.4f, deep + 0.4f}, Lit(kDressed * 0.6f));
        for (float y = 0.9f; y < kHigh - 0.4f; y += 1.1f) { // quoins at the corners
            for (const float z : {z0 + 0.3f, z1 - 0.3f}) f.Box(s * (kHalf - 0.25f), y, z, {0.62f, 0.6f, 0.75f}, Lit(kDressed * b.R(0.7f, 0.95f)));
        }
        f.Box(s * (kDoor + 0.1f), 2.4f, z1, {0.55f, 4.8f, 0.4f}, Lit(kDressed * 0.95f));
        // The doors, hanging open on what's left of their hinges.
        const glm::vec3 hinge = f.P(s * (kDoor - 0.12f), 0.0f, z0 + 1.6f);
        const Frame leaf(b, hinge, f.yaw + (s > 0.0f ? -1.35f : 1.5f) + (s > 0.0f ? kPi : 0.0f));
        leaf.Box(1.0f, 1.95f, 0.0f, {2.0f, 3.7f, 0.12f}, Lit({0.055f, 0.085f, 0.07f}), 0.0f, 0.0f, s > 0.0f ? 0.05f : 0.0f);
    }
    f.Solid(0.0f, (4.9f + kHigh) * 0.5f, zm, {kHalf * 2.0f, kHigh - 4.9f, deep}, Lit(kBrick * 0.97f));
    for (const float y : {5.3f, 10.2f, 14.0f, kHigh - 0.2f}) f.Box(0.0f, y, zm, {kHalf * 2.0f + 0.5f, 0.35f, deep + 0.5f}, Lit(kDressed * 0.85f));
    // Over the arch, the name nobody can read any more, and the emblem.
    f.Box(0.0f, 6.2f, z1 + 0.08f, {6.6f, 1.0f, 0.16f}, Lit(kDressed * 0.9f));
    for (int i = 0; i < 17; ++i) {
        if (i != 9 && !b.Chance(0.15f)) f.Box(-2.8f + 0.35f * static_cast<float>(i), 6.2f, z1 + 0.18f, {0.2f, b.R(0.36f, 0.5f), 0.03f}, Lit(kDressed * 0.25f));
    }
    Emblem(f, 0.0f, 8.4f, z1 + 0.1f, 1.7f);
    b.ColorLight(f.P(0.0f, 6.5f, z1 + 3.0f), kColdLight * 1.1f, 14.0f);
    for (const float s : {-1.0f, 1.0f}) {
        f.Box(s * 2.7f, 12.0f, z1 + 0.04f, {1.1f, 2.6f, 0.14f}, Lit(kDressed * 0.8f));
        f.Box(s * 2.7f, 12.0f, z1 + 0.09f, {0.75f, 2.2f, 0.12f}, Lit(kDark));
    }
    const glm::vec3 clock = f.P(0.0f, 16.6f, z1 + 0.08f);
    const auto disc = [&](float r, float out, const glm::vec4& c) {
        b.Mesh().AddCylinder(Transform(f.P(0.0f, 16.6f, z1 + out), {r * 2.0f, 0.16f, r * 2.0f}, f.yaw, kPi * 0.5f), 28, c);
    };
    disc(2.05f, 0.05f, Lit(kDressed));
    disc(1.75f, 0.12f, Steady({0.38f, 0.72f, 0.6f}));
    const Frame dial(b, clock, f.yaw);
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
        dial.Box(std::sin(a) * 1.45f, std::cos(a) * 1.45f, 0.16f, {0.1f, 0.34f, 0.05f}, Lit(kDark), 0.0f, 0.0f, -a);
    }
    for (const auto& [turn, reach] : {std::array{2.0f * kPi * 50.0f / 60.0f, 1.3f}, std::array{2.0f * kPi * 2.83f / 12.0f, 0.85f}}) {
        dial.Box(std::sin(turn) * reach * 0.45f, std::cos(turn) * reach * 0.45f, 0.2f, {0.11f, reach, 0.05f}, Lit(kDark), 0.0f, 0.0f, -turn);
    }
    // An open bell stage under a steep slate cap, leaning now.
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) f.Box(sx * (kHalf - 1.0f), kHigh + 1.5f, zm + sz * (deep * 0.5f - 0.6f), {0.7f, 3.0f, 0.7f}, Lit(kDressed * 0.75f));
    }
    b.Mesh().AddTaper(Transform(f.P(0.0f, kHigh + 1.7f, zm), {1.7f, 1.5f, 1.7f}), 16, 0.5f, Lit({0.13f, 0.15f, 0.1f}));
    b.Beam(f.P(-kHalf + 1.0f, kHigh + 2.6f, zm), f.P(kHalf - 1.0f, kHigh + 2.6f, zm), 0.25f, b.WoodColor(0.3f));
    parts::PyramidRoof(b, f.P(0.0f, kHigh + 3.0f, zm), 4.2f, 4.2f, 8.5f, Lit(kSlate));
}

template <std::size_t N, typename F>
void Along(const glm::vec2 (&points)[N], float first, float step, const F& place)
{
    float next = first;
    int index = 0;
    for (std::size_t i = 0; i + 1 < N; ++i) {
        const float len = glm::distance(points[i], points[i + 1]);
        const glm::vec2 dir = (points[i + 1] - points[i]) / len;
        for (; next < len; next += step) place(points[i] + dir * next, dir, index++);
        next -= len;
    }
}

bool InGrounds(glm::vec2 p, float margin) // of the hospital: inside the railings
{
    const float x = std::abs(p.x - kHospital.x), z = kHospital.y - p.y;
    return x < kFenceX + margin && z > kFenceBack - margin && z < kFenceFront + margin;
}

void Lane(PropBuilder& b)
{
    // The board at the turn: the emblem, and an arrow under it.
    {
        const glm::vec3 g = At(kPhysiciansTurn + glm::vec2(9.5f, 3.6f));
        const Frame f(b, g, kPi + 0.35f); // read by whoever comes along the road from the city
        for (const float x : {-0.85f, 0.85f}) b.Beam(f.P(x, -0.4f, 0.0f), f.P(x * 1.05f, 2.7f, 0.0f), 0.16f, b.WoodColor(0.3f));
        f.Box(0.0f, 1.9f, 0.1f, {2.1f, 1.4f, 0.1f}, Lit(kDressed * 0.75f), 0.0f, 0.0f, 0.06f);
        Emblem(f, 0.0f, 2.1f, 0.18f, 0.6f);
        f.Box(0.0f, 1.4f, 0.17f, {1.0f, 0.1f, 0.04f}, Lit(kDark), 0.0f, 0.0f, 0.06f);
        b.Collision().AddBox(f.P(0.0f, 1.2f, 0.0f), {2.1f, 2.8f, 0.3f}, f.yaw);
    }
    Along(kHospitalLane, 20.0f, 25.0f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        if (InGrounds(p, 4.0f)) return;
        const glm::vec2 out = glm::vec2(-dir.y, dir.x) * (i % 2 == 0 ? 1.0f : -1.0f);
        PaleLamp(b, At(p + out * 3.7f), std::atan2(-out.x, -out.y), i % 3 != 1);
    });
    // A sickroom's worth of things left along the verge by people who were in a hurry to go.
    Bed(b, At({1791.5f, 109.0f}), 2.1f, 2);
    WheeledChair(b, At({1804.6f, 135.0f}), 0.9f);
    b.Cart(At({1818.5f, 143.0f}), 0.5f, 0.2f, true);
    // Standing water and reeds either side.
    for (const glm::vec3 pool : {glm::vec3(1832.0f, 118.0f, 7.0f), glm::vec3(1772.0f, 146.0f, 8.0f), glm::vec3(1834.0f, 160.0f, 6.0f), glm::vec3(1774.0f, 172.0f, 5.0f)}) {
        const glm::vec2 c(pool.x, pool.y);
        float low = 1e9f;
        for (int i = 0; i < 12; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
            low = std::min(low, tutorial::TerrainHeight(c.x + std::cos(a) * pool.z * 0.6f, c.y + std::sin(a) * pool.z * 0.6f));
        }
        const float level = std::max(low, tutorial::TerrainHeight(c.x, c.y)) + 0.12f;
        b.Mesh().AddDisc({c.x, level, c.y}, pool.z, 26, StillWater({0.022f, 0.03f, 0.02f}));
        for (int i = 0; i < 70; ++i) {
            const float a = b.R(0.0f, 2.0f * kPi), r = pool.z * b.R(0.75f, 1.12f), h = b.R(0.9f, 1.9f);
            const glm::vec3 foot = At(c + glm::vec2(std::cos(a), std::sin(a)) * r, -0.1f);
            const glm::vec3 tip = foot + glm::vec3(b.R(-0.25f, 0.25f), h, b.R(-0.25f, 0.25f));
            b.Beam(foot, tip, 0.045f, Lit(glm::vec3(0.12f, 0.125f, 0.055f) * b.R(0.7f, 1.2f)));
            if (i % 3 == 0) b.Mesh().AddCylinder(Transform(tip, {0.1f, 0.34f, 0.1f}), 6, Lit({0.09f, 0.05f, 0.025f}));
        }
    }
}

void Grounds(const Frame& f)
{
    PropBuilder& b = f.b;
    constexpr float kGate = 3.2f; // half the gateway
    Railings(f, {-kFenceX, kFenceFront}, {-kGate - 0.5f, kFenceFront}, 0.12f);
    Railings(f, {kGate + 0.5f, kFenceFront}, {kFenceX, kFenceFront}, 0.12f);
    Railings(f, {-kFenceX, kFenceBack}, {-kFenceX, kFenceFront}, 0.2f);
    Railings(f, {kFenceX, kFenceBack}, {kFenceX, kFenceFront}, 0.2f);
    Railings(f, {-kFenceX, kFenceBack}, {kFenceX, kFenceBack}, 0.25f);
    // The gate: tall piers with an iron arch over them, one leaf swung in, the other flat in the weeds.
    const glm::vec4 iron = Lit(glm::mix(kIron, kRust, 0.25f));
    for (const float s : {-1.0f, 1.0f}) {
        f.Solid(s * (kGate + 0.5f), 1.9f, kFenceFront, {1.2f, 4.6f, 1.2f}, Lit(kBrick * 0.95f));
        f.Box(s * (kGate + 0.5f), 4.3f, kFenceFront, {1.5f, 0.26f, 1.5f}, Lit(kDressed * 0.85f));
        f.Box(s * (kGate + 0.5f), 4.75f, kFenceFront, {0.42f, 0.66f, 0.42f}, Glow(kPale * (s > 0.0f ? 1.0f : 0.5f)));
        b.Mesh().AddCone(Transform(f.P(s * (kGate + 0.5f), 5.3f, kFenceFront), {0.8f, 0.45f, 0.8f}, kPi * 0.25f), 4, iron);
    }
    b.ColorLight(f.P(0.0f, 4.4f, kFenceFront), kColdLight * 1.4f, 15.0f);
    for (int i = 0; i < 12; ++i) {
        const auto arch = [&](int k, float r) {
            const float a = kPi * static_cast<float>(k) / 12.0f;
            return f.P(std::cos(a) * (kGate + 0.1f), 4.4f + std::sin(a) * r, kFenceFront);
        };
        b.Beam(arch(i, 1.3f), arch(i + 1, 1.3f), 0.09f, iron);
        b.Beam(arch(i, 2.0f), arch(i + 1, 2.0f), 0.09f, iron);
        b.Beam(arch(i, 1.3f), arch(i, 2.0f), 0.05f, iron);
    }
    Emblem(f, 0.0f, 6.0f, kFenceFront + 0.05f, 1.0f);
    const auto leaf = [&](const glm::mat4& L) {
        const auto P = [&](float x, float y) { return glm::vec3(L * glm::vec4(x, y, 0.0f, 1.0f)); };
        for (const float y : {0.3f, 1.7f, 3.1f}) b.Beam(P(0.0f, y), P(2.9f, y), 0.08f, iron);
        for (float x = 0.0f; x < 3.0f; x += 0.29f) b.Beam(P(x, 0.1f), P(x, 3.2f + 0.5f * x / 2.9f), 0.05f, iron);
    };
    leaf(f.L * glm::translate(glm::mat4(1.0f), {-kGate + 0.1f, 0.0f, kFenceFront}) * glm::rotate(glm::mat4(1.0f), 1.35f, glm::vec3(0, 1, 0)));
    leaf(f.L * glm::translate(glm::mat4(1.0f), {4.6f, 0.1f, kFenceFront - 5.0f}) * glm::rotate(glm::mat4(1.0f), 0.5f, glm::vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), kPi * 0.48f, glm::vec3(1, 0, 0)));

    // The forecourt: two stone sisters by the way in, a basin of green water, a wagon that never left.
    for (const float s : {-1.0f, 1.0f}) b.Statue(f.P(s * 6.2f, 0.0f, 30.0f), f.yaw - s * kPi * 0.5f, 2.8f);
    {
        const glm::vec3 g = f.P(14.5f, 0.0f, 29.0f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.3f, 0.0f), {6.0f, 0.9f, 6.0f}), 20, Lit(kDressed * 0.6f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.75f, 0.0f), {6.3f, 0.16f, 6.3f}), 20, Lit(kDressed * 0.8f));
        b.Mesh().AddDisc(g + glm::vec3(0.0f, 0.86f, 0.0f), 2.7f, 22, StillWater({0.03f, 0.055f, 0.022f}));
        b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, 1.3f, 0.0f), {0.9f, 1.8f, 0.9f}), 10, 0.6f, Lit(kDressed * 0.7f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 2.2f, 0.0f), {2.0f, 0.22f, 2.0f}, 0.0f, 0.12f), 14, Lit(kDressed * 0.75f));
        b.Collision().AddCylinder({g.x, g.z}, 3.1f, g.y - 0.5f, g.y + 1.0f);
    }
    b.Cart(f.P(-14.0f, 0.0f, 28.5f), 0.5f, 0.25f, false);
    Bed(b, f.P(-9.6f, 0.0f, 23.5f), 0.7f, 1);
    WheeledChair(b, f.P(8.4f, 0.0f, 20.5f), f.yaw + 0.5f);
    for (const float s : {-1.0f, 1.0f}) PaleLamp(b, f.P(s * 4.6f, 0.0f, 24.0f), f.yaw, s > 0.0f);

    // The burial plot down one side: too many, too close, and the last of them never filled in.
    for (int row = 0; row < 11; ++row) {
        for (int k = 0; k < 2; ++k) {
            if (b.Chance(0.1f)) continue;
            b.Gravestone(f.P(39.6f + 3.4f * static_cast<float>(k) + b.R(-0.2f, 0.2f), 0.0f, -21.0f + 3.6f * static_cast<float>(row)), f.yaw + b.R(-0.14f, 0.14f));
        }
    }
    for (const float z : {21.5f, 26.5f}) {
        f.Box(41.5f, 0.03f, z, {1.5f, 0.05f, 2.6f}, Lit(kDark));
        for (int i = 0; i < 9; ++i) b.Mesh().AddSmoothSphere(Transform(f.P(43.4f + b.R(-0.5f, 0.5f), 0.05f, z + b.R(-1.1f, 1.1f)), glm::vec3(b.R(0.7f, 1.2f), b.R(0.4f, 0.8f), b.R(0.7f, 1.2f))), 6, 9, Lit(glm::vec3(0.06f, 0.045f, 0.03f) * b.R(0.8f, 1.2f)));
    }
    b.Beam(f.P(43.0f, 0.2f, 24.0f), f.P(43.3f, 1.7f, 24.0f), 0.06f, b.WoodColor(0.1f)); // the spade
    f.Box(43.3f, 0.25f, 24.0f, {0.28f, 0.5f, 0.05f}, iron);

    // Dead trees and weeds about the grounds.
    for (const glm::vec2 p : {glm::vec2(-42.0f, 33.0f), {-28.0f, 34.0f}, {30.0f, 33.5f}, {-42.5f, 8.0f}, {-41.5f, -16.0f}, {-20.0f, -19.0f}, {12.0f, -20.0f}, {33.0f, -19.0f}}) b.DeadTree(f.P(p.x, 0.0f, p.y));
    for (int i = 0; i < 420; ++i) {
        const glm::vec2 p(b.R(-46.0f, 46.0f), b.R(-24.0f, 39.0f));
        if (std::abs(p.x) < 38.0f && p.y > -12.5f && p.y < (std::abs(p.x) > 22.0f ? 26.5f : 17.5f)) continue; // the building
        if (std::abs(p.x) < 3.0f && p.y > 0.0f) continue;
        if (i % 9 == 0 && (std::abs(p.x) > 20.0f || p.y < 0.0f) && p.x < 37.0f) b.Bush(f.P(p.x, 0.0f, p.y), b.R(0.5f, 1.0f));
        else b.GrassTuft(f.P(p.x, 0.0f, p.y));
    }
}

void Ward(const Frame& f)
{
    PropBuilder& b = f.b;
    // The walls stand whole at the ends, under what's left of the roof, and are broken down between.
    const auto ragged = [](float x, float low) {
        const float d = std::abs(x);
        return d > 12.5f ? kTall : glm::mix(low, kTall - 0.8f, glm::smoothstep(4.0f, 12.5f, d)) + 0.7f * std::sin(x * 1.9f);
    };
    const auto whole = [](float) { return kTall; };
    WardWall(f, {-W, D}, {W, D}, {0.0f, 1.0f}, [&](float t) { return ragged(t - W - 1.5f, 7.2f); }, true);
    WardWall(f, {W, -D}, {-W, -D}, {0.0f, -1.0f}, [&](float t) { return ragged(W - t + 3.0f, 5.9f); }, false);
    WardWall(f, {W, D}, {W, -D}, {1.0f, 0.0f}, whole, false);
    WardWall(f, {-W, -D}, {-W, D}, {-1.0f, 0.0f}, whole, false);

    // The roof: whole over either end, bare and broken rafters between, the rest of it on the floor below.
    const glm::vec4 beam = b.WoodColor(0.35f);
    for (const float s : {-1.0f, 1.0f}) {
        const Frame end(b, f.P(s * (W - 4.2f), 0.0f, 0.0f), f.yaw);
        end.GableRoof(4.6f, D, kTall, kRidge, Lit(kSlate), Lit(kBrick * 0.7f), 0.5f);
        for (const float x : {-4.0f, 0.0f, 4.0f}) b.Beam(end.P(x, kTall, -D), end.P(x, kTall, D), 0.32f, beam);
    }
    for (int i = 0; i < 10; ++i) {
        const float x = -11.7f + 2.6f * static_cast<float>(i);
        for (const float s : {-1.0f, 1.0f}) {
            const float reach = std::abs(x) > 9.0f ? 1.0f : b.R(0.12f, 0.75f);
            const float foot = s > 0.0f ? ragged(x - 1.5f, 7.2f) : ragged(x + 3.0f, 5.9f);
            if (foot < kTall - 1.3f && reach < 1.0f) continue; // its wall has gone from under it
            const glm::vec3 low = f.P(x, kTall, s * D), high = f.P(x, kRidge - 0.2f, 0.0f);
            b.Beam(low, glm::mix(low, high, reach), 0.24f, b.WoodColor(b.R(0.2f, 0.6f)));
        }
    }
    for (const float s : {-1.0f, 1.0f}) b.Beam(f.P(s * 13.5f, kRidge - 0.2f, 0.0f), f.P(s * b.R(5.5f, 9.0f), kRidge - 0.7f, 0.0f), 0.3f, beam);
    // A strip of the upper floor still clinging to the back wall, a bed at its very edge; the ends' boards hold too.
    for (float x = -21.6f; x < -5.0f; x += 0.62f) f.Box(x, 4.75f, -D + 0.5f + 1.5f, {0.56f, 0.12f, b.R(2.4f, 3.6f)}, b.WoodColor(b.R(0.1f, 0.5f)));
    for (float x = -20.0f; x < -5.0f; x += 3.45f) b.Beam(f.P(x, 4.6f, -D + 0.4f), f.P(x, 4.55f, -D + 3.6f), 0.26f, beam);
    {
        const glm::mat4 L = f.L * glm::translate(glm::mat4(1.0f), {-9.4f, 4.86f, -D + 2.2f}) * glm::rotate(glm::mat4(1.0f), 0.12f, glm::vec3(1, 0, 0));
        b.Mesh().AddBox(L * Transform({0.0f, 0.5f, 0.0f}, {0.9f, 0.2f, 1.9f}), Lit(kLinen * 0.6f));
        for (const float z : {-1.0f, 1.0f}) {
            for (float x = -0.45f; x < 0.5f; x += 0.3f) b.Mesh().AddBox(L * Transform({x, 0.55f, z}, {0.05f, 1.1f, 0.05f}), Lit(kRust));
            b.Mesh().AddBox(L * Transform({0.0f, 1.1f, z}, {0.96f, 0.06f, 0.06f}), Lit(kRust));
        }
    }

    // The floor: black and green tiles, cracked and lifted, bare where they've gone; rain standing where it's worn.
    f.Box(0.0f, -0.08f, 0.0f, {W * 2.0f, 0.2f, D * 2.0f}, Lit({0.07f, 0.068f, 0.06f}));
    f.Box(0.0f, -0.08f, D + 2.5f, {kDoor * 2.0f, 0.2f, 6.0f}, Lit({0.12f, 0.12f, 0.105f}));
    for (int i = 0; i < 29; ++i) {
        for (int k = 0; k < 13; ++k) {
            if (b.Chance(0.16f)) continue;
            const float x = -21.0f + 1.5f * static_cast<float>(i), z = -9.0f + 1.5f * static_cast<float>(k);
            const glm::vec3 c = (i + k) % 2 == 0 ? glm::vec3(0.225f, 0.245f, 0.2f) : glm::vec3(0.055f, 0.075f, 0.062f);
            f.Box(x, 0.035f, z, {1.46f, 0.04f, 1.46f}, Lit(c * b.R(0.7f, 1.12f)), b.R(-0.015f, 0.015f));
        }
    }
    for (const glm::vec3 p : {glm::vec3(3.5f, -2.0f, 1.9f), {-7.5f, 3.0f, 1.5f}, {8.5f, 4.2f, 1.2f}}) b.Mesh().AddDisc(f.P(p.x, 0.07f, p.y), p.z, 20, StillWater({0.03f, 0.04f, 0.035f}));

    // The beds, in their two rows, heads to the wall, curtains between them.
    for (int i = 0; i < 12; ++i) {
        const float x = -19.0f + 3.45f * static_cast<float>(i);
        for (const float s : {-1.0f, 1.0f}) {
            if (std::abs(x) < (s > 0.0f ? 4.4f : 3.8f) || std::abs(x) > 20.0f) continue;
            const float r = b.R(0.0f, 1.0f);
            const float yaw = f.yaw + (s > 0.0f ? kPi : 0.0f) + b.R(-0.07f, 0.07f);
            if (r < 0.9f) Bed(b, f.P(x, 0.06f, s * 8.7f), yaw, r < 0.45f ? 0 : r < 0.78f ? 1 : 2);
            if (b.Chance(0.6f)) Curtain(b, f.P(x + 1.72f, 0.06f, s * 9.8f), yaw, 2.3f);
        }
    }
    Theatre(f, 0.0f, -8.4f);
    Cabinet(b, f.P(-21.6f, 0.06f, 3.4f), f.yaw + kPi * 0.5f);
    Cabinet(b, f.P(-21.6f, 0.06f, -3.0f), f.yaw + kPi * 0.5f);
    Cabinet(b, f.P(21.6f, 0.06f, 1.2f), f.yaw - kPi * 0.5f);
    WheeledChair(b, f.P(20.6f, 0.06f, -3.6f), f.yaw - 1.9f);
    WheeledChair(b, f.P(-20.4f, 0.06f, 0.4f), f.yaw + 1.2f);
    // Fallen timbers and slates, kept to the foot of the walls.
    for (const glm::vec2 p : {glm::vec2(-3.4f, -9.0f), {4.4f, -9.2f}, {-3.9f, 8.9f}, {4.2f, 9.0f}}) b.RubblePile(f.P(p.x, 0.0f, p.y), 1.0f, 7, 0.15f);
    b.Beam(f.P(5.2f, 0.2f, -7.6f), f.P(3.2f, 5.6f, -10.2f), 0.28f, beam);
    b.Beam(f.P(-3.0f, 0.2f, 7.8f), f.P(-6.2f, 6.6f, 10.2f), 0.26f, beam);
    for (int i = 0; i < 26; ++i) {
        const float side = b.Chance(0.5f) ? 1.0f : -1.0f;
        f.Box(b.R(-11.0f, 11.0f), 0.09f, side * b.R(6.8f, 9.6f), {0.5f, 0.05f, 0.34f}, Lit(kSlate * b.R(0.8f, 1.3f)), b.R(0.0f, 3.0f), b.R(-0.15f, 0.15f), b.R(-0.15f, 0.15f));
    }
    for (const float s : {-1.0f, 1.0f}) {
        b.ColorLight(f.P(s * 15.5f, 3.2f, 0.0f), kColdLight * 1.25f, 15.0f);
        b.Beam(f.P(s * 15.5f, kTall, 0.0f), f.P(s * 15.5f, 4.3f, 0.0f), 0.04f, Lit(kIron)); // lamps on long chains
        b.Mesh().AddTaper(Transform(f.P(s * 15.5f, 4.2f, 0.0f), {0.95f, 0.35f, 0.95f}), 14, 0.3f, Lit(kIron * 1.3f));
        b.Mesh().AddSmoothSphere(Transform(f.P(s * 15.5f, 4.0f, 0.0f), glm::vec3(0.36f)), 8, 12, Glow(kPale));
    }
}

// What grows out on the marsh beyond the railings.
void Marsh(PropBuilder& b)
{
    const auto spot = [&](glm::vec2& p) {
        p = {b.R(1690.0f, 1925.0f), b.R(80.0f, 335.0f)};
        return CoastDistance(p.x, p.y) > 7.0f && MoorCoastDistance(p.x, p.y) < 6.0f && HospitalLaneDistance(p.x, p.y) > 5.5f && !InGrounds(p, 3.0f);
    };
    glm::vec2 p;
    for (int i = 0; i < 620; ++i) {
        if (!spot(p) || glm::distance(p, {1791.5f, 109.0f}) < 3.0f) continue;
        const float r = b.R(0.0f, 1.0f);
        if (r < 0.1f) b.DeadTree(At(p, -0.1f));
        else if (r < 0.17f) b.PineTree(At(p), b.R(4.5f, 8.5f));
        else if (r < 0.45f) b.Bush(At(p), b.R(0.5f, 1.2f));
        else if (r < 0.62f) {
            const float size = b.R(0.4f, 1.6f);
            b.Rock(At(p, size * 0.1f), size, 0.25f, size > 1.3f);
        }
    }
    for (int i = 0; i < 3200; ++i) {
        if (spot(p)) b.GrassTuft(At(p));
    }
}

} // namespace

bool Clears(glm::vec2 p, float margin)
{
    return p.x > 1600.0f && p.y > 40.0f && (HospitalLaneDistance(p.x, p.y) < 3.2f + margin || InGrounds(p, margin));
}

void Hospital(PropBuilder& b)
{
    Lane(b);
    const Frame f(b, {kHospital.x, kHospitalLevel, kHospital.y}, kPi); // its front, +Z, looks south down the lane
    Ward(f);
    ClockTower(f);
    for (const float s : {-1.0f, 1.0f}) Wing(f, s * 30.3f, 7.0f, 7.0f, 18.0f);
    Grounds(f);
    Marsh(b);
}

} // namespace mv::greymarsh
