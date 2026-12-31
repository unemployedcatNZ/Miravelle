#include "world/mainland/DawnwatchParts.h"
#include "world/props/BuildingParts.h"

#include <array>
#include <cmath>

// The abbey's ruined church.
namespace mv::dawnwatch {

namespace {

constexpr float kEaves = 11.0f;
glm::vec4 Steady(const glm::vec3& c) { return glm::vec4(c, 0.5f); }

} // namespace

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

} // namespace mv::dawnwatch
