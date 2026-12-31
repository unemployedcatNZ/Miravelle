#include "world/mainland/LastsongParts.h"

#include <array>
#include <cmath>

// The Lastsong Theatre: the tiers of seats, the stairs between them, the paved floor, and the arch at the top.
namespace mv::lastsong {

namespace {

constexpr float kEnds = 1.72f; // how far round the seats go, each way from the stairs (radians)

// The stairs up through the seats: where round they are, and half how wide.
struct Stair {
    float angle, half;
};
constexpr std::array<Stair, 3> kStairs{{{0.0f, 2.1f}, {-0.93f, 0.85f}, {0.93f, 0.85f}}};

glm::vec3 Round(const Frame& f, float angle, float r, float up) { return f.P(std::sin(angle) * r, up, std::cos(angle) * r); }

void Tiers(const Frame& f)
{
    PropBuilder& b = f.b;
    for (int i = 0; i < kTiers; ++i) {
        const float r0 = kSeatsFrom + kTierDeep * static_cast<float>(i), mid = r0 + kTierDeep * 0.5f, top = kTierHigh * static_cast<float>(i + 1);
        // Runs of seats between one stair and the next.
        std::array<glm::vec2, 4> runs;
        const auto gap = [&](int s) { return std::asin(kStairs[static_cast<std::size_t>(s)].half / r0); };
        runs[0] = {-kEnds, -0.93f - gap(1)};
        runs[1] = {-0.93f + gap(1), -gap(0)};
        runs[2] = {gap(0), 0.93f - gap(2)};
        runs[3] = {0.93f + gap(2), kEnds};
        for (const glm::vec2 run : runs) {
            const int n = std::max(1, static_cast<int>(std::round((run.y - run.x) * mid / 1.9f)));
            const float step = (run.y - run.x) / static_cast<float>(n);
            for (int k = 0; k < n; ++k) {
                const float a = run.x + step * (static_cast<float>(k) + 0.5f), wide = 2.0f * (r0 + kTierDeep) * std::tan(step * 0.5f);
                const float shade = b.R(0.80f, 1.08f), yaw = f.yaw + a;
                b.Mesh().AddBox(Transform(Round(f, a, mid, top - 0.55f), {wide, 0.94f, kTierDeep + 0.02f}, yaw), Lit(kStone * shade * 0.68f));
                b.Collision().AddBox(Round(f, a, mid, top - 0.5f), {wide, 1.0f, kTierDeep}, yaw);
                // The seat itself: a slab proud of the step, worn, cracked across or gone at one end.
                const float gone = b.Chance(0.13f) ? b.R(0.25f, 0.7f) : 0.0f, side = b.Chance(0.5f) ? 1.0f : -1.0f, slab = wide * (1.0f - gone) - 0.03f;
                const glm::vec3 along(std::cos(yaw), 0.0f, -std::sin(yaw));
                b.Mesh().AddBox(Transform(Round(f, a, mid - 0.06f, top - 0.055f) + along * (side * wide * gone * 0.5f), {slab, 0.13f, kTierDeep + 0.1f}, yaw), Lit(kTrim * shade * b.R(0.93f, 1.03f)));
                if (gone > 0.0f && b.Chance(0.6f)) Rubble(b, Round(f, a, mid, top - 0.05f) - along * (side * wide * 0.35f), 0.35f, 3);
                if (b.Chance(0.07f)) b.GrassTuft(Round(f, a, mid + kTierDeep * 0.42f, top));
                // What the last audience left: cushions, and here and there a programme.
                if (b.Chance(0.05f)) {
                    const std::array<glm::vec3, 4> cloth{kWine, kTeal, kPlum, kOchre};
                    b.Mesh().AddSmoothSphere(Transform(Round(f, a, mid - 0.1f, top + 0.08f), {0.56f, 0.2f, 0.52f}, yaw + b.R(-0.4f, 0.4f)), 6, 12, Lit(cloth[static_cast<std::size_t>(b.R(0.0f, 3.99f))] * 1.2f));
                } else if (b.Chance(0.05f)) {
                    b.Mesh().AddBox(Transform(Round(f, a, mid + b.R(-0.3f, 0.3f), top + 0.02f), {0.24f, 0.012f, 0.34f}, b.R(0.0f, kPi)), Lit({0.6f, 0.56f, 0.46f}));
                }
            }
        }
        // Stepped walls close off the two ends.
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec3 p = Round(f, s * (kEnds + 0.35f / mid), mid, top - 0.55f);
            b.Mesh().AddBox(Transform(p, {0.75f, 1.75f, kTierDeep + 0.02f}, f.yaw + s * kEnds), Lit(kStone * b.R(0.86f, 1.0f)));
            b.Mesh().AddBox(Transform(p + glm::vec3(0, 0.92f, 0), {0.92f, 0.14f, kTierDeep + 0.06f}, f.yaw + s * kEnds), Lit(kTrim * 0.95f));
            b.Collision().AddBox(p, {0.75f, 1.9f, kTierDeep}, f.yaw + s * kEnds);
        }
    }
    // The stairs: two steps to every tier.
    for (const Stair& stair : kStairs) {
        for (int j = 0; j < kTiers * 2; ++j) {
            const float r = kSeatsFrom + kTierDeep * 0.5f * (static_cast<float>(j) + 0.5f), top = kTierHigh * 0.5f * static_cast<float>(j + 1);
            const float wide = stair.half * 2.0f + 0.06f;
            b.Mesh().AddBox(Transform(Round(f, stair.angle, r, top - 0.5f), {wide, 1.0f, kTierDeep * 0.5f + 0.02f}, f.yaw + stair.angle), Lit(kTrim * b.R(0.76f, 0.95f)));
            b.Collision().AddBox(Round(f, stair.angle, r, top - 0.5f), {wide, 1.0f, kTierDeep * 0.5f}, f.yaw + stair.angle);
        }
    }
    // Lamp posts down the great stair, their glass still lit.
    for (const float r : {17.0f, 25.0f, 33.0f}) {
        for (const float s : {-1.0f, 1.0f}) {
            const int tier = static_cast<int>((r - kSeatsFrom) / kTierDeep);
            const glm::vec3 g = f.P(s * 2.55f, kTierHigh * static_cast<float>(tier + 1), r);
            const bool lit = !(r > 20.0f && r < 30.0f && s > 0.0f);
            b.Mesh().AddTaper(Transform(g + glm::vec3(0, 0.2f, 0), {0.42f, 0.4f, 0.42f}), 10, 0.6f, Lit(kIron * 1.5f));
            b.Mesh().AddCylinder(Transform(g + glm::vec3(0, 1.2f, 0), {0.09f, 2.2f, 0.09f}), 8, Lit(kIron * 1.5f));
            b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0, 2.45f, 0), glm::vec3(0.42f)), 8, 14, lit ? Glow((r < 20.0f ? kRose : kGold) * 0.75f) : Lit({0.1f, 0.1f, 0.12f}));
            b.Mesh().AddCone(Transform(g + glm::vec3(0, 2.74f, 0), {0.34f, 0.24f, 0.34f}), 10, Lit(kBrass));
            b.Collision().AddCylinder({g.x, g.z}, 0.2f, g.y - 0.2f, g.y + 2.6f);
            if (lit) b.ColorLight(g + glm::vec3(0, 2.5f, 0), (r < 20.0f ? kRose : kGold) * 0.65f, 11.0f);
        }
    }
}

// The round floor: rings of paving, with a stave of five brass lines let into it and the last bars of the song along it.
void Floor(const Frame& f)
{
    PropBuilder& b = f.b;
    b.Mesh().AddDisc(f.P(0, 0.03f, 0), 16.2f, 48, Lit(kStone * 0.42f));
    for (int ring = 0; ring < 11; ++ring) {
        const float r = 0.7f + 1.4f * (static_cast<float>(ring) + 0.5f);
        const int n = std::max(8, static_cast<int>(r * 2.0f * kPi / (ring < 3 ? 0.95f : 1.75f)));
        for (int k = 0; k < n; ++k) {
            if (b.Chance(0.035f)) continue;
            const float a = 2.0f * kPi * (static_cast<float>(k) + 0.5f * static_cast<float>(ring % 2)) / static_cast<float>(n);
            const glm::vec3 tone = ring % 4 == 3 ? glm::vec3(0.23f, 0.155f, 0.17f) : kStone;
            b.Mesh().AddBox(Transform(Round(f, a, r, 0.0f), {2.0f * kPi * r / static_cast<float>(n) - 0.05f, 0.1f + b.R(0.0f, 0.02f), 1.35f}, f.yaw + a, b.R(-0.006f, 0.006f)), Lit(tone * b.R(0.78f, 1.05f)));
        }
    }
    b.Mesh().AddDisc(f.P(0, 0.075f, 0), 0.68f, 24, Lit(kBrass * 1.2f));
    for (int line = 0; line < 5; ++line) {
        const float r = 8.3f + 0.62f * static_cast<float>(line);
        for (int k = 0; k < 64; ++k) {
            if (b.Chance(0.05f)) continue;
            const float a = 2.0f * kPi * static_cast<float>(k) / 64.0f;
            b.Mesh().AddBox(Transform(Round(f, a, r, 0.065f), {2.0f * kPi * r / 64.0f + 0.01f, 0.03f, 0.07f}, f.yaw + a), Lit(kBrass * b.R(0.9f, 1.4f)));
        }
    }
    static constexpr std::array<int, 26> kTune{0, 2, 4, 5, 7, 5, 4, 2, 4, 6, 8, 7, 5, 6, 4, 2, 1, 2, 4, 3, 1, 0, 2, 5, 3, 1};
    for (std::size_t i = 0; i < kTune.size(); ++i) { // unfinished: it stops short of where it began
        const float a = 0.35f + 5.4f * static_cast<float>(i) / static_cast<float>(kTune.size()), r = 8.3f + 0.31f * static_cast<float>(kTune[i]);
        const glm::vec4 c = Glow(glm::mix(kRose, kBlue, static_cast<float>(i) / 25.0f) * 0.62f);
        b.Mesh().AddSmoothSphere(Transform(Round(f, a, r, 0.08f), {0.52f, 0.05f, 0.4f}, f.yaw + a), 5, 12, c);
        b.Mesh().AddBox(Transform(Round(f, a + 0.21f / r, r + 0.75f, 0.085f), {0.06f, 0.02f, 1.5f}, f.yaw + a), c);
    }
}

// The top of the bank: the players' arch over the way in, and a ring of tall poles with strings of pennants between them.
void Rim(const Frame& f)
{
    PropBuilder& b = f.b;
    const float up = 5.4f;
    const Frame arch(b, f.P(0.0f, up, 36.4f), f.yaw);
    constexpr float kHalf = 2.7f, kSpring = 3.9f;
    for (const float s : {-1.0f, 1.0f}) {
        arch.Solid(s * (kHalf + 1.0f), 2.2f, 0.0f, {2.0f, 5.6f, 2.0f}, Lit(kStone * 0.95f));
        arch.Box(s * (kHalf + 1.0f), 0.2f, 0.0f, {2.5f, 1.2f, 2.5f}, Lit(kStone * 0.72f));
        for (float y = 1.0f; y < 4.8f; y += 0.55f) {
            for (const float z : {-1.0f, 1.0f}) arch.Box(s * (kHalf + 1.0f) + b.R(-0.4f, 0.4f), y, z, {b.R(0.7f, 1.2f), 0.48f, 0.1f}, Lit(kStone * b.R(0.82f, 1.12f)));
        }
        arch.Box(s * (kHalf + 1.0f), 5.05f, 0.0f, {2.5f, 0.3f, 2.5f}, Lit(kTrim));
        for (const float z : {-1.45f, 1.45f}) { // slim columns before each pier
            const glm::vec3 g = arch.P(s * (kHalf + 1.0f), 0.0f, z);
            b.Mesh().AddCylinder(Transform(g + glm::vec3(0, 0.4f, 0), {0.72f, 1.2f, 0.72f}), 12, Lit(kTrim * 0.85f));
            b.Mesh().AddTaper(Transform(g + glm::vec3(0, 2.8f, 0), {0.5f, 3.9f, 0.5f}), 14, 0.86f, Lit(kTrim));
            b.Mesh().AddTaper(Transform(g + glm::vec3(0, 4.76f, 0), {0.5f, 0.4f, 0.5f}), 12, 1.7f, Lit(kBrass * 0.9f));
        }
    }
    constexpr int kVoussoirs = 13;
    for (int i = 0; i < kVoussoirs; ++i) {
        const float a = kPi * (static_cast<float>(i) + 0.5f) / kVoussoirs, r = kHalf + 0.55f;
        arch.Box(-std::cos(a) * r, kSpring + 1.0f + std::sin(a) * r * 0.95f, 0.0f, {1.15f, 0.84f, 1.9f}, Lit((i % 2 == 0 ? kTrim : kStone) * b.R(0.9f, 1.03f)), 0.0f, 0.0f, -a);
    }
    for (int i = 0; i < 9; ++i) { // the wall over it, broken away toward one side
        const float x = -4.4f + 1.1f * static_cast<float>(i), low = kSpring + 1.0f + 3.4f * std::sqrt(std::max(0.0f, 1.0f - x * x / 14.5f));
        const float high = 10.1f - std::max(0.0f, x - 1.5f) * 1.3f;
        if (high > low) arch.Box(x, (low + high) * 0.5f, 0.0f, {1.11f, high - low, 1.7f}, Lit(kStone * b.R(0.88f, 1.03f)));
        if (x < 1.6f) arch.Box(x, 10.2f, 0.0f, {1.12f, 0.32f, 2.1f}, Lit(kTrim));
    }
    for (const float s : {-1.0f, 1.0f}) { // the company's sign, one face each side: the two masks
        const glm::mat4 L = arch.L * glm::rotate(glm::mat4(1.0f), s > 0.0f ? 0.0f : kPi, glm::vec3(0, 1, 0));
        Mask(b, L * glm::translate(glm::mat4(1.0f), {-0.62f, 8.7f, 0.95f}) * glm::rotate(glm::mat4(1.0f), 0.16f, glm::vec3(0, 0, 1)), 2.1f, true, {0.58f, 0.53f, 0.47f}, kOchre * 1.2f);
        Mask(b, L * glm::translate(glm::mat4(1.0f), {0.75f, 8.35f, 0.88f}) * glm::rotate(glm::mat4(1.0f), -0.2f, glm::vec3(0, 0, 1)), 1.9f, false, {0.5f, 0.49f, 0.52f}, glm::vec3(0.12f, 0.17f, 0.33f));
    }
    Rubble(b, arch.P(6.6f, 0.0f, 0.8f), 1.6f, 14, true);

    // The poles.
    constexpr int kPoles = 8;
    constexpr float kRing = 37.0f;
    for (const float s : {-1.0f, 1.0f}) {
        glm::vec3 last(0.0f);
        bool strung = false;
        for (int i = 0; i < kPoles; ++i) {
            const float a = s * (0.2f + 0.215f * static_cast<float>(i));
            glm::vec3 g = Round(f, a, kRing, 0.0f);
            g.y = tutorial::TerrainHeight(g.x, g.z);
            const bool broken = (i == 4 && s > 0.0f) || (i == 6 && s < 0.0f);
            const float high = broken ? 2.6f : 7.2f;
            const glm::vec3 lean(b.R(-0.3f, 0.3f), 0.0f, b.R(-0.3f, 0.3f)), top = g + lean + glm::vec3(0, high, 0);
            b.Mesh().AddCylinder(Transform(g + glm::vec3(0, 0.2f, 0), {0.8f, 0.9f, 0.8f}), 10, Lit(kStone * 0.85f));
            const std::array<glm::vec3, 3> paint{kWine * 1.3f, kTeal * 1.2f, glm::vec3(0.5f, 0.46f, 0.4f)};
            for (int k = 0; k < 8 && static_cast<float>(k) * 0.9f < high; ++k) { // painted in bands
                const float t0 = 0.9f * static_cast<float>(k) / high, t1 = std::min(1.0f, 0.9f * static_cast<float>(k + 1) / high);
                b.Log(glm::mix(g, top, t0), glm::mix(g, top, t1), 0.105f, Lit(paint[static_cast<std::size_t>(k % 2 == 0 ? 2 : i % 2)]), 8);
            }
            b.Collision().AddCylinder({g.x, g.z}, 0.4f, g.y - 0.4f, g.y + high);
            if (!broken) {
                b.Mesh().AddSmoothSphere(Transform(top + glm::vec3(0, 0.14f, 0), glm::vec3(0.36f)), 8, 12, Lit(kBrass));
                b.Mesh().AddCloth(8, 5, [&, phase = b.R(0.0f, 6.0f)](float u, float v) { // a long tapering pennant, streaming out to sea
                    return top + glm::vec3(u * 2.7f, -0.12f - 0.72f * v * (1.0f - 0.85f * u) - 0.35f * u, 0.22f * u * std::sin(u * 7.0f + phase));
                }, Lit(paint[static_cast<std::size_t>(i % 2)]), Lit(paint[static_cast<std::size_t>(i % 2)] * 0.7f));
            }
            if (strung && !broken) {
                const auto line = [&](float t) { return glm::mix(last, top, t) - glm::vec3(0, 0.3f + 1.5f * 4.0f * t * (1.0f - t), 0); };
                constexpr int kFlags = 11;
                const std::array<glm::vec3, 5> flags{kWine * 1.5f, kOchre * 1.1f, kTeal * 1.5f, kPlum * 1.6f, glm::vec3(0.5f, 0.46f, 0.42f)};
                for (int k = 0; k < kFlags; ++k) {
                    const float t = static_cast<float>(k) / kFlags, u = static_cast<float>(k + 1) / kFlags;
                    const glm::vec3 p = line(t), q = line(u);
                    b.Beam(p, q, 0.03f, Lit({0.25f, 0.2f, 0.15f}));
                    if (b.Chance(0.2f)) continue;
                    const glm::vec3 tip = (p + q) * 0.5f + glm::vec3(b.R(0.0f, 0.2f), -0.62f, b.R(-0.1f, 0.1f));
                    const glm::vec4 c = Lit(flags[static_cast<std::size_t>((k + i) % 5)] * b.R(0.8f, 1.1f));
                    b.Mesh().AddTriangle(glm::mix(p, q, 0.12f), glm::mix(p, q, 0.88f), tip, c);
                    b.Mesh().AddTriangle(glm::mix(p, q, 0.88f), glm::mix(p, q, 0.12f), tip, c);
                }
            }
            last = top;
            strung = !broken;
        }
    }
}

} // namespace

void Seats(const Frame& f)
{
    Tiers(f);
    Floor(f);
    Rim(f);
}

} // namespace mv::lastsong
