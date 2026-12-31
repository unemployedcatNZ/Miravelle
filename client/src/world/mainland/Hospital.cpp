#include "world/mainland/Hospital.h"

#include "world/mainland/HospitalParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <array>
#include <cmath>

// Greymarsh Hospital: its wings, clock tower and ward.
namespace mv::greymarsh {

using namespace mainland;

namespace {

using parts::Glow;
const glm::vec3 kSlate{0.075f, 0.085f, 0.095f};
const glm::vec3 kPlaster{0.27f, 0.34f, 0.29f};  // and the ward's old green paint

// The hospital's own measurements, in its frame: x across the front, +z out of the doors.
constexpr float W = kHospitalWard.x + 0.5f, D = kHospitalWard.y + 0.5f; // the middles of the ward's walls
constexpr float kThick = 1.0f, kTall = 9.6f, kRidge = 15.4f;
constexpr float kDoor = 2.3f; // half the doorway's width
glm::vec4 Brick(PropBuilder& b) { return Lit(kBrick * b.R(0.86f, 1.12f)); }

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

} // namespace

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
