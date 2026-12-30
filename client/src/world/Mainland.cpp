#include "BuildingParts.h"
#include "TutorialCastle.h"

#include "CityBuildings.h"
#include "Hospital.h"
#include "RogueCamp.h"
#include "Dawnwatch.h"
#include "Westmoor.h"
#include "Whisperwood.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include "miravelle/shared/Log.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace mv {

namespace {

constexpr float kPi = glm::pi<float>();

// Palette: pale limestone, blue slate, gold and the royal blue of Vedrick's house.
glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
const glm::vec3 kLimestone{0.50f, 0.47f, 0.41f};
const glm::vec3 kRoof{0.07f, 0.12f, 0.30f};
const glm::vec3 kGold{0.55f, 0.40f, 0.10f};
const glm::vec3 kRoyalBlue{0.05f, 0.09f, 0.34f};
const glm::vec3 kWindow{2.4f, 1.6f, 0.7f};

float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }

SceneLighting MakeMainlandLighting()
{
    // A clear, bright morning: the sun well up in the east, a blue sky, light haze far off.
    SceneLighting l;
    l.sunDirection = glm::normalize(glm::vec3(-0.5f, 0.62f, -0.35f));
    l.sunColor = glm::vec3(1.3f, 1.12f, 0.86f);
    l.skyAmbient = glm::vec3(0.30f, 0.36f, 0.50f);
    l.groundAmbient = glm::vec3(0.11f, 0.12f, 0.06f);
    l.skyZenith = glm::vec3(0.12f, 0.27f, 0.58f);
    l.skyHorizon = glm::vec3(0.60f, 0.68f, 0.74f);
    l.fogDensity = 0.0024f;
    l.ocean = true;
    l.seaLevel = tutorial::kSeaLevel;
    l.seaColor = glm::vec3(0.025f, 0.15f, 0.24f);
    l.coastMin = glm::vec2(tutorial::kWorldHalfSize, -1e6f); // not round Velthymyr, away to the east
    l.exposure = 1.0f;
    l.grade.saturation = 1.15f;
    l.shadowCenter = glm::vec3(mainland::kArrival.x, 0.0f, mainland::kArrival.y);
    l.shadowExtent = 70.0f;
    return l;
}

// Small flowers in the grass: a stalk and a coloured head.
void Flower(PropBuilder& b, const glm::vec3& base)
{
    static const glm::vec3 kColors[] = {{0.75f, 0.72f, 0.62f}, {0.75f, 0.55f, 0.08f}, {0.36f, 0.16f, 0.48f}, {0.62f, 0.10f, 0.08f}, {0.22f, 0.30f, 0.62f}};
    const glm::vec3 color = kColors[static_cast<int>(b.R(0.0f, 4.99f))];
    const float h = b.R(0.18f, 0.38f);
    b.Mesh().AddBox(base + glm::vec3(0.0f, h * 0.5f, 0.0f), {0.03f, h, 0.03f}, Lit({0.06f, 0.12f, 0.03f}));
    b.Mesh().AddBox(base + glm::vec3(0.0f, h, 0.0f), glm::vec3(b.R(0.07f, 0.12f)), Lit(color * b.R(0.85f, 1.15f)), b.R(0.0f, kPi));
}

// The ring of old standing stones where you wake, a faint light still in the grass between them.
void StoneCircle(PropBuilder& b, glm::vec2 center)
{
    const float y = Ground(center.x, center.y);
    constexpr int kStones = 9;
    for (int i = 0; i < kStones; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / kStones + 0.2f;
        const glm::vec2 p = center + glm::vec2(std::cos(a), std::sin(a)) * 8.5f;
        const float h = b.R(2.2f, 3.4f);
        if (i == 4) { // one fallen, long ago
            b.Mesh().AddBox(Transform({p.x, Ground(p.x, p.y) + 0.35f, p.y}, {1.0f, 0.7f, h}, a + 0.4f), Lit(glm::vec3(0.42f, 0.42f, 0.4f)));
            continue;
        }
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        b.SolidBox(base + glm::vec3(0.0f, h * 0.5f - 0.3f, 0.0f), {1.0f, h, 0.7f}, Lit(glm::vec3(0.42f, 0.42f, 0.4f) * b.R(0.85f, 1.1f)), -a);
        // Lichen, and a rune cut into the inner face, still faintly glowing.
        b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, h * 0.75f, 0.0f), {1.04f, 0.3f, 0.74f}, -a), Lit(glm::vec3(0.22f, 0.30f, 0.12f)));
        const glm::vec2 in = -glm::vec2(std::cos(a), std::sin(a));
        b.Mesh().AddBox(Transform(base + glm::vec3(in.x * 0.37f, h * 0.45f, in.y * 0.37f), {0.18f, 0.5f, 0.04f}, -a), Glow(glm::vec3(0.35f, 0.75f, 1.3f)));
    }
    b.Mesh().AddDisc({center.x, y + 0.04f, center.y}, 3.0f, 20, Lit(glm::vec3(0.11f, 0.17f, 0.12f)));
    b.Mesh().AddDisc({center.x, y + 0.05f, center.y}, 1.4f, 16, Glow(glm::vec3(0.06f, 0.14f, 0.24f)));
}

// The Gilded Flagon: a great two-storey tavern, stone below and timber-framed above under a steep tiled roof, with
// dormers, two chimneys, lit windows all along, a porch over its double doors and a sign hanging from a bracket.
// Centred on `c`, its front facing south (-Z).
void Tavern(PropBuilder& b, glm::vec2 c, float g)
{
    auto P = [&](float x, float y, float z) { return glm::vec3(c.x + x, g + y, c.y + z); };
    constexpr float W = 15.0f, D = 9.0f; // half width (x) and half depth (z)
    constexpr float kStone = 5.0f, kUpper = 9.6f, kRidge = 16.6f;
    const glm::vec4 stone = Lit(glm::vec3(0.34f, 0.31f, 0.27f));
    const glm::vec4 plaster = Lit(glm::vec3(0.62f, 0.55f, 0.42f));
    const glm::vec4 timber = Lit(glm::vec3(0.12f, 0.075f, 0.045f));
    const glm::vec4 tiles = Lit(glm::vec3(0.34f, 0.13f, 0.08f));
    const glm::vec4 window = Glow(kWindow * 0.75f);

    // The ground floor in stone, the upper storey jutting out a little over it in plaster and black timbers.
    b.SolidBox(P(0.0f, kStone * 0.5f - 0.3f, 0.0f), {W * 2.0f, kStone + 0.6f, D * 2.0f}, stone);
    b.SolidBox(P(0.0f, (kStone + kUpper) * 0.5f, 0.0f), {W * 2.0f + 1.0f, kUpper - kStone, D * 2.0f + 1.0f}, plaster);
    for (const float z : {-D - 0.52f, D + 0.52f}) {
        for (float x = -W - 0.5f; x <= W + 0.6f; x += 2.5f) b.Mesh().AddBox(P(x, (kStone + kUpper) * 0.5f, z), {0.3f, kUpper - kStone, 0.1f}, timber);
        for (const float y : {kStone + 0.1f, kUpper - 0.1f}) b.Mesh().AddBox(P(0.0f, y, z), {W * 2.0f + 1.1f, 0.3f, 0.12f}, timber);
        for (float x = -W + 0.75f; x < W; x += 5.0f) {
            b.Mesh().AddBox(Transform(P(x, (kStone + kUpper) * 0.5f, z), {0.2f, 5.3f, 0.1f}, 0.0f, 0.0f, 0.6f), timber); // braces
        }
    }
    for (const float x : {-W - 0.52f, W + 0.52f}) {
        for (float z = -D - 0.5f; z <= D + 0.6f; z += 2.5f) b.Mesh().AddBox(P(x, (kStone + kUpper) * 0.5f, z), {0.1f, kUpper - kStone, 0.3f}, timber);
    }
    // The roof: two steep slopes meeting at a ridge, with the gable ends filled in.
    {
        const float rise = kRidge - kUpper, run = D + 1.4f;
        const float slope = std::sqrt(rise * rise + run * run), angle = std::atan2(rise, run);
        for (const float side : {-1.0f, 1.0f}) {
            b.Mesh().AddBox(Transform(P(0.0f, kUpper + rise * 0.5f, side * run * 0.5f), {W * 2.0f + 2.4f, 0.45f, slope}, 0.0f, side * angle, 0.0f), tiles);
        }
        b.Mesh().AddBox(P(0.0f, kRidge + 0.1f, 0.0f), {W * 2.0f + 2.6f, 0.4f, 0.6f}, Lit(glm::vec3(0.2f, 0.08f, 0.05f)));
        for (const float x : {-W - 0.45f, W + 0.45f}) {
            for (const float face : {-1.0f, 1.0f}) {
                const glm::vec3 a = P(x + face * 0.02f, kUpper, -D - 0.5f), bb = P(x + face * 0.02f, kUpper, D + 0.5f), top = P(x + face * 0.02f, kRidge, 0.0f);
                if (face * x > 0.0f) b.Mesh().AddTriangle(a, top, bb, plaster);
                else b.Mesh().AddTriangle(a, bb, top, plaster);
            }
            b.Mesh().AddBox(P(x, kUpper + 2.6f, 0.0f), {0.2f, 1.6f, 1.2f}, window); // a little window high in the gable
        }
        // Dormers on the front slope.
        for (const float x : {-9.0f, 0.0f, 9.0f}) {
            const glm::vec3 d = P(x, kUpper + 2.0f, -D + 0.6f);
            b.Mesh().AddBox(d, {2.4f, 2.4f, 2.4f}, plaster);
            b.Mesh().AddBox(d + glm::vec3(0.0f, 0.1f, -1.22f), {1.1f, 1.3f, 0.08f}, window);
            parts::PyramidRoof(b, d + glm::vec3(0.0f, 1.1f, 0.0f), 3.6f / 2.84f, 3.6f / 2.84f, 1.6f, tiles);
        }
    }
    // Chimneys, tall and stone, at either end.
    for (const float x : {-W + 3.0f, W - 3.0f}) {
        b.Mesh().AddBox(P(x, kRidge, 2.5f), {1.6f, 7.0f, 1.6f}, stone);
        b.Mesh().AddBox(P(x, kRidge + 3.6f, 2.5f), {1.9f, 0.4f, 1.9f}, stone);
    }
    // Windows: a row of warm ones on each floor, front and back, and down the ends.
    for (const float side : {-1.0f, 1.0f}) {
        const float z = side * (D + 0.02f);
        for (float x = -W + 2.5f; x < W - 1.0f; x += 4.0f) {
            if (side < 0.0f && std::abs(x) < 3.0f) continue; // the door
            b.Mesh().AddBox(P(x, 2.2f, z), {1.6f, 1.8f, 0.12f}, window);
            b.Mesh().AddBox(P(x, 1.2f, z + side * 0.08f), {1.9f, 0.18f, 0.2f}, stone);
        }
        for (float x = -W + 1.25f; x < W; x += 5.0f) b.Mesh().AddBox(P(x, 7.3f, side * (D + 0.54f)), {1.2f, 1.5f, 0.1f}, window);
        for (float zz = -D + 3.0f; zz < D - 1.0f; zz += 4.5f) {
            b.Mesh().AddBox(P(side * (W + 0.02f), 2.2f, zz), {0.12f, 1.8f, 1.6f}, window);
            b.Mesh().AddBox(P(side * (W + 0.54f), 7.3f, zz), {0.1f, 1.5f, 1.2f}, window);
        }
    }
    for (const float x : {-8.0f, 0.0f, 8.0f}) b.WarmLight(P(x, 3.0f, -D - 2.0f), 0.9f, 12.0f);
    // The double doors under a little porch roof on two posts, a step up to them.
    b.Mesh().AddBox(P(0.0f, 1.9f, -D - 0.06f), {3.4f, 3.8f, 0.12f}, Lit(glm::vec3(0.2f, 0.11f, 0.05f)));
    b.Mesh().AddBox(P(0.0f, 1.9f, -D - 0.1f), {0.12f, 3.8f, 0.1f}, timber);
    for (const float x : {-0.7f, 0.7f}) b.Mesh().AddBox(P(x, 1.9f, -D - 0.14f), {0.14f, 0.14f, 0.1f}, Lit(kGold));
    for (const float x : {-2.4f, 2.4f}) b.SolidBox(P(x, 2.0f, -D - 2.4f), {0.3f, 4.0f, 0.3f}, timber);
    b.Mesh().AddBox(Transform(P(0.0f, 4.25f, -D - 1.3f), {5.6f, 0.3f, 3.0f}, 0.0f, -0.25f, 0.0f), tiles);
    // The sign: a gilded flagon on a board, swinging from an iron bracket at the corner.
    {
        const glm::vec3 at = P(W - 1.0f, 5.6f, -D - 0.6f);
        b.Beam(at, at + glm::vec3(0.0f, 0.0f, -2.2f), 0.1f, Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
        const glm::vec3 board = at + glm::vec3(0.0f, -1.1f, -1.6f);
        b.Mesh().AddBox(board, {0.12f, 1.6f, 1.8f}, Lit(glm::vec3(0.18f, 0.1f, 0.05f)));
        b.Mesh().AddBox(board + glm::vec3(0.0f, -0.1f, 0.0f), {0.18f, 0.8f, 0.6f}, Lit(kGold));
        b.Mesh().AddBox(board + glm::vec3(0.0f, 0.4f, 0.0f), {0.2f, 0.18f, 0.7f}, Lit(glm::vec3(0.8f, 0.75f, 0.6f)));
        b.Mesh().AddBox(board + glm::vec3(0.0f, -0.05f, 0.45f), {0.16f, 0.45f, 0.14f}, Lit(kGold));
    }
    // Barrels stacked by the door, and a cart with its shafts down.
    for (int i = 0; i < 5; ++i) b.Barrel(P(-W + 1.0f + (i % 3) * 1.0f, 0.0f, -D - 1.0f - (i / 3) * 1.0f), false);
    b.Cart(P(W + 3.5f, 0.0f, -D + 2.0f), kPi * 0.5f, 0.0f, false);
}

// The Bank of Brightwater: a great hall of pale stone you can walk into, its front (facing -X, across the square)
// a pediment on the wall over tall doors, level with the street (no columns, so it's easy to walk in and out). Inside: a marble floor, the tellers' long counter,
// the vault door in the back wall, chandeliers and benches. Centred on `c`; kBankHalf is its half size (x, z).
const glm::vec2 kBankHalf{12.0f, 9.0f};
const glm::vec2 kBankAt{40.0f, 4.0f}; // from the middle of Brightwater's square
// The tellers' places along the counter (z across the hall); Game.cpp stands one at each.
constexpr int kTellers = 6;
float TellerZ(int i) { return -6.25f + 2.5f * static_cast<float>(i); }
void Bank(PropBuilder& b, glm::vec2 c, float g)
{
    auto P = [&](float x, float y, float z) { return glm::vec3(c.x + x, g + y, c.y + z); };
    const glm::vec4 stone = Lit(glm::vec3(0.55f, 0.52f, 0.46f));
    const glm::vec4 trim = Lit(glm::vec3(0.62f, 0.59f, 0.52f));
    const glm::vec4 dark = Lit(glm::vec3(0.16f, 0.1f, 0.06f));
    const glm::vec4 gold = Lit(kGold);
    const float X = kBankHalf.x, Z = kBankHalf.y;
    constexpr float kWall = 9.0f, T = 0.8f, kDoor = 2.4f, kDoorHeight = 4.8f;

    // The walls, solid, with the doorway in the front; a base course round the foot.
    b.SolidBox(P(X - T * 0.5f, kWall * 0.5f - 0.5f, 0.0f), {T, kWall + 1.0f, Z * 2.0f}, stone);
    for (const float side : {-1.0f, 1.0f}) b.SolidBox(P(0.0f, kWall * 0.5f - 0.5f, side * (Z - T * 0.5f)), {X * 2.0f, kWall + 1.0f, T}, stone);
    for (const float side : {-1.0f, 1.0f}) {
        const float len = Z - kDoor;
        b.SolidBox(P(-X + T * 0.5f, kWall * 0.5f - 0.5f, side * (kDoor + len * 0.5f)), {T, kWall + 1.0f, len}, stone);
    }
    b.SolidBox(P(-X + T * 0.5f, (kDoorHeight + kWall) * 0.5f, 0.0f), {T, kWall - kDoorHeight, kDoor * 2.0f}, stone);
    for (const float side : {-1.0f, 1.0f}) { // round the outside of the walls (not over the floor)
        b.Mesh().AddBox(P(0.0f, 0.5f, side * (Z + 0.1f)), {X * 2.0f + 0.4f, 1.0f, 0.2f}, trim);
        b.Mesh().AddBox(P(X + 0.1f, 0.5f, 0.0f), {0.2f, 1.0f, Z * 2.0f + 0.4f}, trim);
        b.Mesh().AddBox(P(-X - 0.1f, 0.5f, side * (Z + kDoor) * 0.5f), {0.2f, 1.0f, Z - kDoor}, trim); // either side of the door
    }
    b.Mesh().AddBox(P(0.0f, kWall - 0.3f, 0.0f), {X * 2.0f + 0.6f, 0.6f, Z * 2.0f + 0.6f}, trim); // cornice
    // The roof: a shallow hip of slate over a flat ceiling (solid, so the camera stays inside the hall).
    b.SolidBox(P(0.0f, kWall + 0.2f, 0.0f), {X * 2.0f, 0.4f, Z * 2.0f}, stone);
    parts::PyramidRoof(b, P(0.0f, kWall + 0.4f, 0.0f), X, Z, 3.0f, Lit(kRoof * 0.8f));
    b.Mesh().AddBox(P(0.0f, kWall - 0.05f, 0.0f), {X * 2.0f - T * 2.0f, 0.1f, Z * 2.0f - T * 2.0f}, Lit(glm::vec3(0.5f, 0.46f, 0.38f))); // the ceiling
    // A small gilded dome over the middle, and the royal pennant.
    b.Mesh().AddCylinder(Transform(P(2.0f, kWall + 3.6f, 0.0f), {5.0f, 1.6f, 5.0f}), 16, stone);
    b.Mesh().AddSphere(Transform(P(2.0f, kWall + 4.4f, 0.0f), {4.6f, 3.6f, 4.6f}), 6, 12, gold);
    b.Beam(P(2.0f, kWall + 6.2f, 0.0f), P(2.0f, kWall + 8.4f, 0.0f), 0.07f, gold);
    b.Mesh().AddBox(Transform(P(2.0f, kWall + 8.0f, 0.7f), {0.05f, 0.55f, 1.3f}), Lit(kRoyalBlue));
    // Tall windows down both sides, lit from within.
    for (const float side : {-1.0f, 1.0f}) {
        for (float x = -X + 4.0f; x < X - 2.0f; x += 4.5f) {
            b.Mesh().AddBox(P(x, 4.5f, side * (Z + 0.02f)), {1.4f, 4.0f, 0.1f}, Glow(kWindow * 0.55f));
            b.Mesh().AddBox(P(x, 6.7f, side * (Z + 0.1f)), {1.9f, 0.35f, 0.2f}, trim);
            b.Mesh().AddBox(P(x, 2.4f, side * (Z + 0.1f)), {1.9f, 0.25f, 0.25f}, trim);
        }
    }

    // The front: the pediment on the wall above the doors, a gilded coin in it. No steps: the floor is at street level.
    b.Mesh().AddBox(P(-X - 0.3f, 8.8f, 0.0f), {0.8f, 1.0f, Z * 2.0f + 0.6f}, stone); // a band across the top of the front
    b.Mesh().AddBox(P(-X - 0.72f, 8.4f, 0.0f), {0.1f, 0.25f, Z * 2.0f}, gold);
    {
        const float x = -X - 0.6f, y0 = 9.3f, top = 12.6f;
        const glm::vec3 l = P(x, y0, -Z), r = P(x, y0, Z), t = P(x, top, 0.0f);
        b.Mesh().AddTriangle(l, t, r, trim);
        b.Mesh().AddTriangle(l, r, t, trim);
        for (const float side : {-1.0f, 1.0f}) {
            const float run = Z + 0.3f, rise = top - y0, len = std::sqrt(run * run + rise * rise);
            b.Mesh().AddBox(Transform(P(-X - 0.4f, y0 + rise * 0.5f + 0.15f, side * run * 0.5f), {1.2f, 0.35f, len}, 0.0f, side * std::atan2(rise, run), 0.0f), Lit(kRoof * 0.8f));
        }
        b.Mesh().AddCylinder(Transform(P(x - 0.05f, y0 + 1.2f, 0.0f), {1.5f, 0.12f, 1.5f}, 0.0f, 0.0f, kPi * 0.5f), 16, gold);
    }
    // The doors, standing open, gilded studs; a lamp either side.
    for (const float side : {-1.0f, 1.0f}) {
        b.Mesh().AddBox(Transform(P(-X + 1.2f, kDoorHeight * 0.5f, side * (kDoor - 0.1f)), {1.6f, kDoorHeight, 0.12f}, side * 0.15f), dark);
        b.Mesh().AddBox(P(-X - 0.05f, 3.2f, side * (kDoor + 0.9f)), {0.3f, 0.45f, 0.3f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
        b.WarmLight(P(-X - 0.8f, 3.2f, side * (kDoor + 0.9f)), 0.7f, 8.0f);
        // Banners of the king on the front wall.
        b.Mesh().AddBox(P(-X - 0.06f, 5.4f, side * (Z - 2.6f)), {0.05f, 4.4f, 1.6f}, Lit(kRoyalBlue));
        b.Mesh().AddBox(Transform(P(-X - 0.1f, 6.2f, side * (Z - 2.6f)), {0.05f, 0.6f, 0.6f}, 0.0f, kPi * 0.25f, 0.0f), gold);
    }
    b.Mesh().AddBox(P(-X - 0.1f, kDoorHeight + 0.6f, 0.0f), {0.2f, 0.7f, kDoor * 2.0f + 1.0f}, gold); // over the door

    // Inside: a marble floor in squares, the counter across the hall, the vault behind.
    for (float x = -X + T + 0.6f; x < X - T; x += 1.2f) {
        for (float z = -Z + T + 0.6f; z < Z - T; z += 1.2f) {
            const bool light = (static_cast<int>(std::round((x + 100.0f) / 1.2f)) + static_cast<int>(std::round((z + 100.0f) / 1.2f))) % 2 == 0;
            b.Mesh().AddBox(P(x, 0.04f, z), {1.18f, 0.06f, 1.18f}, Lit(light ? glm::vec3(0.62f, 0.6f, 0.55f) : glm::vec3(0.18f, 0.17f, 0.16f)));
        }
    }
    const glm::vec4 wood = Lit(glm::vec3(0.24f, 0.13f, 0.07f));
    const float cx = 3.5f;
    // Wall to wall: the tellers' side is theirs alone, and you talk to them across it.
    b.SolidBox(P(cx, 0.6f, 0.0f), {1.2f, 1.2f, (Z - T) * 2.0f}, wood);
    b.Mesh().AddBox(P(cx, 1.25f, 0.0f), {1.5f, 0.1f, (Z - T) * 2.0f}, Lit(glm::vec3(0.4f, 0.36f, 0.3f)));
    for (int i = 0; i < kTellers; ++i) { // a till for each teller, brass grilles between them
        const float z = TellerZ(i);
        if (i > 0) b.Mesh().AddBox(P(cx - 0.2f, 1.9f, z - 1.25f), {0.06f, 1.2f, 0.06f}, gold);
        b.Mesh().AddCylinder(Transform(P(cx + 0.2f, 1.33f, z + 0.6f), {0.35f, 0.06f, 0.35f}), 8, gold);
        b.Mesh().AddBox(P(cx + 0.3f, 1.34f, z - 0.5f), {0.4f, 0.08f, 0.3f}, Lit(glm::vec3(0.4f, 0.12f, 0.08f)));
        b.Mesh().AddBox(P(cx + 0.25f, 1.45f, z + 0.1f), {0.5f, 0.3f, 0.6f}, Lit(glm::vec3(0.3f, 0.18f, 0.09f))); // the till
    }
    b.Mesh().AddBox(P(cx - 0.2f, 2.5f, 0.0f), {0.08f, 0.08f, (Z - T) * 2.0f}, gold);
    {
        // The vault door: a great round of iron and brass set in the back wall, with its wheel.
        const glm::vec3 v = P(X - T - 0.05f, 2.6f, -3.0f);
        b.Mesh().AddCylinder(Transform(v, {2.0f * 2.2f, 0.3f, 2.0f * 2.2f}, 0.0f, 0.0f, kPi * 0.5f), 24, Lit(glm::vec3(0.22f, 0.22f, 0.24f)));
        b.Mesh().AddCylinder(Transform(v - glm::vec3(0.1f, 0.0f, 0.0f), {3.4f, 0.2f, 3.4f}, 0.0f, 0.0f, kPi * 0.5f), 24, gold);
        b.Mesh().AddCylinder(Transform(v - glm::vec3(0.2f, 0.0f, 0.0f), {3.0f, 0.2f, 3.0f}, 0.0f, 0.0f, kPi * 0.5f), 24, Lit(glm::vec3(0.26f, 0.26f, 0.28f)));
        for (int i = 0; i < 3; ++i) {
            const float a = kPi * static_cast<float>(i) / 3.0f;
            b.Mesh().AddBox(Transform(v - glm::vec3(0.35f, 0.0f, 0.0f), {0.08f, 1.5f, 0.1f}, 0.0f, a, 0.0f), gold);
        }
        b.Mesh().AddSphere(Transform(v - glm::vec3(0.4f, 0.0f, 0.0f), glm::vec3(0.25f)), 4, 6, gold);
    }
    // Chests and strongboxes behind the counter.
    for (int i = 0; i < 4; ++i) b.Crate(P(X - 1.6f, 0.0f, 2.5f + i * 1.3f), 0.8f);
    // Chandeliers, benches for those waiting, plants in brass pots, a rug to the counter.
    for (const float x : {-6.0f, 2.0f}) {
        const glm::vec3 ch = P(x, kWall - 2.2f, 0.0f);
        b.Beam(ch, ch + glm::vec3(0.0f, 2.1f, 0.0f), 0.04f, gold);
        b.Mesh().AddCylinder(Transform(ch, {1.8f, 0.12f, 1.8f}), 12, gold);
        for (int i = 0; i < 6; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
            b.Mesh().AddBox(ch + glm::vec3(std::cos(a) * 0.8f, 0.2f, std::sin(a) * 0.8f), {0.08f, 0.25f, 0.08f}, Glow(glm::vec3(2.6f, 1.6f, 0.6f)));
        }
        b.WarmLight(ch - glm::vec3(0.0f, 0.4f, 0.0f), 1.1f, 14.0f);
    }
    for (const float side : {-1.0f, 1.0f}) {
        for (const float x : {-7.5f, -2.5f}) {
            b.Mesh().AddBox(P(x, 0.45f, side * (Z - T - 0.5f)), {2.4f, 0.1f, 0.5f}, wood);
            b.Mesh().AddBox(P(x, 0.8f, side * (Z - T - 0.2f)), {2.4f, 0.6f, 0.08f}, wood);
            b.Collision().AddBox(P(x, 0.45f, side * (Z - T - 0.45f)), {2.4f, 0.9f, 0.6f});
        }
        const glm::vec3 pot = P(-X + T + 0.6f, 0.0f, side * (Z - T - 0.6f));
        b.Mesh().AddCylinder(Transform(pot + glm::vec3(0.0f, 0.35f, 0.0f), {0.7f, 0.7f, 0.7f}), 10, gold);
        b.Bush(pot + glm::vec3(0.0f, 0.7f, 0.0f), 0.6f);
    }
    b.Mesh().AddBox(P(-4.0f, 0.09f, 0.0f), {13.0f, 0.04f, 2.6f}, Lit(glm::vec3(0.36f, 0.05f, 0.05f)));
    b.Mesh().AddBox(P(-4.0f, 0.1f, 0.0f), {12.4f, 0.04f, 2.0f}, Lit(glm::vec3(0.5f, 0.1f, 0.06f)));
}

void Table(PropBuilder& b, glm::vec3 at, float yaw)
{
    const glm::vec4 wood = Lit(glm::vec3(0.26f, 0.16f, 0.08f));
    b.Mesh().AddBox(Transform(at + glm::vec3(0.0f, 0.78f, 0.0f), {2.2f, 0.1f, 0.9f}, yaw), wood);
    for (const float sx : {-0.9f, 0.9f}) {
        const glm::vec3 leg = at + glm::vec3(std::cos(yaw) * sx, 0.38f, -std::sin(yaw) * sx);
        b.Mesh().AddBox(Transform(leg, {0.12f, 0.76f, 0.7f}, yaw), wood);
    }
    for (const float side : {-0.85f, 0.85f}) {
        const glm::vec3 bench = at + glm::vec3(std::sin(yaw) * side, 0.45f, std::cos(yaw) * side);
        b.Mesh().AddBox(Transform(bench, {2.0f, 0.08f, 0.32f}, yaw), wood);
        b.Mesh().AddBox(Transform(bench - glm::vec3(0.0f, 0.22f, 0.0f), {1.7f, 0.44f, 0.08f}, yaw), wood);
    }
    b.Collision().AddBox(at + glm::vec3(0.0f, 0.4f, 0.0f), {2.2f, 0.8f, 2.4f}, yaw);
    // Tankards and a candle.
    b.Mesh().AddCylinder(Transform(at + glm::vec3(0.4f, 0.93f, 0.1f), {0.16f, 0.2f, 0.16f}), 6, Lit(glm::vec3(0.4f, 0.32f, 0.22f)));
    b.Mesh().AddCylinder(Transform(at + glm::vec3(-0.5f, 0.93f, -0.15f), {0.16f, 0.2f, 0.16f}), 6, Lit(glm::vec3(0.4f, 0.32f, 0.22f)));
    b.Mesh().AddBox(at + glm::vec3(0.0f, 0.92f, 0.0f), {0.07f, 0.2f, 0.07f}, Glow(glm::vec3(2.6f, 1.6f, 0.6f)));
}

// Kingsreach's graveyard: on the foot of the castle hill across the inner ring from the cathedral. A low stone wall,
// a lychgate facing the street, a gravel path up to a family tomb, rows of headstones, crosses, tomb chests and obelisks
// following the slope, yews in the corners.
void Graveyard(PropBuilder& b)
{
    using namespace mainland;
    const glm::vec2 out(std::cos(kCathedralAngle), std::sin(kCathedralAngle)), along(-out.y, out.x);
    const float face = std::atan2(out.x, out.y); // local +Z, towards the gate
    constexpr float HX = 17.0f, HZ = 9.0f;
    auto xz = [&](float x, float z) { return kGraveyard + along * x + out * z; };
    auto P = [&](float x, float z, float up = 0.0f) {
        const glm::vec2 p = xz(x, z);
        return glm::vec3(p.x, Ground(p.x, p.y) + up, p.y);
    };
    const glm::vec4 stone = Lit(glm::vec3(0.52f, 0.5f, 0.45f));
    const glm::vec4 coping = Lit(glm::vec3(0.62f, 0.6f, 0.54f));
    const glm::vec4 moss = Lit(glm::vec3(0.36f, 0.4f, 0.3f));
    const glm::vec4 gravel = Lit(glm::vec3(0.5f, 0.46f, 0.4f));
    const glm::vec4 wood = b.WoodColor();

    // The wall, in short lengths that step with the ground; a gap at the gate.
    auto wallRun = [&](glm::vec2 a, glm::vec2 c, bool gate) {
        const int n = static_cast<int>(std::ceil(glm::length(c - a) / 2.0f));
        for (int i = 0; i < n; ++i) {
            const glm::vec2 m = a + (c - a) * ((i + 0.5f) / n);
            if (gate && std::abs(m.x) < 2.0f) continue;
            const float len = glm::length(c - a) / n + 0.08f;
            const bool runsX = std::abs(c.x - a.x) > 0.1f;
            const float yaw = face + (runsX ? kPi * 0.5f : 0.0f);
            const glm::vec3 base = P(m.x, m.y);
            b.SolidBox(base + glm::vec3(0.0f, 0.45f, 0.0f), {0.55f, 1.3f, len}, b.Chance(0.25f) ? moss : stone, yaw);
            b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 1.15f, 0.0f), {0.75f, 0.12f, len}, yaw), coping);
        }
    };
    wallRun({-HX, HZ}, {HX, HZ}, true);
    wallRun({-HX, -HZ}, {HX, -HZ}, false);
    wallRun({-HX, -HZ}, {-HX, HZ}, false);
    wallRun({HX, -HZ}, {HX, HZ}, false);
    for (const float x : {-HX, HX}) for (const float z : {-HZ, HZ}) b.SolidBox(P(x, z, 0.6f), {0.9f, 1.6f, 0.9f}, coping, face);

    // The lychgate: four posts and a little pitched roof over the way in, lanterns either side.
    for (const float x : {-1.6f, 1.6f}) {
        for (const float z : {HZ - 0.7f, HZ + 0.7f}) b.Beam(P(x, z, -0.2f), P(x, z, 2.6f), 0.2f, wood);
        b.Lantern(P(x * 1.9f, HZ + 1.6f), 2.6f, true);
    }
    const glm::vec3 gate = P(0.0f, HZ);
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec2 o = out * (side * 0.75f);
        b.Mesh().AddBox(Transform(gate + glm::vec3(o.x, 3.0f, o.y), {4.4f, 0.14f, 1.9f}, face, side * 0.55f),
            Lit(glm::vec3(0.22f, 0.2f, 0.2f)));
    }
    b.Mesh().AddBox(Transform(gate + glm::vec3(0.0f, 2.55f, 0.0f), {3.6f, 0.2f, 0.25f}, face), wood);

    // The gravel path from the street up through the gate to the tomb, and a cross path.
    for (float z = -5.0f; z < 15.0f; z += 0.9f) b.Mesh().AddBox(Transform(P(0.0f, z, 0.04f), {2.2f, 0.08f, 1.0f}, face), gravel);
    for (float x = -HX + 1.5f; x < HX - 1.0f; x += 0.9f) {
        if (std::abs(x) > 1.0f) b.Mesh().AddBox(Transform(P(x, 1.0f, 0.04f), {1.0f, 0.08f, 1.6f}, face), gravel);
    }

    // The family tomb at the top: a stone house with a pitched roof, columns at its door.
    {
        const glm::vec3 t = P(0.0f, -6.2f);
        b.SolidBox(t + glm::vec3(0.0f, 1.6f, 0.0f), {5.0f, 3.6f, 3.6f}, stone, face);
        b.SolidBox(t + glm::vec3(0.0f, 0.2f, 0.0f), {5.8f, 0.6f, 4.4f}, coping, face);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec2 o = out * (side * 1.0f);
            b.Mesh().AddBox(Transform(t + glm::vec3(o.x, 4.05f, o.y), {5.6f, 0.25f, 2.4f}, face, side * 0.5f), coping);
        }
        const glm::vec2 front = out * 1.85f;
        b.Mesh().AddBox(Transform(t + glm::vec3(front.x, 1.3f, front.y), {1.4f, 2.4f, 0.1f}, face), Lit(glm::vec3(0.12f, 0.1f, 0.09f)));
        for (const float x : {-1.6f, 1.6f}) {
            const glm::vec2 c = along * x + out * 2.1f;
            b.Mesh().AddCylinder(Transform(t + glm::vec3(c.x, 1.7f, c.y), {0.45f, 3.4f, 0.45f}), 8, coping);
        }
        b.Statue(P(0.0f, -3.4f), face, 1.6f);
    }

    // The graves in rows, facing the gate; older and more crooked towards the back.
    for (float z = -3.0f; z <= HZ - 2.2f; z += 2.4f) {
        if (std::abs(z - 1.0f) < 1.3f) continue; // the cross path
        for (float x = -HX + 1.6f; x <= HX - 1.4f; x += 2.0f) {
            if (std::abs(x) < 2.0f || (z < -1.0f && std::abs(x) < 4.5f) || !b.Chance(0.86f)) continue;
            const float jx = x + b.R(-0.25f, 0.25f), jz = z + b.R(-0.2f, 0.2f);
            const glm::vec3 g = P(jx, jz);
            const float yaw = face + b.R(-0.08f, 0.08f);
            const float kind = b.R(0.0f, 1.0f);
            if (kind < 0.55f) {
                b.Gravestone(g, yaw);
            } else if (kind < 0.75f) { // a stone cross
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 0.75f, 0.0f), {0.18f, 1.5f, 0.18f}, yaw, 0.0f, b.R(-0.06f, 0.06f)), coping);
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.1f, 0.0f), {0.8f, 0.16f, 0.18f}, yaw), coping);
                b.Collision().AddBox(g + glm::vec3(0.0f, 0.75f, 0.0f), {0.4f, 1.5f, 0.4f}, yaw);
                const glm::vec2 m = out * 0.9f;
                b.Mesh().AddBox(Transform(g + glm::vec3(m.x, 0.05f, m.y), {0.8f, 0.2f, 1.6f}, yaw), Lit(glm::vec3(0.09f, 0.08f, 0.06f)));
            } else if (kind < 0.92f) { // a tomb chest
                const glm::vec2 m = out * 0.6f;
                const glm::vec3 c = g + glm::vec3(m.x, 0.0f, m.y);
                b.SolidBox(c + glm::vec3(0.0f, 0.35f, 0.0f), {0.9f, 0.8f, 1.9f}, b.Chance(0.4f) ? moss : stone, yaw);
                b.Mesh().AddBox(Transform(c + glm::vec3(0.0f, 0.8f, 0.0f), {1.05f, 0.12f, 2.05f}, yaw), coping);
            } else { // an obelisk
                b.SolidBox(g + glm::vec3(0.0f, 0.25f, 0.0f), {0.8f, 0.5f, 0.8f}, coping, yaw);
                b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.4f, 0.0f), {0.4f, 1.9f, 0.4f}, yaw), stone);
                b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 2.6f, 0.0f), {0.5f, 0.5f, 0.5f}), 4, stone);
                b.Collision().AddBox(g + glm::vec3(0.0f, 1.2f, 0.0f), {0.5f, 2.4f, 0.5f}, yaw);
            }
            if (b.Chance(0.25f)) b.Bush(P(jx + 0.6f, jz + 0.3f), 0.35f);
        }
    }

    // Yews in the corners, a bench by the cross path.
    for (const float x : {-HX + 2.0f, HX - 2.0f}) for (const float z : {-HZ + 2.0f, HZ - 2.0f}) b.PineTree(P(x, z), b.R(6.0f, 8.0f));
    city::Bench(b, P(-3.5f, 1.0f), face + kPi * 0.5f);
    city::Bench(b, P(3.5f, 1.0f), face - kPi * 0.5f);
}

// Brightwater: the square and its market, the tavern, houses down the streets, the forge, the chapel and the fields.
void BuildVillage(PropBuilder& b)
{
    using namespace mainland;
    auto at = [&](float x, float z) { return glm::vec3(kVillage.x + x, Ground(kVillage.x + x, kVillage.y + z), kVillage.y + z); };
    auto facing = [](glm::vec2 from, glm::vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); };

    // The square: cobbles about the well, market stalls on its south side.
    b.Mesh().AddDisc(at(0.0f, 0.0f) + glm::vec3(0.0f, 0.03f, 0.0f), 13.5f, 28, Lit(glm::vec3(0.24f, 0.22f, 0.19f)));
    for (int i = 0; i < 140; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * 13.0f;
        b.Mesh().AddBox(at(std::cos(a) * d, std::sin(a) * d) + glm::vec3(0.0f, 0.05f, 0.0f), {b.R(0.5f, 0.9f), 0.05f, b.R(0.5f, 0.9f)},
            Lit(glm::vec3(0.3f, 0.28f, 0.24f) * b.R(0.8f, 1.15f)), b.R(0.0f, kPi));
    }
    b.Well(at(0.0f, 0.0f));
    for (const glm::vec2 s : {glm::vec2(-9.0f, -4.0f), glm::vec2(-5.0f, -9.0f), glm::vec2(5.0f, -9.0f), glm::vec2(9.0f, -4.0f)}) {
        b.MarketStall(at(s.x, s.y), facing(s, {0.0f, 0.0f}), false);
        b.Crate(at(s.x * 1.2f + 1.0f, s.y * 1.2f), 0.6f);
    }

    // The Gilded Flagon on the north side, tables out in front, Bram's cooking fire.
    Tavern(b, kVillage + glm::vec2(0.0f, 27.0f), Ground(kVillage.x, kVillage.y + 27.0f));
    for (const glm::vec2 t : {glm::vec2(7.0f, 10.0f), glm::vec2(12.0f, 8.0f), glm::vec2(-6.0f, 10.0f), glm::vec2(9.5f, 14.0f)}) {
        Table(b, at(t.x, t.y), b.R(-0.3f, 0.3f));
    }
    b.Fire(at(-12.0f, 11.4f), 0.8f, 10.0f);
    b.Beam(at(-13.0f, 11.4f), at(-13.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), 0.07f, b.WoodColor());
    b.Beam(at(-11.0f, 11.4f), at(-11.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), 0.07f, b.WoodColor());
    b.Mesh().AddBox(at(-12.0f, 11.4f) + glm::vec3(0.0f, 0.75f, 0.0f), {0.5f, 0.55f, 0.5f}, Lit(glm::vec3(0.1f, 0.1f, 0.1f))); // the pot
    b.Beam(at(-13.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), at(-11.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), 0.06f, b.WoodColor());

    // Houses down both sides of the streets, doors to the street, and a few more about the tavern and the road in.
    auto house = [&](glm::vec2 p, glm::vec2 street) {
        b.House(at(p.x, p.y), facing(p, street), b.R(5.5f, 7.0f), b.R(4.8f, 5.6f), PropBuilder::HouseState::Intact);
    };
    for (const float z : {-24.0f, -38.0f, -52.0f}) {
        house({-10.0f, z}, {0.0f, z});
        house({10.0f, z}, {0.0f, z});
    }
    for (const float x : {-26.0f, -40.0f, -54.0f}) {
        house({x, -10.0f}, {x, 0.0f});
        house({x, 10.0f}, {x, 0.0f});
    }
    house({-26.0f, 28.0f}, {-14.0f, 20.0f});
    house({28.0f, 31.0f}, {14.0f, 22.0f});
    house({24.0f, -28.0f}, {12.0f, -22.0f});
    // The bank, across the square's west side from the street, beside the tavern.
    Bank(b, kVillage + kBankAt, Ground(kVillage.x + kBankAt.x, kVillage.y + kBankAt.y));
    // And the cottages out round the edges: behind the tavern, and beyond the streets.
    for (const glm::vec4 h : {glm::vec4(-12.0f, 47.0f, -12.0f, 38.0f), glm::vec4(12.0f, 47.0f, 12.0f, 38.0f), glm::vec4(-30.0f, 44.0f, -20.0f, 38.0f),
             glm::vec4(31.0f, 45.0f, 20.0f, 38.0f), glm::vec4(-24.0f, -26.0f, -24.0f, -12.0f), glm::vec4(-26.0f, -40.0f, -10.0f, -40.0f),
             glm::vec4(24.0f, -42.0f, 10.0f, -42.0f), glm::vec4(40.0f, -14.0f, 26.0f, -14.0f), glm::vec4(-68.0f, -10.0f, -60.0f, 0.0f),
             glm::vec4(-12.0f, -64.0f, 0.0f, -64.0f)}) {
        house({h.x, h.y}, {h.z, h.w});
    }

    // The forge, beside the tavern: the furnace, an anvil, the smith's woodpile.
    b.Smelter(at(26.0f, 19.0f), facing({26.0f, 19.0f}, {20.0f, 12.0f}));
    b.SolidBox(at(24.6f, 16.6f) + glm::vec3(0.0f, 0.4f, 0.0f), {0.9f, 0.8f, 0.5f}, Lit(glm::vec3(0.12f, 0.12f, 0.13f)), 0.6f);
    b.Woodpile(at(29.5f, 16.0f), 0.3f);

    // The chapel at the end of the east street, facing back down it.
    b.Chapel(at(-60.0f, 30.0f), kPi);
    for (int i = 0; i < 6; ++i) b.Gravestone(at(-66.0f + (i % 3) * 2.0f, 39.0f + (i / 3) * 2.2f), kPi + b.R(-0.15f, 0.15f));

    // Fields to the south-east, a scarecrow and haystacks; the woodcutter's yard on the road in.
    b.CropRows(at(-58.0f, -52.0f), 0.0f, 14.0f, 12.0f);
    b.Scarecrow(at(-51.0f, -46.0f));
    b.Haystack(at(-38.0f, -50.0f));
    b.Haystack(at(-36.0f, -46.5f));
    b.Fence(at(-59.0f, -53.0f), at(-43.0f, -53.0f), 0.0f);
    b.Fence(at(-59.0f, -53.0f), at(-59.0f, -39.0f), 0.0f);
    b.Woodpile(at(39.0f, -43.0f), 1.1f);
    b.Mesh().AddCylinder(Transform(at(37.0f, -41.5f) + glm::vec3(0.0f, 0.3f, 0.0f), {0.9f, 0.6f, 0.9f}), 8, b.WoodColor());

    // Lanterns along the streets and round the square, lit.
    for (int i = 0; i < 8; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f + 0.4f;
        if (std::sin(a) > 0.6f) continue; // not in front of the tavern
        b.Lantern(at(std::cos(a) * 14.5f, std::sin(a) * 14.5f), 2.6f, true);
    }
    for (float d = 20.0f; d < 64.0f; d += 14.0f) {
        b.Lantern(at(3.2f, -d), 2.6f, true);
        b.Lantern(at(-d, -3.2f), 2.6f, true);
    }
}

// A tall town house: a stone ground floor, a jettied upper storey of plaster and dark timbers, a steep roof with the
// gables filled in, lit windows and a door to the street. Centred on `g`, its front facing along yaw.
void TownHouse(PropBuilder& b, const glm::vec3& g, float yaw, float w, float d)
{
    // The town's random numbers are drawn here exactly as they always were (so everything after this house is laid out
    // as before); the finer detail draws from the house's own.
    static const glm::vec3 kPlaster[] = {{0.68f, 0.60f, 0.46f}, {0.64f, 0.52f, 0.33f}, {0.58f, 0.57f, 0.54f}, {0.63f, 0.48f, 0.41f}, {0.50f, 0.55f, 0.57f}};
    static const glm::vec3 kTiles[] = {{0.40f, 0.15f, 0.09f}, {0.10f, 0.15f, 0.32f}, {0.26f, 0.15f, 0.10f}, {0.34f, 0.12f, 0.08f}, {0.15f, 0.16f, 0.18f}};
    static const glm::vec3 kShutter[] = {{0.10f, 0.22f, 0.14f}, {0.32f, 0.08f, 0.06f}, {0.10f, 0.16f, 0.30f}, {0.25f, 0.17f, 0.08f}, {0.45f, 0.38f, 0.22f}};
    const glm::vec4 stone = Lit(glm::vec3(0.40f, 0.37f, 0.32f) * b.R(0.85f, 1.1f));
    const glm::vec4 plaster = Lit(kPlaster[static_cast<int>(b.R(0.0f, 4.99f))] * b.R(0.9f, 1.08f));
    const glm::vec3 tiles = kTiles[static_cast<int>(b.R(0.0f, 4.99f))] * b.R(0.85f, 1.1f);
    const glm::vec4 window = Glow(kWindow * b.R(0.45f, 0.75f));
    const bool tall = b.Chance(0.35f);
    const float kStone = 3.4f, kUpper = tall ? 9.4f : 6.6f, kRidge = kUpper + d * 0.95f;

    std::mt19937 rng(static_cast<unsigned>(std::abs(g.x * 193.0f + g.z * 59.0f)) * 2654435761u);
    parts::Frame f(b, g, yaw);
    parts::Trim t{f, rng};
    const glm::vec4 beam = Lit(glm::vec3(0.12f, 0.075f, 0.045f) * t.R(0.85f, 1.25f));
    const glm::vec4 shutter = Lit(kShutter[static_cast<int>(t.R(0.0f, 4.99f))] * t.R(0.85f, 1.1f));
    const glm::vec4 dark = Lit(glm::vec3(0.05f, 0.06f, 0.08f));
    const float J = 0.3f; // the upper floors jut out this far all round

    // The body: a stone ground floor on a footing, and the framed upper floors over it.
    b.SolidBox(f.P(0.0f, kStone * 0.5f - 0.4f, 0.0f), {w * 2.0f, kStone + 0.8f, d * 2.0f}, stone, yaw);
    f.Box(0.0f, 0.15f, 0.0f, {w * 2.0f + 0.12f, 0.5f, d * 2.0f + 0.12f}, Lit(glm::vec3(stone) * 0.8f));
    f.Box(0.0f, (kStone + kUpper) * 0.5f, 0.0f, {w * 2.0f + J * 2.0f, kUpper - kStone, d * 2.0f + J * 2.0f}, plaster);
    b.Collision().AddBox(f.P(0.0f, (kStone + kUpper) * 0.5f, 0.0f), {w * 2.0f + J * 2.0f, kUpper - kStone, d * 2.0f + J * 2.0f}, yaw);
    // Corner stones up the ground floor, long and short in turn.
    for (const float sx : {-1.0f, 1.0f}) {
        for (int k = 0; k < 6; ++k) {
            const float len = k % 2 == 0 ? 0.6f : 0.35f;
            const glm::vec4 q = Lit(glm::vec3(stone) * t.R(1.05f, 1.25f));
            f.Box(sx * (w - len * 0.5f), 0.4f + 0.5f * static_cast<float>(k) + 0.24f, d + 0.05f, {len, 0.46f, 0.08f}, q);
            f.Box(sx * (w + 0.05f), 0.4f + 0.5f * static_cast<float>(k) + 0.24f, d - len * 0.5f, {0.08f, 0.46f, len}, q);
        }
    }
    // Brackets under the jutting floor.
    for (float x = -w + 0.3f; x <= w - 0.2f; x += 2.0f) {
        for (const float z : {-d - 0.12f, d + 0.12f}) f.Box(x, kStone - 0.2f, z, {0.14f, 0.14f, 0.55f}, beam, 0.0f, z > 0.0f ? 0.6f : -0.6f);
    }

    // Timbers on the long faces: posts, a beam at each floor and the eaves, and braces in the bays without windows.
    const float face = d + J + 0.02f;
    std::vector<float> windowsAt;
    for (float x = -w + 1.4f; x < w - 0.8f; x += 2.6f) windowsAt.push_back(x);
    for (const float z : {-face, face}) {
        const float s = z > 0.0f ? 1.0f : -1.0f;
        for (float x = -w - 0.25f; x <= w + 0.3f; x += 2.0f) f.Box(x, (kStone + kUpper) * 0.5f, z, {0.22f, kUpper - kStone, 0.1f}, beam);
        f.Box(0.0f, kStone + 0.1f, z, {w * 2.0f + 0.7f, 0.26f, 0.12f}, beam);
        f.Box(0.0f, kUpper - 0.1f, z, {w * 2.0f + 0.7f, 0.22f, 0.12f}, beam);
        if (tall) f.Box(0.0f, kStone + 3.0f, z, {w * 2.0f + 0.7f, 0.22f, 0.12f}, beam);
        for (float x = -w - 0.25f; x + 2.0f <= w + 0.3f; x += 2.0f) {
            const float mid = x + 1.0f;
            bool clear = true;
            for (const float wx : windowsAt) clear = clear && std::abs(wx - mid) > 0.9f;
            if (!clear || !t.Chance(0.8f)) continue;
            const float y0 = kStone + 0.2f, y1 = (tall ? kStone + 2.9f : kUpper - 0.2f);
            const float len = std::sqrt(1.8f * 1.8f + (y1 - y0) * (y1 - y0));
            f.Box(mid, (y0 + y1) * 0.5f, z + s * 0.01f, {0.13f, len, 0.08f}, beam, 0.0f, 0.0f, std::atan2(1.8f, y1 - y0) * (t.Chance(0.5f) ? 1.0f : -1.0f));
        }
    }
    // The roof, ridge along its width, laid in courses of tiles, with framed windows in the gables.
    {
        parts::Trim r{f, rng};
        r.TiledRoof(w + J, d + J, kUpper, kRidge, tiles, plaster, beam, 0.6f);
    }
    {
        // Gables face ±X: build their windows in a frame turned to face that way.
        for (const float sx : {-1.0f, 1.0f}) {
            parts::Frame side = f;
            side.L = glm::rotate(glm::translate(f.L, glm::vec3(sx * (w + J), 0.0f, 0.0f)), sx * kPi * 0.5f, glm::vec3(0, 1, 0));
            side.yaw = yaw + sx * kPi * 0.5f;
            parts::Trim st{side, rng};
            st.Window(0.0f, kUpper + (kRidge - kUpper) * 0.35f, 0.04f, 0.7f, 0.9f, window, beam, stone, nullptr);
        }
    }
    if (b.Chance(0.7f)) {
        const float x = b.R(-w + 1.0f, w - 1.0f);
        f.Box(x, kRidge, d * 0.4f, {0.9f, 3.0f, 0.9f}, stone);
        f.Box(x, kRidge + 1.55f, d * 0.4f, {1.06f, 0.16f, 1.06f}, Lit(glm::vec3(stone) * 0.8f));
        for (const float px : {-0.2f, 0.2f}) {
            b.Mesh().AddCylinder(Transform(f.P(x + px, kRidge + 1.85f, d * 0.4f), {0.24f, 0.45f, 0.24f}, yaw), 8, Lit(glm::vec3(0.45f, 0.22f, 0.12f)));
        }
    }
    // Windows on each storey front and back; the door in the middle of the front, with a lamp beside it.
    for (const float side : {-1.0f, 1.0f}) {
        parts::Frame face2 = f;
        if (side < 0.0f) {
            face2.L = glm::rotate(f.L, kPi, glm::vec3(0, 1, 0));
            face2.yaw = yaw + kPi;
        }
        parts::Trim ft{face2, rng};
        for (float x = -w + 1.4f; x < w - 0.8f; x += 2.6f) {
            if (side > 0.0f && std::abs(x) < 1.0f) continue;
            const float lx = x * side; // the back is seen from behind, so its x runs the other way
            const bool lit0 = b.Chance(0.8f);
            ft.Window(lx, 1.9f, d + 0.04f, 0.9f, 1.2f, lit0 ? window : dark, beam, stone, &shutter);
            const bool lit1 = b.Chance(0.75f);
            ft.Window(lx, kStone + 1.6f, face + 0.02f, 0.9f, 1.3f, lit1 ? window : dark, beam, stone, nullptr);
            if (tall) {
                const bool lit2 = b.Chance(0.6f);
                ft.Window(lx, kStone + 4.4f, face + 0.02f, 0.8f, 1.2f, lit2 ? window : dark, beam, stone, nullptr);
            }
        }
    }
    t.Door(0.0f, d + 0.06f, Lit(glm::vec3(0.22f, 0.12f, 0.06f) * b.R(0.8f, 1.2f)), stone);
    f.Box(-0.95f, 2.45f, d + 0.2f, {0.04f, 0.04f, 0.35f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    f.Box(-0.95f, 2.27f, d + 0.35f, {0.22f, 0.3f, 0.22f}, Glow(glm::vec3(2.4f, 1.4f, 0.5f)));
    f.Box(-0.95f, 2.47f, d + 0.35f, {0.3f, 0.08f, 0.3f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    // Now and then a sign over the door, a barrel or a crate outside.
    if (b.Chance(0.3f)) {
        f.Box(1.3f, 3.0f, d + 0.9f, {0.08f, 0.7f, 1.0f}, Lit(glm::vec3(0.2f, 0.12f, 0.06f)));
        f.Box(1.3f, 3.0f, d + 0.9f, {0.12f, 0.35f, 0.5f}, Lit(kGold * b.R(0.6f, 1.1f)));
        f.Box(1.3f, 3.42f, d + 0.5f, {0.04f, 0.04f, 1.0f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    }
    if (b.Chance(0.35f)) b.Barrel(f.P(-w + 0.8f, 0.0f, d + 0.9f), false);
    if (b.Chance(0.25f)) b.Crate(f.P(w - 0.8f, 0.0f, d + 1.0f), 0.6f);
}

// The city wall: a ring of high stone with a walk and battlements, round towers along it, and a gatehouse with its
// portcullis raised and the royal banners at each of the four gates.
void CityWall(PropBuilder& b)
{
    using namespace mainland;
    constexpr float kHeight = 11.0f, kThick = 3.2f, kGateHalf = 4.5f;
    auto stone = [&] { return Lit(kLimestone * b.R(0.82f, 0.98f)); };
    auto nearGate = [&](glm::vec2 p, float margin) {
        for (const glm::vec2 g : kGates) {
            if (glm::distance(p, g) < margin) return true;
        }
        return false;
    };
    auto tower = [&](glm::vec2 at, float radius, float height) {
        const float y = Ground(at.x, at.y);
        b.Mesh().AddCylinder(Transform({at.x, y + height * 0.5f - 1.0f, at.y}, {radius * 2.0f, height + 2.0f, radius * 2.0f}), 16, stone());
        parts::TowerStonework(b, {at.x, y, at.y}, radius, height, kLimestone * 0.92f);
        b.Collision().AddCylinder(at, radius, y - 2.0f, y + height);
        b.Mesh().AddCylinder(Transform({at.x, y + height + 0.4f, at.y}, {radius * 2.3f, 0.8f, radius * 2.3f}), 16, stone());
        const float roof = radius * 2.0f;
        parts::ConeRoof(b, {at.x, y + height + 0.8f, at.y}, radius * 1.2f, roof, Lit(kRoof * b.R(0.9f, 1.1f)));
        const float top = y + height + 0.8f + roof;
        b.Beam({at.x, top, at.y}, {at.x, top + 2.4f, at.y}, 0.08f, Lit(kGold));
        b.Mesh().AddBox(Transform({at.x + 0.7f, top + 2.0f, at.y}, {1.4f, 0.6f, 0.05f}, b.R(-0.4f, 0.4f)), Lit(kRoyalBlue));
        for (int i = 0; i < 2; ++i) {
            const float a = b.R(0.0f, 2.0f * kPi);
            b.Mesh().AddBox(Transform({at.x + std::cos(a) * (radius - 0.02f), y + height * b.R(0.45f, 0.8f), at.y + std::sin(a) * (radius - 0.02f)}, {0.25f, 0.9f, 0.1f},
                std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f), Glow(kWindow * 0.6f));
        }
    };

    constexpr int kSegments = 132;
    for (int i = 0; i < kSegments; ++i) {
        const float a0 = 2.0f * kPi * static_cast<float>(i) / kSegments, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kSegments;
        const glm::vec2 p0 = kCity + glm::vec2(std::cos(a0), std::sin(a0)) * kWallRadius, p1 = kCity + glm::vec2(std::cos(a1), std::sin(a1)) * kWallRadius;
        const glm::vec2 mid = (p0 + p1) * 0.5f;
        if (nearGate(mid, kGateHalf + 4.5f)) continue;
        const glm::vec2 out = glm::normalize(mid - kCity);
        const float len = glm::distance(p0, p1) + 0.3f;
        const float yaw = std::atan2(-(p1 - p0).y, (p1 - p0).x);
        const float y = Ground(mid.x, mid.y);
        b.SolidBox({mid.x, y + kHeight * 0.5f - 1.5f, mid.y}, {len, kHeight + 3.0f, kThick}, stone(), yaw);
        b.Mesh().AddBox(Transform({mid.x + out.x * 0.15f, y + kHeight - 2.4f, mid.y + out.y * 0.15f}, {len, 0.35f, kThick + 0.3f}, yaw), stone());
        // A sloping footing, courses of stone up the face, corbels under the walk.
        const glm::vec3 shade = kLimestone * (0.74f + 0.04f * static_cast<float>(i % 3));
        b.Mesh().AddBox(Transform({mid.x, y + 0.3f, mid.y}, {len, 2.2f, kThick + 1.0f}, yaw), Lit(shade));
        for (int k = 1; k <= 3; ++k) b.Mesh().AddBox(Transform({mid.x, y + 2.2f * static_cast<float>(k), mid.y}, {len, 0.12f, kThick + 0.06f}, yaw), Lit(shade));
        for (const float t : {0.15f, 0.5f, 0.85f}) {
            const glm::vec2 p = glm::mix(p0, p1, t) + out * (kThick * 0.5f + 0.2f);
            b.Mesh().AddBox(Transform({p.x, y + kHeight - 2.95f, p.y}, {0.45f, 0.75f, 0.4f}, yaw), Lit(shade * 1.08f));
        }
        for (const float t : {0.25f, 0.75f}) {
            const glm::vec2 p = glm::mix(p0, p1, t) + out * (kThick * 0.5f - 0.3f);
            b.Mesh().AddBox(Transform({p.x, y + kHeight + 0.6f, p.y}, {1.1f, 1.2f, 0.6f}, yaw), stone());
            const glm::vec2 slit = glm::mix(p0, p1, t) + out * (kThick * 0.5f + 0.01f);
            b.Mesh().AddBox(Transform({slit.x, y + kHeight + 0.6f, slit.y}, {0.14f, 0.7f, 0.04f}, yaw), Lit(glm::vec3(0.03f, 0.03f, 0.035f)));
            b.Mesh().AddBox(Transform({p.x, y + kHeight + 1.25f, p.y}, {1.2f, 0.12f, 0.7f}, yaw), Lit(shade * 1.1f)); // a capstone
        }
        if (i % 11 == 5 && !nearGate(mid, 30.0f)) tower(mid, 4.4f, 16.0f);
    }
    for (const glm::vec2 g : kGates) {
        const glm::vec2 out = glm::normalize(g - kCity), along(-out.y, out.x);
        const float y = Ground(g.x, g.y);
        const float yaw = std::atan2(-along.y, along.x);
        for (const float side : {-1.0f, 1.0f}) {
            tower(g + along * (side * (kGateHalf + 3.4f)), 3.6f, 14.0f);
            const glm::vec3 top(g.x + along.x * side * (kGateHalf + 0.9f) + out.x * (kThick * 0.5f + 0.1f), y + 9.6f, g.y + along.y * side * (kGateHalf + 0.9f) + out.y * (kThick * 0.5f + 0.1f));
            b.Mesh().AddBox(Transform(top - glm::vec3(0.0f, 2.4f, 0.0f), {1.5f, 4.8f, 0.06f}, yaw), Lit(kRoyalBlue));
            b.Mesh().AddBox(Transform(top - glm::vec3(0.0f, 1.8f, 0.0f), {0.6f, 0.6f, 0.07f}, yaw, 0.0f, kPi * 0.25f), Lit(kGold));
            const glm::vec3 lamp(g.x + along.x * side * (kGateHalf + 0.6f) - out.x * 2.0f, y + 3.4f, g.y + along.y * side * (kGateHalf + 0.6f) - out.y * 2.0f);
            b.Mesh().AddBox(lamp, {0.3f, 0.45f, 0.3f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
            b.WarmLight(lamp, 0.9f, 10.0f);
        }
        // Over the gate: the passage between the towers, and the portcullis drawn up into it.
        b.SolidBox({g.x, y + 10.0f, g.y}, {kGateHalf * 2.0f + 1.0f, 5.0f, kThick + 0.6f}, stone(), yaw);
        for (float t = -kGateHalf + 0.5f; t < kGateHalf; t += 0.7f) {
            b.Mesh().AddBox(Transform({g.x + along.x * t + out.x * 0.4f, y + 8.2f, g.y + along.y * t + out.y * 0.4f}, {0.09f, 1.8f, 0.09f}, yaw), Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
        }
        for (float t = -kGateHalf + 1.0f; t < kGateHalf; t += 2.0f) {
            const glm::vec2 p = g + along * t + out * (kThick * 0.5f);
            b.Mesh().AddBox(Transform({p.x, y + 13.1f, p.y}, {1.1f, 1.2f, 0.6f}, yaw), stone());
        }
    }
}

// Kingsreach inside its walls: the great square about the stones, the avenues and ring streets lined with houses, and
// the city's wells, lamps, gardens, the armourer's forge and the pie stall.
void BuildCity(PropBuilder& b)
{
    using namespace mainland;
    auto at = [&](glm::vec2 p) { return glm::vec3(p.x, Ground(p.x, p.y), p.y); };
    auto facing = [](glm::vec2 from, glm::vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); };
    auto ringPoint = [](float r, float a) { return kCity + glm::vec2(std::cos(a), std::sin(a)) * r; };

    // The great square: cobbles about the stones, market stalls round it, and a statue of the first king by the hill road.
    b.Mesh().AddDisc(at(kArrival) + glm::vec3(0.0f, 0.03f, 0.0f), kSquareRadius, 40, Lit(glm::vec3(0.24f, 0.23f, 0.21f)));
    for (int i = 0; i < 260; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * (kSquareRadius - 0.5f);
        const glm::vec2 p = kArrival + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (d < 9.5f) continue;
        b.Mesh().AddBox(at(p) + glm::vec3(0.0f, 0.05f, 0.0f), {b.R(0.5f, 0.9f), 0.05f, b.R(0.5f, 0.9f)}, Lit(glm::vec3(0.3f, 0.29f, 0.26f) * b.R(0.8f, 1.15f)), b.R(0.0f, kPi));
    }
    for (const float deg : {30.0f, 150.0f, 210.0f, 330.0f}) {
        const float a = glm::radians(deg);
        const glm::vec2 p = kArrival + glm::vec2(std::cos(a), std::sin(a)) * 16.0f;
        b.MarketStall(at(p), facing(p, kArrival), false);
        b.Crate(at(kArrival + glm::vec2(std::cos(a + 0.18f), std::sin(a + 0.18f)) * 17.5f), 0.6f);
    }
    for (const float deg : {60.0f, 120.0f, 240.0f, 300.0f}) {
        const float a = glm::radians(deg);
        b.Lantern(at(kArrival + glm::vec2(std::cos(a), std::sin(a)) * 19.5f), 3.0f, true);
    }
    b.Statue(at(kArrival + glm::vec2(-15.0f, 12.0f)), facing(kArrival + glm::vec2(-15.0f, 12.0f), kArrival), 3.2f);

    // Places kept clear: the forge and the pie stall, the gates' mouths, the plazas, the park, the cathedral, the
    // barracks' quarter by the south gate.
    std::vector<std::pair<glm::vec2, float>> taken = {{{1290.0f, 50.0f}, 6.0f}, {{1156.0f, 191.0f}, 5.0f}};
    for (const glm::vec2 g : kGates) taken.push_back({g, 16.0f});
    for (const glm::vec2 p : kPlazas) taken.push_back({p, kPlazaRadius + 1.0f});
    taken.push_back({kPark, kParkRadius + 2.0f});
    const float cathedralYaw = std::atan2(-std::cos(kCathedralAngle), -std::sin(kCathedralAngle)); // its length along the ring
    const glm::vec2 along(-std::sin(kCathedralAngle), std::cos(kCathedralAngle)), outward(std::cos(kCathedralAngle), std::sin(kCathedralAngle));
    for (const float t : {-26.0f, -13.0f, 0.0f, 13.0f, 26.0f}) taken.push_back({kCathedral + along * t + outward * 2.0f, 14.0f});
    const glm::vec2 stables{1126.0f, -128.0f}, yard{1175.0f, -126.0f};
    taken.push_back({kVillage + glm::vec2(-60.0f, 30.0f), 20.0f}); // Brightwater Chapel and its graves
    taken.push_back({kGraveyard, 22.0f});
    taken.push_back({stables, 11.0f});
    taken.push_back({yard, 10.0f});
    auto free = [&](glm::vec2 p, float radius) {
        const float r = glm::distance(p, kCity);
        if (r < kHillRadius + 4.0f || r > kWallRadius - 12.0f) return false;
        if (StreetDistance(p.x, p.y) < 9.0f || PathDistance(p.x, p.y) < 9.0f || VillageRoadDistance(p.x, p.y) < 8.0f) return false;
        if (glm::distance(p, kVillage) < kVillageRadius + 6.0f || glm::distance(p, kArrival) < kSquareRadius + 10.0f) return false;
        for (const auto& [q, rq] : taken) {
            if (glm::distance(p, q) < radius + rq) return false;
        }
        return true;
    };
    // Each quarter builds its own way: the nobles' mansions in the north, the craftsmen's workshops and terraces in the
    // west, shops under awnings in the market quarter to the south, and plain houses and terraces everywhere else.
    enum class Quarter { Noble, Crafts, Market, Common };
    auto quarter = [&](glm::vec2 p) {
        const float a = glm::degrees(std::atan2(p.y - kCity.y, p.x - kCity.x));
        if (a > 55.0f && a < 125.0f) return Quarter::Noble;
        if (a > -35.0f && a < 35.0f) return Quarter::Crafts;
        if (a > -125.0f && a < -55.0f) return Quarter::Market;
        return Quarter::Common;
    };
    auto house = [&](glm::vec2 p, glm::vec2 street) {
        const float yaw = facing(p, street);
        const Quarter q = quarter(p);
        if (q == Quarter::Noble && b.Chance(0.55f)) {
            const glm::vec2 back = p + glm::normalize(p - street) * 3.0f; // set back behind its garden
            if (free(back, 8.5f)) {
                taken.push_back({back, 8.5f});
                city::Mansion(b, at(back), yaw, b.R(4.4f, 6.0f), b.R(3.4f, 4.4f));
                return;
            }
        }
        if (q == Quarter::Crafts && b.Chance(0.45f) && free(p, 7.5f)) {
            taken.push_back({p, 7.5f});
            city::Workshop(b, at(p), yaw);
            return;
        }
        if ((q == Quarter::Market && b.Chance(0.7f)) || (q != Quarter::Noble && b.Chance(0.3f))) {
            if (free(p, 7.0f)) {
                taken.push_back({p, 7.0f});
                city::RowHouses(b, at(p), yaw, 3, 3.2f, q == Quarter::Market);
                return;
            }
        }
        if (!free(p, 5.6f)) return;
        taken.push_back({p, 5.6f});
        if (q == Quarter::Noble || b.Chance(0.65f)) {
            TownHouse(b, at(p), yaw, b.R(3.2f, 4.4f), b.R(2.8f, 3.4f));
        } else {
            b.House(at(p), yaw, b.R(5.5f, 7.0f), b.R(4.8f, 5.6f), PropBuilder::HouseState::Intact);
        }
    };

    // The great buildings first.
    city::Cathedral(b, at(kCathedral), cathedralYaw);
    Graveyard(b);
    city::Stables(b, at(stables), facing(stables, {1150.0f, stables.y}));
    city::TrainingYard(b, at(yard), facing(yard, {1150.0f, yard.y}), 7.0f);
    // The plazas: a fountain in each, lamps and benches about it; market stalls in the southern one.
    for (const glm::vec2 plaza : kPlazas) {
        city::Fountain(b, at(plaza), 3.2f);
        for (int i = 0; i < 4; ++i) {
            const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(i);
            const glm::vec2 p = plaza + glm::vec2(std::cos(a), std::sin(a)) * 9.0f;
            b.Lantern(at(p), 3.0f, true);
            const glm::vec2 bench = plaza + glm::vec2(std::cos(a + 0.35f), std::sin(a + 0.35f)) * 6.2f;
            city::Bench(b, at(bench), facing(bench, plaza));
        }
    }
    for (const float deg : {20.0f, 160.0f, 200.0f, 340.0f}) {
        const float a = glm::radians(deg);
        const glm::vec2 p = kPlazas[0] + glm::vec2(std::cos(a), std::sin(a)) * 8.5f;
        b.MarketStall(at(p), facing(p, kPlazas[0]), false);
    }
    // The King's Garden: the pond, a bandstand, benches round the walk, trees about the edge, beds of flowers.
    city::Pond(b, kPond, kPondRadius, kPondLevel);
    city::Bandstand(b, at(kPark + glm::vec2(7.5f, -7.5f)));
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f + 0.3f;
        const glm::vec2 p = kPond + glm::vec2(std::cos(a), std::sin(a)) * (kPondRadius + 3.6f);
        if (glm::distance(p, kPark + glm::vec2(7.5f, -7.5f)) < 5.0f) continue;
        city::Bench(b, at(p), facing(p, kPond));
    }
    for (int i = 0; i < 16; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 16.0f + b.R(-0.1f, 0.1f);
        const glm::vec2 p = kPark + glm::vec2(std::cos(a), std::sin(a)) * (kParkRadius - b.R(1.0f, 2.5f));
        if (StreetDistance(p.x, p.y) < 5.0f) continue;
        if (i % 3 == 0) b.Bush(at(p), b.R(0.8f, 1.3f));
        else b.BroadleafTree(at(p), b.R(6.0f, 9.0f));
    }
    for (int i = 0; i < 70; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(kPondRadius + 5.0f, kParkRadius - 3.0f);
        const glm::vec2 p = kPark + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (glm::distance(p, kPond) < kPondRadius + 3.5f || glm::distance(p, kPark + glm::vec2(7.5f, -7.5f)) < 4.5f) continue;
        static const glm::vec3 kPetals[] = {{0.6f, 0.08f, 0.12f}, {0.65f, 0.5f, 0.08f}, {0.5f, 0.2f, 0.55f}, {0.7f, 0.65f, 0.6f}};
        b.Mesh().AddSphere(Transform(at(p) + glm::vec3(0.0f, 0.2f, 0.0f), glm::vec3(0.35f, 0.3f, 0.35f)), 3, 5, Lit(kPetals[i % 4]));
    }
    b.Statue(at(kPark + glm::vec2(-9.0f, -8.0f)), facing(kPark + glm::vec2(-9.0f, -8.0f), kPond), 2.6f);
    for (const float deg : {45.0f, 225.0f}) {
        const glm::vec2 p = kPond + glm::vec2(std::cos(glm::radians(deg)), std::sin(glm::radians(deg))) * (kPondRadius + 2.2f);
        b.Lantern(at(p), 2.8f, true);
    }

    // Along both sides of the avenues.
    for (const auto& avenue : kAvenues) {
        const glm::vec2 dir = glm::normalize(avenue[1] - avenue[0]), side(-dir.y, dir.x);
        const float len = glm::distance(avenue[0], avenue[1]);
        for (float t = 6.0f; t < len; t += 12.0f) {
            const glm::vec2 c = avenue[0] + dir * t;
            house(c + side * 10.0f, c);
            house(c - side * 10.0f, c);
        }
    }
    // Along the ring streets: the outer side of the inner ring (the hill is on its inner side), both sides of the outer.
    for (const glm::vec2 row : {glm::vec2(kInnerRing, 10.0f), glm::vec2(kOuterRing, -10.0f), glm::vec2(kOuterRing, 10.0f)}) {
        const float r = row.x + row.y;
        for (float a = 0.0f; a < 2.0f * kPi; a += 12.0f / r) house(ringPoint(r, a), ringPoint(row.x, a));
    }
    // And the back lanes between, facing whichever street is nearer.
    for (int i = 0; i < 2600; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = b.R(kHillRadius + 8.0f, kWallRadius - 13.0f);
        const float street = std::abs(r - kInnerRing) < std::abs(r - kOuterRing) ? kInnerRing : kOuterRing;
        house(ringPoint(r, a), ringPoint(street, a));
    }

    // The armourer's forge on the West Avenue, and Hob's pie stall on the North.
    b.Smelter(at({1290.0f, 49.5f}), facing({1290.0f, 49.5f}, {1290.0f, 40.0f}));
    b.SolidBox(at({1292.5f, 47.0f}) + glm::vec3(0.0f, 0.4f, 0.0f), {0.9f, 0.8f, 0.5f}, Lit(glm::vec3(0.12f, 0.12f, 0.13f)), 0.3f);
    b.Woodpile(at({1286.0f, 50.5f}), 0.0f);
    {
        const glm::vec3 fire = at({1156.0f, 191.6f});
        b.Fire(fire, 0.7f, 9.0f);
        b.Mesh().AddBox(fire + glm::vec3(0.0f, 0.7f, 0.0f), {0.5f, 0.5f, 0.5f}, Lit(glm::vec3(0.1f, 0.1f, 0.1f)));
        b.MarketStall(at({1159.5f, 193.0f}), facing({1159.5f, 193.0f}, {1150.0f, 193.0f}), false);
    }

    // Lamps all along the streets.
    for (const auto& avenue : kAvenues) {
        const glm::vec2 dir = glm::normalize(avenue[1] - avenue[0]), side(-dir.y, dir.x);
        float along = 8.0f;
        const float len = glm::distance(avenue[0], avenue[1]);
        for (int s = 1; along < len - 20.0f; along += 18.0f, s = -s) {
            const glm::vec2 p = avenue[0] + dir * along + side * (3.9f * static_cast<float>(s));
            if (glm::distance(p, kCity) > kWallRadius) continue;
            bool nearPlaza = false;
            for (const glm::vec2 plaza : kPlazas) nearPlaza = nearPlaza || glm::distance(p, plaza) < kPlazaRadius + 1.0f;
            if (!nearPlaza) b.Lantern(at(p), 2.8f, true);
        }
    }
    for (const float r : {kInnerRing + 3.9f, kOuterRing + 3.9f}) {
        for (float a = 0.1f; a < 2.0f * kPi; a += 26.0f / r) {
            const glm::vec2 p = ringPoint(r, a);
            if (glm::distance(p, kVillage) < kVillageRadius || glm::distance(p, kArrival) < kSquareRadius + 2.0f || StreetDistance(p.x, p.y) < 0.0f) continue;
            b.Lantern(at(p), 2.8f, true);
        }
    }
    // In the gaps: trees and bushes, now and then a well, a cart, barrels, a cat's-cradle of washing lines.
    for (int i = 0; i < 320; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = b.R(kHillRadius + 6.0f, kWallRadius - 6.0f);
        const glm::vec2 p = ringPoint(r, a);
        if (!free(p, 3.0f) && !(r > kWallRadius - 12.0f && StreetDistance(p.x, p.y) > 6.0f && glm::distance(p, kVillage) > kVillageRadius + 6.0f)) continue;
        bool clear = true;
        for (const auto& [q, rq] : taken) clear = clear && glm::distance(p, q) > rq + 2.5f;
        if (!clear || StreetDistance(p.x, p.y) < 6.0f) continue;
        taken.push_back({p, 2.5f});
        const Quarter q = quarter(p);
        if (b.Chance(q == Quarter::Noble ? 0.75f : 0.45f)) {
            b.BroadleafTree(at(p), b.R(5.0f, 8.0f));
        } else if (b.Chance(0.12f)) {
            b.Well(at(p));
        } else if (b.Chance(0.12f) && q != Quarter::Noble) {
            b.Cart(at(p), b.R(0.0f, 2.0f * kPi), 0.0f, false);
        } else if (b.Chance(0.2f) && q != Quarter::Noble) {
            const glm::vec3 g = at(p);
            const float yaw = b.R(0.0f, kPi);
            const glm::vec3 d(std::cos(yaw) * 2.2f, 0.0f, std::sin(yaw) * 2.2f);
            b.Beam(g - d, g - d + glm::vec3(0.0f, 2.2f, 0.0f), 0.08f, Lit(glm::vec3(0.25f, 0.16f, 0.08f)));
            b.Beam(g + d, g + d + glm::vec3(0.0f, 2.2f, 0.0f), 0.08f, Lit(glm::vec3(0.25f, 0.16f, 0.08f)));
            for (int k = 0; k < 4; ++k) {
                static const glm::vec3 kCloth[] = {{0.6f, 0.58f, 0.5f}, {0.35f, 0.15f, 0.12f}, {0.15f, 0.22f, 0.4f}, {0.5f, 0.45f, 0.25f}};
                const glm::vec3 c = g + d * (-0.7f + 0.47f * static_cast<float>(k)) + glm::vec3(0.0f, 1.65f, 0.0f);
                b.Mesh().AddBox(Transform(c, {0.6f, 0.7f, 0.03f}, std::atan2(d.x, d.z) + kPi * 0.5f), Lit(kCloth[(k + i) % 4]));
            }
        } else if (b.Chance(0.5f)) {
            b.Bush(at(p), b.R(0.7f, 1.3f));
        } else {
            b.Barrel(at(p), b.Chance(0.2f));
        }
    }
}

// Outside the walls: the Silverrun with its bridge and watermill, the farms and windmills in the patchwork of fields
// north and south of the city, orchards, and the boulders of the crags.
const glm::vec2 kWindmills[] = {{1104.0f, 262.0f}, {1196.0f, -186.0f}};
const glm::vec2 kMill{1366.0f, 76.0f};

void BuildCountryside(PropBuilder& b)
{
    using namespace mainland;
    auto at = [&](glm::vec2 p) { return glm::vec3(p.x, Ground(p.x, p.y), p.y); };

    // The river, the bridge carrying the West Avenue over it, and the mill on its city bank.
    city::River(b, kRiver, static_cast<int>(std::size(kRiver)), kRiverHalfWidth, kRiverLevel);
    {
        float crossing = kRiver[3].x;
        for (std::size_t i = 0; i + 1 < std::size(kRiver); ++i) {
            const glm::vec2 a = kRiver[i], c = kRiver[i + 1];
            if ((a.y - 40.0f) * (c.y - 40.0f) <= 0.0f) crossing = a.x + (c.x - a.x) * (40.0f - a.y) / (c.y - a.y);
        }
        const glm::vec2 from(crossing - kRiverHalfWidth - 4.5f, 40.0f), to(crossing + kRiverHalfWidth + 4.5f, 40.0f);
        city::StoneBridge(b, at(from), at(to), 6.0f, kRiverLevel);
    }
    city::Watermill(b, at(kMill), 0.0f, kRiverLevel);

    // The windmills, each with a cart and sacks at its door.
    for (const glm::vec2 m : kWindmills) {
        const float yaw = std::atan2(kCity.x - m.x, kCity.y - m.y);
        city::Windmill(b, at(m), yaw);
        b.Cart(at(m + glm::vec2(std::sin(yaw), std::cos(yaw)) * 6.0f + glm::vec2(std::cos(yaw), -std::sin(yaw)) * 3.0f), yaw + 1.2f, 0.0f, false);
        for (int i = 0; i < 4; ++i) b.Mesh().AddSphere(Transform(at(m + glm::vec2(std::sin(yaw), std::cos(yaw)) * 4.4f + glm::vec2(b.R(-1.5f, 1.5f), b.R(-0.6f, 0.6f))) + glm::vec3(0, 0.35f, 0),
            {0.6f, 0.7f, 0.5f}), 3, 6, Lit(glm::vec3(0.55f, 0.5f, 0.4f)));
    }

    // The fields: haystacks and scarecrows in the crops, orchards in rows on the fallow ones, a farmstead here and there.
    std::vector<glm::vec2> farms;
    for (int i = 0; i < 9000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        glm::vec2 local;
        const int field = FieldAt(p.x, p.y, &local);
        if (field == 0 || glm::distance(p, kWindmills[0]) < 9.0f || glm::distance(p, kWindmills[1]) < 9.0f) continue;
        if (local.x < 2.5f || local.y < 2.5f || local.x > 32.0f || local.y > 20.0f) continue;
        if (field == 1 && b.Chance(0.012f)) b.Haystack(at(p));
        else if (field == 2 && b.Chance(0.004f)) b.Scarecrow(at(p));
        else if (field == 3 && b.Chance(0.0015f)) {
            bool near = false;
            for (const glm::vec2 f : farms) near = near || glm::distance(f, p) < 60.0f;
            if (near) continue;
            farms.push_back(p);
            const float yaw = b.R(0.0f, 2.0f * kPi);
            b.House(at(p), yaw, b.R(5.5f, 7.0f), b.R(4.8f, 5.6f), PropBuilder::HouseState::Intact);
            b.Woodpile(at(p + glm::vec2(std::cos(yaw), -std::sin(yaw)) * 6.5f), yaw);
            b.Haystack(at(p + glm::vec2(std::sin(yaw), std::cos(yaw)) * -7.0f));
        }
    }
    // Orchards, laid out properly: every fallow field near the walls is planted in rows.
    for (float x = kCenter.x - kLandRadius; x < kCenter.x + kLandRadius; x += 6.5f) {
        for (float z = kCenter.y - kLandRadius; z < kCenter.y + kLandRadius; z += 6.5f) {
            glm::vec2 local;
            const glm::vec2 p(x + b.R(-0.4f, 0.4f), z + b.R(-0.4f, 0.4f));
            if (FieldAt(p.x, p.y, &local) != 4 || local.x < 3.0f || local.y < 3.0f || local.x > 31.0f || local.y > 19.0f) continue;
            if (glm::distance(p, kCity) > kWallRadius + 60.0f) continue;
            bool byFarm = false;
            for (const glm::vec2 f : farms) byFarm = byFarm || glm::distance(f, p) < 9.0f;
            if (!byFarm) b.BroadleafTree(at(p), b.R(3.5f, 5.2f));
        }
    }

    // The crags: boulders and broken rock among the pines.
    for (int i = 0; i < 260; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kCragsRadius;
        const glm::vec2 p = kCrags + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (CoastDistance(p.x, p.y) < 6.0f || StreetDistance(p.x, p.y) < 4.0f) continue;
        const float size = b.R(0.8f, 1.0f) * (d < kCragsRadius * 0.6f ? b.R(1.5f, 4.5f) : b.R(0.6f, 2.0f));
        // The rogues have cleared their camp (hidden, not skipped, so everything after it stays where it was).
        const bool cleared = rogues::Clears(p, size * 0.6f);
        const auto rock = [&] { b.Rock(at(p) + glm::vec3(0.0f, size * 0.2f, 0.0f), size, 0.0f, size > 1.5f && !cleared); };
        if (cleared) b.Hidden(rock);
        else rock();
    }
}

} // namespace

// =============================================================================================
// King Vedrick's castle
// =============================================================================================

void PropBuilder::RoyalCastle(glm::vec2 c, float g)
{
    auto P = [&](float x, float y, float z) { return glm::vec3(c.x + x, g + y, c.y + z); };
    auto stone = [&] { return Lit(kLimestone * R(0.9f, 1.06f)); };
    constexpr float H = mainland::kCastleHalfSize;
    constexpr float kWallHeight = 9.0f, kThick = 2.2f, kGate = 3.2f; // the gate: half its width

    // A stretch of curtain wall from a to b (local XZ), with walk, crenellations on the outside and a string course.
    auto wall = [&](glm::vec2 a, glm::vec2 b, glm::vec2 out) {
        const glm::vec2 mid = (a + b) * 0.5f;
        const float len = glm::distance(a, b);
        const float yaw = std::atan2(-(b - a).y, (b - a).x);
        SolidBox(P(mid.x, kWallHeight * 0.5f - 0.5f, mid.y), {len, kWallHeight + 1.0f, kThick}, stone(), yaw);
        m_mb.AddBox(Transform(P(mid.x + out.x * 0.15f, kWallHeight - 2.2f, mid.y + out.y * 0.15f), {len, 0.35f, kThick + 0.3f}, yaw), stone());
        const glm::vec3 shade = kLimestone * 0.78f;
        m_mb.AddBox(Transform(P(mid.x, 0.3f, mid.y), {len, 2.0f, kThick + 0.9f}, yaw), Lit(shade));
        for (int k = 1; k <= 3; ++k) m_mb.AddBox(Transform(P(mid.x, 2.1f * static_cast<float>(k), mid.y), {len, 0.12f, kThick + 0.06f}, yaw), Lit(shade));
        const glm::vec2 dir = (b - a) / len;
        for (float t = 1.0f; t < len - 0.5f; t += 2.0f) {
            const glm::vec2 p = a + dir * t + out * (kThick * 0.5f - 0.3f);
            m_mb.AddBox(Transform(P(p.x, kWallHeight + 0.6f, p.y), {1.0f, 1.2f, 0.6f}, yaw), stone());
            m_mb.AddBox(Transform(P(p.x, kWallHeight + 1.25f, p.y), {1.1f, 0.12f, 0.7f}, yaw), Lit(shade * 1.15f));
            const glm::vec2 slit = a + dir * t + out * (kThick * 0.5f + 0.01f);
            m_mb.AddBox(Transform(P(slit.x, kWallHeight + 0.6f, slit.y), {0.14f, 0.7f, 0.04f}, yaw), Lit(glm::vec3(0.03f, 0.03f, 0.035f)));
            const glm::vec2 corbel = a + dir * t + out * (kThick * 0.5f + 0.2f);
            m_mb.AddBox(Transform(P(corbel.x, kWallHeight - 2.75f, corbel.y), {0.45f, 0.7f, 0.4f}, yaw), Lit(shade * 1.08f));
        }
    };
    wall({-H, H}, {H, H}, {0.0f, 1.0f});
    wall({-H, -H}, {-H, H}, {-1.0f, 0.0f});
    wall({H, -H}, {H, H}, {1.0f, 0.0f});
    wall({-H, -H}, {-kGate, -H}, {0.0f, -1.0f});
    wall({kGate, -H}, {H, -H}, {0.0f, -1.0f});

    // A round tower with a tall blue roof, a gold finial and a pennant.
    auto tower = [&](glm::vec2 at, float radius, float height) {
        m_mb.AddCylinder(Transform(P(at.x, height * 0.5f - 0.5f, at.y), {radius * 2.0f, height + 1.0f, radius * 2.0f}), 18, stone());
        m_collision.AddCylinder({c.x + at.x, c.y + at.y}, radius, g - 1.0f, g + height);
        parts::TowerStonework(*this, P(at.x, 0.0f, at.y), radius, height, kLimestone * 0.92f);
        m_mb.AddCylinder(Transform(P(at.x, height + 0.4f, at.y), {radius * 2.3f, 0.8f, radius * 2.3f}), 18, stone());
        for (int i = 0; i < 10; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 10.0f;
            m_mb.AddBox(Transform(P(at.x + std::cos(a) * radius * 1.05f, height + 1.35f, at.y + std::sin(a) * radius * 1.05f), {0.9f, 1.1f, 0.6f},
                std::atan2(-std::cos(a), -std::sin(a))), stone());
        }
        const float roof = radius * 2.2f;
        parts::ConeRoof(*this, P(at.x, height + 0.8f, at.y), radius * 1.2f, roof, Lit(kRoof * R(0.9f, 1.1f)));
        const float top = height + 0.8f + roof;
        m_mb.AddSphere(Transform(P(at.x, top + 0.2f, at.y), glm::vec3(0.45f)), 4, 6, Lit(kGold));
        Beam(P(at.x, top + 0.2f, at.y), P(at.x, top + 2.6f, at.y), 0.08f, Lit(kGold));
        m_mb.AddBox(Transform(P(at.x + 0.75f, top + 2.2f, at.y), {1.4f, 0.6f, 0.05f}, R(-0.4f, 0.4f)), Lit(kRoyalBlue));
        // Arrow slits, lit from within.
        for (int i = 0; i < 3; ++i) {
            const float a = R(0.0f, 2.0f * kPi);
            m_mb.AddBox(Transform(P(at.x + std::cos(a) * (radius - 0.02f), height * R(0.4f, 0.8f), at.y + std::sin(a) * (radius - 0.02f)), {0.25f, 0.9f, 0.1f},
                std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f), Glow(kWindow * 0.6f));
        }
    };
    for (const glm::vec2 corner : {glm::vec2(-H, -H), glm::vec2(H, -H), glm::vec2(-H, H), glm::vec2(H, H)}) tower(corner, 4.2f, 15.0f);
    // The gatehouse: two towers either side of the gate, a passage over it, the portcullis drawn up.
    tower({-kGate - 2.6f, -H}, 3.0f, 12.5f);
    tower({kGate + 2.6f, -H}, 3.0f, 12.5f);
    SolidBox(P(0.0f, 8.6f, -H), {kGate * 2.0f + 0.4f, 4.2f, kThick + 0.6f}, stone());
    m_mb.AddBox(P(0.0f, 6.35f, -H), {kGate * 2.0f, 0.5f, kThick + 0.7f}, Lit(kGold * 0.7f));
    for (float x = -kGate + 0.5f; x < kGate; x += 0.7f) m_mb.AddBox(P(x, 7.2f, -H + 0.2f), {0.09f, 1.6f, 0.09f}, Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
    // Banners of the royal house either side of the gate, and a gold crest over it.
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec3 top = P(side * (kGate + 7.5f), kWallHeight - 0.6f, -H - kThick * 0.5f - 0.08f);
        m_mb.AddBox(top - glm::vec3(0.0f, 2.6f, 0.0f), {1.7f, 5.2f, 0.06f}, Lit(kRoyalBlue));
        m_mb.AddBox(Transform(top - glm::vec3(0.0f, 2.0f, 0.05f), {0.7f, 0.7f, 0.05f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kGold));
        m_mb.AddBox(top - glm::vec3(0.0f, 5.3f, 0.0f), {1.7f, 0.2f, 0.07f}, Lit(kGold));
        WarmLight(P(side * (kGate + 1.0f), 3.2f, -H - kThick * 0.5f - 0.6f), 0.9f, 10.0f);
        m_mb.AddBox(P(side * (kGate + 1.0f), 3.2f, -H - kThick * 0.5f - 0.25f), {0.3f, 0.45f, 0.3f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
    }
    m_mb.AddSphere(Transform(P(0.0f, 9.4f, -H - kThick * 0.5f - 0.35f), {1.3f, 1.3f, 0.3f}), 4, 8, Lit(kGold));

    // The courtyard: pale flagstones, a broad walk from the gate to the keep, and a fountain.
    m_mb.AddBox(P(0.0f, 0.02f, 0.0f), {H * 2.0f - kThick, 0.08f, H * 2.0f - kThick}, Lit(glm::vec3(0.27f, 0.26f, 0.23f)));
    for (float z = -H + 1.5f; z < -8.0f; z += 1.6f) {
        for (float x = -2.4f; x <= 2.4f; x += 1.6f) m_mb.AddBox(P(x + R(-0.05f, 0.05f), 0.07f, z), {1.5f, 0.06f, 1.5f}, Lit(kLimestone * R(0.75f, 0.95f)));
    }
    {
        const glm::vec3 f = P(9.5f, 0.0f, -12.0f);
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 0.35f, 0), {5.0f, 0.7f, 5.0f}), 16, stone());
        m_collision.AddCylinder({f.x, f.z}, 2.5f, f.y - 0.5f, f.y + 0.7f);
        m_mb.AddDisc(f + glm::vec3(0, 0.62f, 0), 2.25f, 16, Lit(glm::vec3(0.05f, 0.14f, 0.2f)));
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 1.3f, 0), {0.5f, 1.6f, 0.5f}), 8, stone());
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 2.15f, 0), {1.6f, 0.2f, 1.6f}), 12, stone());
        m_mb.AddSphere(Transform(f + glm::vec3(0, 2.45f, 0), glm::vec3(0.4f)), 4, 6, Lit(kGold));
    }
    for (const float x : {-14.0f, 15.0f}) {
        const glm::vec3 base = P(x, 0.0f, 12.0f);
        BroadleafTree(base, R(6.0f, 7.5f));
    }

    // The keep: a great hall with a steep blue roof, turrets at its corners and a tall tower rising from its middle.
    const glm::vec2 keep{0.0f, 6.0f};
    const glm::vec2 half{10.0f, 8.0f};
    constexpr float kKeepHeight = 16.0f;
    SolidBox(P(keep.x, kKeepHeight * 0.5f - 0.5f, keep.y), {half.x * 2.0f, kKeepHeight + 1.0f, half.y * 2.0f}, stone());
    m_mb.AddBox(P(keep.x, kKeepHeight - 0.2f, keep.y), {half.x * 2.0f + 0.6f, 0.5f, half.y * 2.0f + 0.6f}, stone());
    parts::Frame(*this, P(keep.x, 0.0f, keep.y), 0.0f).HipRoof(half.x, half.y, kKeepHeight, 7.0f, Lit(kRoof));
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            const glm::vec3 t = P(keep.x + sx * half.x, 0.0f, keep.y + sz * half.y);
            m_mb.AddCylinder(Transform(t + glm::vec3(0, 10.0f, 0), {3.6f, 20.0f, 3.6f}), 12, stone());
            parts::TowerStonework(*this, t, 1.8f, 20.0f, kLimestone * 0.92f);
            m_mb.AddCylinder(Transform(t + glm::vec3(0, 20.1f, 0), {4.2f, 0.4f, 4.2f}), 14, Lit(kLimestone * 0.9f));
            parts::ConeRoof(*this, t + glm::vec3(0, 20.0f, 0), 2.2f, 6.0f, Lit(kRoof), 14);
            m_mb.AddSphere(Transform(t + glm::vec3(0, 26.2f, 0), glm::vec3(0.35f)), 4, 6, Lit(kGold));
        }
    }
    {
        const glm::vec3 t = P(keep.x, 0.0f, keep.y + 1.5f);
        m_mb.AddCylinder(Transform(t + glm::vec3(0, 19.0f, 0), {7.0f, 12.0f, 7.0f}), 16, stone());
        m_mb.AddCylinder(Transform(t + glm::vec3(0, 25.3f, 0), {7.8f, 0.7f, 7.8f}), 16, stone());
        parts::TowerStonework(*this, t + glm::vec3(0, 13.0f, 0), 3.5f, 12.0f, kLimestone * 0.92f);
        parts::ConeRoof(*this, t + glm::vec3(0, 25.5f, 0), 4.1f, 11.0f, Lit(kRoof));
        Beam(t + glm::vec3(0, 36.4f, 0), t + glm::vec3(0, 41.0f, 0), 0.1f, Lit(kGold));
        m_mb.AddBox(Transform(t + glm::vec3(1.6f, 40.0f, 0), {3.0f, 1.5f, 0.06f}, 0.15f), Lit(kRoyalBlue));
        m_mb.AddBox(Transform(t + glm::vec3(1.6f, 40.0f, 0.04f), {0.6f, 0.6f, 0.05f}, 0.15f, 0.0f, kPi * 0.25f), Lit(kGold));
        for (int i = 0; i < 6; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
            m_mb.AddBox(Transform(t + glm::vec3(std::cos(a) * 3.5f, 21.0f, std::sin(a) * 3.5f), {0.5f, 1.6f, 0.12f}, std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f),
                Glow(kWindow * 0.7f));
        }
    }
    // Its front, facing the gate: tall lit windows, the great door in a gold-trimmed arch, steps up to it.
    const float front = keep.y - half.y;
    for (int row = 0; row < 2; ++row) {
        for (const float x : {-7.0f, -4.0f, 4.0f, 7.0f}) {
            m_mb.AddBox(P(x, 5.0f + row * 5.0f, front - 0.05f), {1.1f, 2.6f, 0.12f}, Glow(kWindow * (row == 0 ? 0.8f : 0.6f)));
            m_mb.AddBox(P(x, 6.45f + row * 5.0f, front - 0.1f), {1.5f, 0.3f, 0.2f}, stone());
        }
    }
    m_mb.AddBox(P(0.0f, 2.8f, front - 0.08f), {3.2f, 5.0f, 0.15f}, Lit(glm::vec3(0.16f, 0.09f, 0.05f)));
    m_mb.AddBox(P(0.0f, 5.5f, front - 0.15f), {4.0f, 0.5f, 0.25f}, Lit(kGold));
    for (const float x : {-1.9f, 1.9f}) m_mb.AddBox(P(x, 2.8f, front - 0.15f), {0.35f, 5.4f, 0.25f}, Lit(kGold));
    m_mb.AddBox(P(0.0f, 8.0f, front - 0.1f), {1.6f, 1.6f, 0.2f}, Glow(glm::vec3(0.5f, 0.7f, 1.4f))); // a round window of blue glass
    for (int s = 0; s < 3; ++s) {
        const float depth = 1.0f;
        SolidBox(P(0.0f, 0.15f + s * 0.3f, front - 3.5f + s * depth + depth * 0.5f), {7.0f - s, 0.3f + s * 0.6f, depth}, stone());
    }
    for (const float side : {-1.0f, 1.0f}) {
        m_mb.AddBox(P(side * 3.4f, 1.2f, front - 2.2f), {0.5f, 2.4f, 0.5f}, stone());
        m_mb.AddBox(P(side * 3.4f, 2.6f, front - 2.2f), {0.4f, 0.5f, 0.4f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
        WarmLight(P(side * 3.4f, 2.8f, front - 2.4f), 0.8f, 9.0f);
    }

    // The keep's other faces: tall windows on the sides and back, buttresses between, battlements round the roof.
    for (const float side : {-1.0f, 1.0f}) {
        for (float z = keep.y - half.y + 2.5f; z < keep.y + half.y - 1.5f; z += 3.2f) {
            for (int row = 0; row < 2; ++row) m_mb.AddBox(P(side * (half.x + 0.05f), 5.0f + row * 5.0f, z), {0.12f, 2.6f, 1.0f}, Glow(kWindow * (row == 0 ? 0.7f : 0.55f)));
            m_mb.AddBox(P(side * (half.x + 0.5f), 5.0f, z + 1.6f), {1.0f, 10.0f, 0.9f}, stone());
        }
    }
    for (float x = -7.0f; x <= 7.0f; x += 3.5f) {
        for (int row = 0; row < 2; ++row) m_mb.AddBox(P(x, 5.0f + row * 5.0f, keep.y + half.y + 0.05f), {1.0f, 2.6f, 0.12f}, Glow(kWindow * 0.55f));
    }
    for (float x = -half.x + 0.5f; x <= half.x - 0.4f; x += 1.6f) {
        for (const float z : {keep.y - half.y - 0.15f, keep.y + half.y + 0.15f}) m_mb.AddBox(P(x, kKeepHeight + 0.65f, z), {0.8f, 0.8f, 0.4f}, stone());
    }
    for (float z = keep.y - half.y + 0.5f; z <= keep.y + half.y - 0.4f; z += 1.6f) {
        for (const float x : {-half.x - 0.15f, half.x + 0.15f}) m_mb.AddBox(P(x, kKeepHeight + 0.65f, z), {0.4f, 0.8f, 0.8f}, stone());
    }

    // Square towers halfway along the side and back walls, with their own little roofs.
    for (const glm::vec2 mid : {glm::vec2(-H, 0.0f), glm::vec2(H, 0.0f), glm::vec2(0.0f, H)}) {
        SolidBox(P(mid.x, 6.5f, mid.y), {5.0f, 13.0f, 5.0f}, stone());
        m_mb.AddBox(P(mid.x, 13.3f, mid.y), {5.6f, 0.6f, 5.6f}, stone());
        parts::PyramidRoof(*this, P(mid.x, 13.6f, mid.y), 6.4f / 2.84f, 6.4f / 2.84f, 4.0f, Lit(kRoof));
        m_mb.AddBox(P(mid.x + (mid.x > 0.0f ? 2.55f : mid.x < 0.0f ? -2.55f : 0.0f), 9.0f, mid.y + (mid.y > 0.0f ? 2.55f : 0.0f)), {mid.x == 0.0f ? 0.8f : 0.1f, 1.4f, mid.x == 0.0f ? 0.1f : 0.8f},
            Glow(kWindow * 0.6f));
    }
    // Banners hung down the inside of the curtain walls.
    for (float x = -H + 6.0f; x < H - 4.0f; x += 8.0f) {
        if (std::abs(x) < 6.0f) continue;
        m_mb.AddBox(P(x, kWallHeight - 2.8f, H - kThick * 0.5f - 0.06f), {1.4f, 4.0f, 0.05f}, Lit(kRoyalBlue));
        m_mb.AddBox(Transform(P(x, kWallHeight - 2.4f, H - kThick * 0.5f - 0.1f), {0.5f, 0.5f, 0.05f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kGold));
    }

    // In the courtyard: the royal stables along the west wall, the guards' barracks along the east, dummies to train on
    // by the gate, a well and flower beds in the garden behind the keep.
    city::Stables(*this, P(-18.3f, 0.0f, -9.5f), kPi * 0.5f);
    city::Barracks(*this, P(18.0f, 0.0f, 4.0f), -kPi * 0.5f, 7.5f);
    for (int i = 0; i < 3; ++i) {
        const glm::vec3 d = P(-7.5f - static_cast<float>(i) * 2.2f, 0.0f, -19.5f);
        const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.20f, 0.11f)), straw = Lit(glm::vec3(0.55f, 0.45f, 0.20f));
        Beam(d, d + glm::vec3(0.0f, 2.1f, 0.0f), 0.12f, wood);
        m_mb.AddBox(d + glm::vec3(0.0f, 1.5f, 0.0f), {0.55f, 0.9f, 0.4f}, straw);
        m_mb.AddSphere(Transform(d + glm::vec3(0.0f, 2.2f, 0.0f), glm::vec3(0.4f)), 3, 6, straw);
        m_mb.AddBox(d + glm::vec3(0.0f, 1.75f, 0.0f), {1.4f, 0.12f, 0.12f}, wood);
    }
    Well(P(-5.0f, 0.0f, 18.5f));
    for (const float x : {4.0f, 9.0f}) {
        m_mb.AddBox(P(x, 0.2f, 18.0f), {3.6f, 0.4f, 1.6f}, Lit(glm::vec3(0.25f, 0.16f, 0.09f)));
        for (int i = 0; i < 8; ++i) {
            m_mb.AddSphere(Transform(P(x + R(-1.5f, 1.5f), 0.55f, 18.0f + R(-0.6f, 0.6f)), glm::vec3(0.35f)), 3, 5,
                Lit(Chance(0.5f) ? glm::vec3(0.6f, 0.08f, 0.12f) : glm::vec3(0.65f, 0.5f, 0.08f)));
        }
    }

    // The outer wall round the hilltop, lower than the curtain, its towers every so often and a gate where the path
    // comes up; the path's last stretch runs through it to the castle gate.
    {
        constexpr float kR = 38.5f, kOuterHeight = 6.0f, kOuterThick = 1.8f;
        const float gateAngle = std::atan2(-38.0f, 5.0f); // where the path comes over the top
        constexpr float kGap = 0.16f;                       // radians either side of it
        constexpr int kSegments = 48;
        auto angleOff = [&](float a) { return std::abs(std::remainder(a - gateAngle, 2.0f * kPi)); };
        for (int i = 0; i < kSegments; ++i) {
            const float a0 = 2.0f * kPi * static_cast<float>(i) / kSegments, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kSegments;
            const float am = (a0 + a1) * 0.5f;
            if (angleOff(am) < kGap) continue;
            const glm::vec2 p0(std::cos(a0) * kR, std::sin(a0) * kR), p1(std::cos(a1) * kR, std::sin(a1) * kR), mid = (p0 + p1) * 0.5f;
            const glm::vec2 out = glm::normalize(mid);
            const float yaw = std::atan2(-(p1 - p0).y, (p1 - p0).x);
            const float len = glm::distance(p0, p1) + 0.2f;
            SolidBox(P(mid.x, kOuterHeight * 0.5f - 2.0f, mid.y), {len, kOuterHeight + 4.0f, kOuterThick}, stone(), yaw);
            m_mb.AddBox(Transform(P(mid.x + out.x * 0.5f, kOuterHeight + 0.5f, mid.y + out.y * 0.5f), {1.0f, 1.0f, 0.5f}, yaw), stone());
            if (i % 6 == 3 && angleOff(am) > kGap + 0.25f) {
                const glm::vec3 t = P(mid.x, 0.0f, mid.y);
                m_mb.AddCylinder(Transform(t + glm::vec3(0.0f, 3.5f, 0.0f), {5.6f, 11.0f, 5.6f}), 14, stone());
                m_collision.AddCylinder({t.x, t.z}, 2.8f, t.y - 2.0f, t.y + 9.0f);
                parts::ConeRoof(*this, t + glm::vec3(0.0f, 9.0f, 0.0f), 3.2f, 4.4f, Lit(kRoof * R(0.9f, 1.1f)), 14);
                m_mb.AddBox(Transform(t + glm::vec3(out.x * 2.8f, 5.0f, out.y * 2.8f), {0.25f, 0.9f, 0.1f}, std::atan2(out.x, out.y)), Glow(kWindow * 0.6f));
            }
        }
        // The gatehouse: a tower either side of the gap, an arch over it, banners.
        for (const float s : {-1.0f, 1.0f}) {
            const float a = gateAngle + s * (kGap + 0.06f);
            const glm::vec3 t = P(std::cos(a) * kR, 0.0f, std::sin(a) * kR);
            m_mb.AddCylinder(Transform(t + glm::vec3(0.0f, 4.0f, 0.0f), {5.0f, 12.0f, 5.0f}), 14, stone());
            m_collision.AddCylinder({t.x, t.z}, 2.5f, t.y - 2.0f, t.y + 10.0f);
            parts::ConeRoof(*this, t + glm::vec3(0.0f, 10.0f, 0.0f), 2.9f, 4.0f, Lit(kRoof), 14);
            Beam(t + glm::vec3(0.0f, 14.0f, 0.0f), t + glm::vec3(0.0f, 16.4f, 0.0f), 0.07f, Lit(kGold));
            m_mb.AddBox(Transform(t + glm::vec3(0.7f, 16.0f, 0.0f), {1.4f, 0.6f, 0.05f}, R(-0.4f, 0.4f)), Lit(kRoyalBlue));
        }
        const glm::vec3 g0 = P(std::cos(gateAngle) * kR, 0.0f, std::sin(gateAngle) * kR);
        const glm::vec2 out(std::cos(gateAngle), std::sin(gateAngle));
        m_mb.AddBox(Transform(g0 + glm::vec3(0.0f, 7.0f, 0.0f), {kR * 2.0f * kGap * 1.25f, 2.0f, kOuterThick + 0.4f}, std::atan2(-out.x, -out.y)), stone());
        m_mb.AddBox(Transform(g0 + glm::vec3(out.x * 1.2f, 6.2f, out.y * 1.2f), {1.0f, 1.0f, 0.1f}, std::atan2(out.x, out.y), 0.0f, kPi * 0.25f), Lit(kGold));
    }
}

// =============================================================================================
// The mainland
// =============================================================================================

TutorialCastleScene BuildMainland(CollisionWorld& collision)
{
    using namespace mainland;
    SceneLighting lighting = MakeMainlandLighting();
    std::vector<FireLight> fires;
    PropBuilder b(lighting, fires, collision, 4242u);

    b.Mesh().AddHeightGrid(kCenter - glm::vec2(kHalfSize), kCenter + glm::vec2(kHalfSize), 280, 280, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Whisperwood's headland, south of that square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kWoods.x - 250.0f, kWoods.y - 250.0f}, {kWoods.x + 250.0f, kCenter.y - kHalfSize}, 200, 156, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Gloamhollow's beach, east of that.
    b.Mesh().AddHeightGrid({kWoods.x - 290.0f, kWoods.y - 250.0f}, {kWoods.x - 250.0f, kCenter.y - kHalfSize}, 16, 156, tutorial::TerrainHeight, tutorial::TerrainColor);
    // Thornfield's headland, west of the Whisperwood's square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kWoods.x + 250.0f, kWoods.y - 250.0f}, {kFarm.x + 110.0f, kFarm.y + 114.0f}, 80, 132, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Dreadwood's great headland, south of those two (meeting them along their edges), and its north-west corner
    // beside Thornfield's.
    b.Mesh().AddHeightGrid({kDreadwood.x - 290.0f, kDreadwood.y - 290.0f}, {kDreadwood.x + 290.0f, kWoods.y - 250.0f}, 232, 192, tutorial::TerrainHeight, tutorial::TerrainColor);
    b.Mesh().AddHeightGrid({kFarm.x + 110.0f, kWoods.y - 250.0f}, {kDreadwood.x + 290.0f, kFarm.y + 114.0f}, 72, 98, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Westmoor, west of the first square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kCenter.x + kHalfSize, kCenter.y - 420.0f}, {kCenter.x + 850.0f, kCenter.y + 180.0f}, 200, 240, tutorial::TerrainHeight, tutorial::TerrainColor);
    // Greymarsh, north of that.
    b.Mesh().AddHeightGrid({kCenter.x + 530.0f, kCenter.y + 180.0f}, {kCenter.x + 790.0f, kCenter.y + 360.0f}, 104, 72, tutorial::TerrainHeight, tutorial::TerrainColor);
    // Dawnwatch's island, east of the first square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kCenter.x - 580.0f, -245.0f}, {kCenter.x - kHalfSize, -10.0f}, 92, 94, tutorial::TerrainHeight, tutorial::TerrainColor);
    b.Mesh().AddBox(glm::vec3(kCenter.x + 400.0f, tutorial::kSeaLevel - 1.0f, kCenter.y), glm::vec3(3200.0f, 2.0f, 2400.0f), OpenWater({0.025f, 0.07f, 0.1f}));

    StoneCircle(b, kArrival);
    BuildVillage(b);
    CityWall(b);
    BuildCity(b);
    b.RoyalCastle(kCastleHill, kHillTop);
    BuildCountryside(b);
    wood::Whisperwood(b);
    wood::HeroesGuild(b);
    wood::Gloamhollow(b);
    const std::vector<glm::vec3> smoke = wood::ThornfieldFarm(b);
    wood::Dreadwood(b);
    wood::Dreadmere(b);

    // Lanterns along the path up the hill, on alternate sides.
    {
        float along = 0.0f;
        int side = 1;
        for (std::size_t i = 0; i + 1 < std::size(kPath); ++i) {
            const glm::vec2 a = kPath[i], c = kPath[i + 1];
            const float len = glm::distance(a, c);
            const glm::vec2 dir = (c - a) / len;
            for (; along < len; along += 22.0f) {
                const glm::vec2 p = a + dir * along + glm::vec2(-dir.y, dir.x) * (3.4f * static_cast<float>(side));
                if (glm::distance(p, kArrival) > 12.0f) b.Lantern({p.x, Ground(p.x, p.y), p.y}, 2.6f, true);
                side = -side;
            }
            along -= len;
        }
    }

    // Trees: broadleaf groves in the meadows outside the walls, pines up the hill and along the cliffs.
    auto open = [&](glm::vec2 p, float margin) {
        const float city = glm::distance(p, kCity);
        if (city < kWallRadius + 10.0f + margin && city > kHillRadius - 6.0f) return false; // the city has its own
        if (glm::distance(p, kGraveyard) < 24.0f + margin) return false;
        if (glm::distance(p, kHollow) < kHollowRadius + 36.0f + margin) return false; // nothing grows by the Gloamhollow
        if (WoodsAt(p.x, p.y) > 0.02f || TrailDistance(p.x, p.y) < 4.0f + margin) return false; // the Whisperwood has its own
        return PathDistance(p.x, p.y) > 4.0f + margin && glm::distance(p, kArrival) > 18.0f + margin &&
               glm::distance(p, kCastleHill) > kPlateauRadius + 4.0f + margin && OldCoastDistance(p.x, p.y) > 8.0f &&
               glm::distance(p, kVillage) > kVillageRadius + 16.0f + margin && VillageRoadDistance(p.x, p.y) > 4.0f + margin &&
               FieldAt(p.x, p.y) == 0 && RiverDistance(p.x, p.y) > kRiverHalfWidth + 3.0f + margin && StreetDistance(p.x, p.y) > 4.0f + margin &&
               glm::distance(p, kWindmills[0]) > 8.0f && glm::distance(p, kWindmills[1]) > 8.0f && glm::distance(p, kMill) > 10.0f;
    };
    for (int i = 0; i < 2400; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float grove = 0.5f + 0.5f * std::sin(p.x * 0.031f + 1.3f) * std::cos(p.y * 0.027f - 0.4f);
        const bool hillside = glm::distance(p, kCastleHill) < kHillRadius;
        const float chance = hillside ? 0.22f : grove * grove * 0.8f;
        const bool crags = glm::distance(p, kCrags) < kCragsRadius;
        if (!b.Chance(crags ? 0.45f : chance) || !open(p, 1.0f)) continue;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        const auto grow = [&] {
            if (hillside || crags || OldCoastDistance(p.x, p.y) < 30.0f || b.Chance(0.25f)) {
                b.PineTree(base, b.R(7.0f, 13.0f));
            } else {
                b.BroadleafTree(base, b.R(6.0f, 10.0f));
            }
        };
        // Cleared for the rogues' camp, the Western Road and the Pilgrims' Road, everything else left where it was.
        if (rogues::Clears(p, 2.0f) || westmoor::Clears(p, 2.0f) || dawnwatch::Clears(p, 2.0f)) b.Hidden(grow);
        else grow();
    }
    for (int i = 0; i < 1100; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (!open(p, 0.0f)) continue;
        const auto bush = [&] { b.Bush({p.x, Ground(p.x, p.y), p.y}, b.R(0.6f, 1.4f)); };
        if (rogues::Clears(p, 1.0f) || westmoor::Clears(p, 1.0f) || dawnwatch::Clears(p, 1.0f)) b.Hidden(bush);
        else bush();
    }
    // Grass and flowers: in the meadows outside the walls, the gardens and verges within.
    for (int i = 0; i < 12000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (glm::distance(p, kCity) < kWallRadius + 6.0f && (StreetDistance(p.x, p.y) < 4.0f || b.Chance(0.5f))) continue;
        if (PathDistance(p.x, p.y) < 2.2f || OldCoastDistance(p.x, p.y) < 4.0f || glm::distance(p, kCastleHill) < kPlateauRadius) continue;
        if (glm::distance(p, kArrival) < 3.5f) continue;
        if (WoodsAt(p.x, p.y) > 0.2f || TrailDistance(p.x, p.y) < 2.5f || glm::distance(p, kHollow) < kHollowRadius + 30.0f) continue;
        if (glm::distance(p, kVillage) < kVillageRadius + 4.0f || VillageRoadDistance(p.x, p.y) < 2.4f) continue;
        if (RiverDistance(p.x, p.y) < kRiverHalfWidth + 0.5f || glm::distance(p, kPond) < kPondRadius + 0.5f || FieldAt(p.x, p.y) == 3) continue;
        if (StreetDistance(p.x, p.y) < 3.5f) continue;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        const auto tuft = [&] {
            if (b.Chance(0.4f)) {
                Flower(b, base);
            } else {
                b.GrassTuft(base);
            }
        };
        if (rogues::Clears(p, -2.0f) || westmoor::Clears(p, 0.0f) || dawnwatch::Clears(p, 0.0f)) b.Hidden(tuft);
        else tuft();
    }
    // Last, so their random numbers move nothing else.
    rogues::Camp(b);
    westmoor::Moor(b);
    westmoor::VampireCastle(b);
    greymarsh::Hospital(b);
    b.Shore({795.0f, -1250.0f}, {1995.0f, 360.0f}, 60000, [](float x, float z) {
        const glm::vec2 mouth = kRiverMouth[1] - kRiverMouth[0], p = glm::vec2(x, z) - kRiverMouth[0]; // the Silverrun's kept clear
        if (glm::distance(p, mouth * glm::clamp(glm::dot(p, mouth) / glm::dot(mouth, mouth), 0.0f, 1.0f)) < kRiverHalfWidth + 3.0f) return 1e9f;
        if (x < kDawnwatchFloor.x + 250.0f && PilgrimsRoadDistance(x, z) < 7.0f) return 1e9f; // and the Pilgrims' Road
        return CoastDistance(x, z);
    });
    dawnwatch::Abbey(b);
    b.Shore({575.0f, -240.0f}, {795.0f, -15.0f}, 5200, [](float x, float z) { return PilgrimsRoadDistance(x, z) < 7.0f ? 1e9f : CoastDistance(x, z); });

    const std::size_t triangles = b.Mesh().TriangleCount();
    MV_INFO("Mainland built: {} triangles, {} lights", triangles, lighting.pointLights.size());
    TutorialCastleScene scene{b.Mesh().Build(), lighting, fires, nullptr};
    scene.spawnPosition = glm::vec3(kArrival.x, Ground(kArrival.x, kArrival.y), kArrival.y);
    scene.triangleCount = triangles;
    scene.mapTitle = "Miravelle";
    scene.smoke = smoke;
    scene.indoors.push_back({kVillage + kBankAt, kBankHalf - glm::vec2(0.6f), true}); // the bank's hall
    scene.landmarks = {
        {kCastleHill, MapIcon::Castle, "King Vedrick's Castle", true},
        {kArrival + glm::vec2(0.0f, -12.0f), MapIcon::Graveyard, "The Waking Stones"},
        {kCity + glm::vec2(0.0f, -kOuterRing), MapIcon::Village, "Kingsreach", true},
        {kVillage + glm::vec2(0.0f, -6.0f), MapIcon::Village, "Brightwater", true},
        {kVillage + glm::vec2(0.0f, 27.0f), MapIcon::Tavern, "The Gilded Flagon"},
        {kVillage + kBankAt, MapIcon::Bank, "The Bank of Brightwater"},
        {kVillage + glm::vec2(-60.0f, 30.0f), MapIcon::Chapel, "Brightwater Chapel"},
        {kCathedral, MapIcon::Chapel, "Kingsreach Cathedral", true},
        {kGraveyard, MapIcon::Graveyard, "Kingsreach Graveyard"},
        {kTrail[2], MapIcon::Camp, "The Whisperwood"},
        {kGuild, MapIcon::Guild, "The Heroes' Guild", true},
        {kHollow, MapIcon::Graveyard, "The Gloamhollow"},
        {kFarm, MapIcon::Village, "Thornfield Farm"},
        {kDreadwood + glm::vec2(0.0f, 150.0f), MapIcon::Camp, "The Dreadwood"},
        {kDreadmere, MapIcon::Village, "Dreadmere", true},
        {kDreadmereHall, MapIcon::Castle, "Dreadmere Town Hall"},
        {kPark, MapIcon::Well, "The King's Garden"},
        {kPlazas[0], MapIcon::Market, "Market Cross"},
        {kMill, MapIcon::Village, "Silverrun Mill"},
        {kCrags + glm::vec2(8.0f, 42.0f), MapIcon::Mine, "The Crags"},
        {kRogueCamp, MapIcon::Camp, "The Rogues' Camp"},
        {kWidowsFork, MapIcon::Camp, "Widow's Fork"},
        {kVampireCastle, MapIcon::Castle, "Castle Vesperrath", true},
        {kPhysiciansTurn, MapIcon::Camp, "Physician's Turn"},
        {kHospital, MapIcon::Graveyard, "Greymarsh Hospital", true},
        {kLandsEnd, MapIcon::Camp, "Land's End"},
        {kDawnwatch, MapIcon::Chapel, "Dawnwatch Abbey", true},
    };
    return scene;
}

} // namespace mv
