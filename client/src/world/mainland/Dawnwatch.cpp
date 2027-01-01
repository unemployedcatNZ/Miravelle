#include "world/mainland/Dawnwatch.h"

#include "world/mainland/DawnwatchParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <array>
#include <cmath>

// Dawnwatch Abbey: the causeway, walls, towers and yard.
namespace mv::dawnwatch {

using namespace mainland;

namespace {

const glm::vec3 kSlate{0.085f, 0.13f, 0.19f};
const glm::vec3 kSteel{0.42f, 0.43f, 0.45f};
constexpr float kWallX = 36.0f, kWallBack = -33.0f;

glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }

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
        const float coast = HeadlandCoastDistance(p.x, p.y);
        if (glm::distance(p, kDawnwatch) < 42.0f || (coast < 12.0f && coast > -14.0f)) return;
        const float side = i % 2 == 0 ? 1.0f : -1.0f, off = coast < 0.0f ? kCausewayHalf - 0.35f : 3.9f;
        const glm::vec2 out = glm::vec2(-dir.y, dir.x) * side, at = p + out * off;
        Lantern(b, {at.x, tutorial::TerrainHeight(p.x, p.y), at.y}, std::atan2(-out.x, -out.y), i % 4 != 2);
    });
    // The causeway: paved, walled at the knee, faced with great blocks down into the water.
    const float level = tutorial::kSeaLevel + 1.5f;
    AlongRoad(0.0f, 1.9f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        if (HeadlandCoastDistance(p.x, p.y) > -13.0f) return;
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
    // Knights keep both ends of it: two on the near shore, two on the abbey's, and one of those has fallen.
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

// The ground outside the walls: turf, a few trees the wind has left standing.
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
