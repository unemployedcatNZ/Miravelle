#include "world/mainland/Lastsong.h"

#include "world/mainland/LastsongParts.h"
#include "world/mainland/Wilds.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <array>
#include <cmath>

// The Players' Road out to the Lastsong Theatre, the company's wagons, and the meadow round it all.
namespace mv::lastsong {

using namespace mainland;

namespace {

// A wind-harp: twice the height of a man, strung with light. Some have lost most of their strings.
void WindHarp(PropBuilder& b, const glm::vec3& g, float yaw, bool lit)
{
    const Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.20f, 0.10f, 0.05f) * b.R(0.85f, 1.15f)), gilt = Lit(kBrass);
    f.Solid(0.0f, 0.1f, 0.0f, {2.9f, 0.8f, 1.1f}, Lit(kStone * 0.85f));
    f.Box(0.0f, 0.52f, 0.0f, {2.6f, 0.12f, 0.9f}, Lit(kTrim * 0.9f));
    b.Collision().AddBox(f.P(0.0f, 2.0f, 0.0f), {2.5f, 4.0f, 0.4f}, yaw);
    // The pillar, the sounding box leaning away from it, and the neck between them in a long curve.
    b.Log(f.P(-1.05f, 0.5f, 0), f.P(-1.05f, 4.3f, 0), 0.12f, wood, 10);
    for (const float y : {0.75f, 2.3f, 4.1f}) b.Mesh().AddCylinder(Transform(f.P(-1.05f, y, 0), {0.34f, 0.16f, 0.34f}), 12, gilt);
    b.Mesh().AddSmoothSphere(Transform(f.P(-1.05f, 4.45f, 0), glm::vec3(0.36f)), 8, 12, gilt);
    const glm::vec3 low = f.P(-0.8f, 0.55f, 0), high = f.P(1.15f, 3.3f, 0);
    b.Beam(low, high, 0.34f, wood);
    b.Beam(low + glm::vec3(0, 0.2f, 0), high + glm::vec3(0, 0.12f, 0), 0.12f, gilt);
    const auto neck = [&](float t) { return f.P(-1.05f + 2.2f * t, 4.25f - 0.95f * t - 0.42f * std::sin(t * kPi) + 0.18f * std::sin(t * kPi * 2.0f), 0.0f); };
    for (int i = 0; i < 12; ++i) b.Beam(neck(static_cast<float>(i) / 12.0f), neck(static_cast<float>(i + 1) / 12.0f + 0.01f), 0.2f, wood);
    b.Mesh().AddSmoothSphere(Transform(f.P(1.2f, 3.32f, 0), {0.42f, 0.42f, 0.3f}, yaw), 8, 12, gilt);
    const glm::vec3 light = b.Chance(0.5f) ? kBlue : kRose;
    for (int i = 1; i < 12; ++i) {
        const float t = static_cast<float>(i) / 12.0f, x = -1.05f + 2.2f * t, box = 0.65f + (x + 0.8f) * 1.41f;
        const glm::vec3 top = neck(t), foot = f.P(x, std::max(box, 0.6f), 0.0f);
        if (b.Chance(lit ? 0.12f : 0.6f)) { // snapped, and curling
            b.Beam(top, top - glm::vec3(0.0f, b.R(0.3f, 0.7f), 0.0f) + glm::vec3(b.R(-0.15f, 0.15f), 0.0f, b.R(-0.15f, 0.15f)), 0.018f, Lit(kBrass));
            continue;
        }
        b.Beam(top, foot, 0.022f, lit ? Glow(light * 0.8f) : Lit(kBrass * 0.8f));
    }
    if (lit) b.ColorLight(f.P(0.0f, 2.4f, 0.6f), light * 0.6f, 10.0f);
}

// One of the company's wagons: a bow-topped house on four wheels, painted and gilded, its door at the +Z end.
void Wagon(PropBuilder& b, const glm::vec3& g, float yaw, const glm::vec3& paint, const glm::vec3& second, bool lit, bool lame)
{
    const Frame f0(b, g, yaw);
    const glm::mat4 tip = lame ? glm::translate(glm::mat4(1.0f), {0.0f, -0.28f, 0.0f}) * glm::rotate(glm::mat4(1.0f), -0.17f, glm::vec3(0, 0, 1)) : glm::mat4(1.0f);
    MeshBuilder& m = b.Mesh();
    const auto box = [&](glm::vec3 at, glm::vec3 size, const glm::vec4& c, float roll = 0.0f) { m.AddBox(f0.L * tip * Transform(at, size, 0.0f, 0.0f, roll), c); };
    const glm::vec4 wood = Lit({0.16f, 0.085f, 0.045f}), gilt = Lit(kBrass * 1.1f);
    b.Collision().AddBox(f0.P(0.0f, 1.8f, 0.0f), {2.7f, 4.0f, 4.7f}, yaw);
    box({0, 0.92f, 0}, {1.9f, 0.2f, 4.5f}, wood);
    box({0, 2.0f, 0}, {2.2f, 2.0f, 4.2f}, Lit(paint));
    for (const float s : {-1.0f, 1.0f}) {
        for (int i = 0; i < 4; ++i) { // panels down the sides, a window in one of them
            const float z = -1.5f + 1.0f * static_cast<float>(i);
            const bool window = i == 2;
            box({s * 1.11f, 1.98f, z}, {0.05f, 1.45f, 0.8f}, gilt);
            box({s * 1.125f, 1.98f, z}, {0.05f, 1.33f, 0.68f}, window ? (lit ? Glow(kGold * 0.55f) : Lit(kDark)) : Lit(second));
            if (window) {
                box({s * 1.15f, 1.98f, z}, {0.05f, 1.33f, 0.05f}, gilt);
                box({s * 1.15f, 2.05f, z}, {0.05f, 0.05f, 0.68f}, gilt);
            } else {
                for (const float roll : {0.785f, -0.785f}) m.AddBox(f0.L * tip * Transform({s * 1.155f, 1.98f, z}, {0.03f, 0.42f, 0.42f}, 0.0f, roll, 0.0f), Lit(paint * 1.3f));
            }
        }
        for (const float z : {-2.08f, 2.08f}) box({s * 1.08f, 2.0f, z}, {0.16f, 2.1f, 0.16f}, gilt);
        box({s * 1.12f, 3.0f, 0}, {0.18f, 0.14f, 4.7f}, gilt);
        box({s * 1.1f, 1.02f, 0}, {0.16f, 0.12f, 4.4f}, gilt);
        for (const float z : {-1.45f, 1.45f}) { // the wheels: rim, spokes and hub
            if (lame && s > 0.0f && z > 0.0f) continue;
            const glm::vec3 hub(s * 1.28f, 0.62f, z);
            for (int k = 0; k < 16; ++k) {
                const float a = 2.0f * kPi * static_cast<float>(k) / 16.0f;
                m.AddBox(f0.L * tip * Transform(hub + glm::vec3(0, std::cos(a) * 0.58f, std::sin(a) * 0.58f), {0.12f, 0.1f, 0.25f}, 0.0f, a), wood);
                if (k % 2 == 0) m.AddBox(f0.L * tip * Transform(hub + glm::vec3(0, std::cos(a) * 0.29f, std::sin(a) * 0.29f), {0.06f, 0.56f, 0.06f}, 0.0f, a), Lit(second * 1.2f));
            }
            m.AddCylinder(f0.L * tip * Transform(hub, {0.24f, 0.24f, 0.24f}, 0.0f, 0.0f, kPi * 0.5f), 10, gilt);
        }
    }
    // The roof: patched canvas over hoops.
    const auto roof = [&](float u, float v) {
        const float a = kPi * u, z = (v - 0.5f) * 4.9f;
        return glm::vec3(f0.L * tip * glm::vec4(-std::cos(a) * 1.28f, 3.0f + std::sin(a) * (0.86f + 0.03f * std::cos(v * 6.0f * kPi)), z, 1.0f));
    };
    m.AddCloth(18, 20, roof, Lit({0.40f, 0.36f, 0.28f}), Lit({0.2f, 0.17f, 0.13f}));
    for (const float v : {0.02f, 0.98f}) for (int i = 0; i < 14; ++i) b.Beam(roof(static_cast<float>(i) / 14.0f, v), roof(static_cast<float>(i + 1) / 14.0f, v), 0.12f, gilt);
    for (const float z : {-2.05f, 2.05f}) for (int i = 0; i < 6; ++i) { // the ends, closed up to it
        const float x = -0.9f + 0.36f * static_cast<float>(i), top = 0.8f * std::sqrt(1.0f - x * x / 1.5f);
        box({x, 3.0f + top * 0.5f, z}, {0.37f, top, 0.1f}, Lit(second * (i % 2 == 0 ? 1.0f : 0.8f)));
    }
    box({0, 1.95f, 2.12f}, {0.95f, 1.85f, 0.06f}, Lit(second * 0.8f));
    box({0, 1.95f, 2.15f}, {0.8f, 1.7f, 0.06f}, lit ? Glow(kGold * 0.35f) : Lit(kDark));
    if (!lame) for (int i = 0; i < 3; ++i) f0.Box(0.0f, 0.72f - 0.27f * static_cast<float>(i), 2.4f + 0.28f * static_cast<float>(i), {1.0f, 0.07f, 0.3f}, wood);
    for (const float x : {-0.4f, 0.4f}) b.Beam(f0.P(x, 0.85f, -2.2f), f0.P(x * 0.8f, 0.12f, -4.6f), 0.12f, wood); // the shafts, down
    m.AddCylinder(f0.L * tip * Transform({0.5f, 4.0f, -1.1f}, {0.2f, 0.9f, 0.2f}), 10, Lit(kIron * 1.4f));
    m.AddCone(f0.L * tip * Transform({0.5f, 4.55f, -1.1f}, {0.4f, 0.24f, 0.4f}), 10, Lit(kIron * 1.4f));
    if (lit) b.ColorLight(f0.P(0.0f, 2.2f, 3.2f), kGold * 0.7f, 8.0f);
    if (lame) { // its wheel, lying where it rolled
        const glm::vec3 c = f0.P(3.0f, 0.0f, 1.9f);
        for (int k = 0; k < 16; ++k) {
            const float a = 2.0f * kPi * static_cast<float>(k) / 16.0f;
            m.AddBox(Transform(At({c.x + std::cos(a) * 0.58f, c.z + std::sin(a) * 0.58f}, 0.08f), {0.1f, 0.12f, 0.25f}, -a), wood);
            if (k % 2 == 0) m.AddBox(Transform(At({c.x + std::cos(a) * 0.3f, c.z + std::sin(a) * 0.3f}, 0.08f), {0.56f, 0.06f, 0.06f}, -a), Lit(second * 1.2f));
        }
    }
}

void Road(PropBuilder& b)
{
    // The board where it leaves the trail: a player's mask over an arrow.
    {
        const Frame f(b, At({1452.5f, -679.0f}), -kPi * 0.5f + 0.35f); // facing back up the trail
        for (const float x : {-0.85f, 0.85f}) b.Beam(f.P(x, -0.4f, 0.0f), f.P(x, 2.7f, 0.0f), 0.17f, b.WoodColor(0.1f));
        f.Box(0.0f, 1.85f, 0.1f, {2.2f, 1.1f, 0.1f}, Lit(kWine * 1.5f));
        for (const float y : {1.33f, 2.37f}) f.Box(0.0f, y, 0.13f, {2.3f, 0.09f, 0.12f}, Lit(kBrass));
        Mask(b, f.L * glm::translate(glm::mat4(1.0f), {-0.5f, 1.95f, 0.14f}), 0.95f, true, {0.6f, 0.55f, 0.49f}, kOchre * 1.2f);
        f.Box(0.5f, 1.85f, 0.18f, {0.8f, 0.1f, 0.04f}, Lit(kBrass * 1.4f));
        for (const float s : {-1.0f, 1.0f}) f.Box(0.8f, 1.85f + s * 0.09f, 0.18f, {0.3f, 0.09f, 0.04f}, Lit(kBrass * 1.4f), 0.0f, 0.0f, -s * 0.75f);
        b.Collision().AddBox(f.P(0.0f, 1.2f, 0.0f), {2.1f, 2.8f, 0.3f}, f.yaw);
    }
    // Wind-harps along it, first one side and then the other.
    float next = 30.0f;
    int index = 0;
    for (std::size_t i = 0; i + 1 < std::size(kPlayersRoad); ++i) {
        const glm::vec2 from = kPlayersRoad[i], to = kPlayersRoad[i + 1], dir = glm::normalize(to - from);
        const float len = glm::distance(from, to);
        for (; next < len; next += 41.0f) {
            const float side = index % 2 == 0 ? 1.0f : -1.0f;
            const glm::vec2 out = glm::vec2(-dir.y, dir.x) * side, p = from + dir * next + out * 5.2f;
            WindHarp(b, At(p, -0.1f), std::atan2(-out.x, -out.y), index % 3 != 1);
            ++index;
        }
        next -= len;
    }
    // The wagon that never got there.
    Wagon(b, At({1623.0f, -680.5f}), 1.05f, kTeal, kOchre * 0.8f, false, true);
    b.Crate(At({1627.5f, -678.0f}), 0.8f);
    b.Crate(At({1628.6f, -679.2f}), 0.6f);
    b.Barrel(At({1618.0f, -677.6f}), true);
}

// The company's camp by the arch, and their yard behind the stage.
void Camp(PropBuilder& b, const Frame& f)
{
    const auto ground = [&](float x, float z) { const glm::vec3 p = f.P(x, 0.0f, z); return At({p.x, p.z}); };
    Wagon(b, ground(12.5f, 47.0f), f.yaw - 1.9f, kWine * 1.5f, kOchre * 0.9f, true, false);
    Wagon(b, ground(-13.5f, 48.5f), f.yaw + 2.0f, kPlum * 1.3f, kTeal * 1.3f, false, false);
    Wagon(b, ground(-9.0f, -33.5f), f.yaw + 0.5f, kTeal * 1.2f, kWine * 1.4f, true, false);
    Wagon(b, ground(5.5f, -36.0f), f.yaw - 0.35f, kOchre * 0.8f, kPlum * 1.3f, false, false);
    // A ring of stones where they cooked, burning now with something else.
    const glm::vec3 fire = ground(-1.8f, -30.0f);
    for (int i = 0; i < 9; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f;
        b.Rock(fire + glm::vec3(std::cos(a) * 0.85f, 0.08f, std::sin(a) * 0.85f), 0.36f, 0.4f);
    }
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f, h = b.R(0.7f, 1.3f);
        b.Mesh().AddTaper(Transform(fire + glm::vec3(std::cos(a) * 0.24f, h * 0.5f, std::sin(a) * 0.24f), {0.32f, h, 0.32f}, a, b.R(-0.2f, 0.2f), b.R(-0.2f, 0.2f)), 7, 0.03f, Glow((i % 2 == 0 ? kRose : kBlue) * 0.9f));
    }
    b.ColorLight(fire + glm::vec3(0, 1.0f, 0), kRose * 0.9f, 11.0f);
    // Costumes on a rail, trunks and barrels, a drum left out in the rain.
    const Frame rail(b, ground(-3.5f, -26.6f), f.yaw + 0.1f);
    for (const float x : {-1.6f, 1.6f}) b.Beam(rail.P(x, -0.1f, 0), rail.P(x, 2.0f, 0), 0.1f, b.WoodColor(0.1f));
    b.Beam(rail.P(-1.75f, 1.95f, 0), rail.P(1.75f, 1.95f, 0), 0.09f, b.WoodColor(0.1f));
    b.Collision().AddBox(rail.P(0, 1.0f, 0), {3.4f, 2.0f, 0.4f}, rail.yaw);
    const std::array<glm::vec3, 5> cloth{kWine * 1.5f, kOchre, kTeal * 1.5f, kPlum * 1.6f, glm::vec3(0.45f, 0.42f, 0.38f)};
    for (int i = 0; i < 7; ++i) {
        const float x = -1.35f + 0.44f * static_cast<float>(i), len = b.R(1.1f, 1.6f);
        const glm::vec3 c = cloth[static_cast<std::size_t>(i % 5)];
        b.Mesh().AddCloth(10, 6, [&](float u, float v) { return rail.P(x + 0.05f * std::sin(u * 20.0f) * v + 0.1f * v * (u - 0.5f), 1.9f - len * v, (u - 0.5f) * (0.45f + 0.35f * v)); }, Lit(c), Lit(c * 0.8f));
    }
    for (const auto& [x, z] : {std::array{-13.6f, -30.0f}, {-14.4f, -31.2f}, {9.6f, -32.0f}, {9.0f, 50.0f}, {-9.5f, 51.0f}}) {
        const glm::vec3 g = ground(x, z);
        if (b.Chance(0.5f)) b.Barrel(g, false);
        else b.Crate(g, b.R(0.7f, 0.95f));
    }
    for (const auto& [x, z, size] : {std::array{2.2f, -27.6f, 1.15f}, {8.4f, 44.0f, 0.95f}}) {
        const glm::vec3 g = ground(x, z);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0, size * 0.42f, 0), {size, size * 0.8f, size}), 20, Lit(kWine * 1.6f));
        for (const float y : {0.06f, 0.8f}) b.Mesh().AddCylinder(Transform(g + glm::vec3(0, size * y, 0), {size * 1.06f, 0.09f, size * 1.06f}), 20, Lit(kBrass));
        b.Mesh().AddDisc(g + glm::vec3(0, size * 0.85f + 0.01f, 0), size * 0.47f, 20, Lit({0.55f, 0.5f, 0.4f}));
        for (int i = 0; i < 12; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f, c = a + (i % 2 == 0 ? 0.52f : -0.52f);
            b.Beam(g + glm::vec3(std::cos(a) * size * 0.51f, size * 0.78f, std::sin(a) * size * 0.51f), g + glm::vec3(std::cos(c) * size * 0.51f, size * 0.08f, std::sin(c) * size * 0.51f), 0.025f, Lit({0.6f, 0.55f, 0.45f}));
        }
        b.Collision().AddCylinder({g.x, g.z}, size * 0.52f, g.y - 0.2f, g.y + size * 0.85f);
    }
}

// Grass, flowers and a few trees over the new land, kept off the road and out of the theatre.
void Meadow(PropBuilder& b)
{
    const auto built = [](glm::vec2 p, float margin) {
        const glm::vec2 v(p.y - kTheatre.y, kTheatre.x - p.x); // in the theatre's frame
        const float r = glm::length(v);
        if (v.y > -4.0f ? r < 38.5f + margin : std::abs(v.x) < 18.5f + margin && v.y > -40.0f - margin) return true;
        return v.y > 0.0f && v.y < 54.0f + margin && std::abs(v.x) < 17.5f + margin && r < 60.0f; // the wagons by the arch
    };
    for (int i = 0; i < 11000; ++i) {
        const glm::vec2 p(b.R(1455.0f, 1890.0f), b.R(-775.0f, -605.0f));
        const float road = PlayersRoadDistance(p.x, p.y), kind = b.R(0.0f, 1.0f);
        if (HeadlandCoastDistance(p.x, p.y) < 4.0f || MoorCoastDistance(p.x, p.y) > 5.0f || road < 2.8f || built(p, 0.0f)) continue;
        if (glm::distance(p, {1623.0f, -680.5f}) < 4.0f) continue; // the broken wagon
        const bool room = HeadlandCoastDistance(p.x, p.y) > 8.0f && road > 8.5f && !built(p, 3.0f) && glm::distance(p, {1623.0f, -680.5f}) > 7.0f;
        const auto grow = [&] {
            if (kind < 0.013f && room) b.BroadleafTree(At(p, -0.1f), b.R(5.5f, 9.0f));
            else if (kind < 0.02f && room) b.PineTree(At(p, -0.1f), b.R(5.5f, 10.0f));
            else if (kind < 0.05f && road > 4.5f) b.Bush(At(p), b.R(0.5f, 1.2f));
            else if (kind < 0.062f && road > 5.0f) b.Rock(At(p, 0.1f), b.R(0.5f, 1.3f), 0.05f);
            else if (kind < 0.25f) { // lilac and white bells on tall stems
                const glm::vec3 g = At(p);
                const glm::vec3 bell = b.Chance(0.6f) ? glm::vec3(0.46f, 0.28f, 0.62f) : glm::vec3(0.68f, 0.64f, 0.58f);
                for (int k = 0; k < 3; ++k) {
                    const glm::vec3 foot = g + glm::vec3(b.R(-0.3f, 0.3f), 0.0f, b.R(-0.3f, 0.3f)), top = foot + glm::vec3(b.R(-0.08f, 0.08f), b.R(0.4f, 0.75f), b.R(-0.08f, 0.08f));
                    b.Beam(foot, top, 0.025f, Lit({0.11f, 0.17f, 0.05f}));
                    for (int j = 0; j < 3; ++j) b.Mesh().AddCone(Transform(glm::mix(foot, top, 1.0f - 0.2f * static_cast<float>(j)) + glm::vec3(0.05f * static_cast<float>(j - 1), -0.03f, 0.03f), {0.1f, 0.12f, 0.1f}), 6, Lit(bell * b.R(0.85f, 1.15f)));
                }
            } else b.GrassTuft(At(p));
        };
        if (wilds::Clears(p, 1.0f)) b.Hidden(grow); // cleared for the roads laid since
        else grow();
    }
}

} // namespace

void Theatre(PropBuilder& b)
{
    Road(b);
    const Frame f(b, {kTheatre.x, kTheatreLevel, kTheatre.y}, -kPi * 0.5f); // its +Z looks east, up the seats to the arch
    Seats(f);
    Stage(f);
    Camp(b, f);
    Meadow(b);
}

} // namespace mv::lastsong
