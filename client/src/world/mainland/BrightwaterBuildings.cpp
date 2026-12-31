#include "world/mainland/MainlandParts.h"

#include "world/props/BuildingParts.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// Brightwater's tavern and bank.
namespace mv::miravelle {

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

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

namespace {

// The tellers' places along the counter (z across the hall); NpcRoster.cpp stands one at each.
constexpr int kTellers = 6;
float TellerZ(int i) { return -6.25f + 2.5f * static_cast<float>(i); }

} // namespace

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

} // namespace mv::miravelle
