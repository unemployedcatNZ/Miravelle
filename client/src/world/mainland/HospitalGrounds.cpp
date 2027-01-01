#include "world/mainland/Hospital.h"

#include "world/mainland/HospitalParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

// The lane to the hospital, its railings and grounds, and the marsh.
namespace mv::greymarsh {

using namespace mainland;

namespace {

using parts::Glow;
constexpr float kFenceX = 47.0f, kFenceBack = -25.0f, kFenceFront = 40.0f;
glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }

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

} // namespace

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

void Marsh(PropBuilder& b)
{
    const auto spot = [&](glm::vec2& p) {
        p = {b.R(1690.0f, 1925.0f), b.R(80.0f, 335.0f)};
        return HeadlandCoastDistance(p.x, p.y) > 7.0f && MoorCoastDistance(p.x, p.y) < 6.0f && HospitalLaneDistance(p.x, p.y) > 5.5f && !InGrounds(p, 3.0f);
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

bool Clears(glm::vec2 p, float margin)
{
    return p.x > 1600.0f && p.y > 40.0f && (HospitalLaneDistance(p.x, p.y) < 3.2f + margin || InGrounds(p, margin));
}

} // namespace mv::greymarsh
