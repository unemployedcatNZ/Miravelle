#include "TutorialCastle.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include "miravelle/shared/Log.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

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
            b.Mesh().AddCone(Transform(d + glm::vec3(0.0f, 1.9f, 0.0f), {3.6f, 1.6f, 3.6f}, kPi * 0.25f), 4, tiles);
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
    house({30.0f, 2.0f}, {20.0f, 0.0f});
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
        const glm::vec2 dir = (b - a) / len;
        for (float t = 1.0f; t < len - 0.5f; t += 2.0f) {
            const glm::vec2 p = a + dir * t + out * (kThick * 0.5f - 0.3f);
            m_mb.AddBox(Transform(P(p.x, kWallHeight + 0.6f, p.y), {1.0f, 1.2f, 0.6f}, yaw), stone());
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
        m_mb.AddCylinder(Transform(P(at.x, height + 0.4f, at.y), {radius * 2.3f, 0.8f, radius * 2.3f}), 18, stone());
        for (int i = 0; i < 10; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 10.0f;
            m_mb.AddBox(Transform(P(at.x + std::cos(a) * radius * 1.05f, height + 1.35f, at.y + std::sin(a) * radius * 1.05f), {0.9f, 1.1f, 0.6f},
                std::atan2(-std::cos(a), -std::sin(a))), stone());
        }
        const float roof = radius * 2.2f;
        m_mb.AddCone(Transform(P(at.x, height + 0.8f + roof * 0.5f, at.y), {radius * 2.4f, roof, radius * 2.4f}), 16, Lit(kRoof * R(0.9f, 1.1f)));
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
    m_mb.AddCone(Transform(P(keep.x, kKeepHeight + 3.5f, keep.y), {half.x * 2.0f * 1.42f, 7.0f, half.y * 2.0f * 1.42f}, kPi * 0.25f), 4, Lit(kRoof));
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            const glm::vec3 t = P(keep.x + sx * half.x, 0.0f, keep.y + sz * half.y);
            m_mb.AddCylinder(Transform(t + glm::vec3(0, 10.0f, 0), {3.6f, 20.0f, 3.6f}), 12, stone());
            m_mb.AddCone(Transform(t + glm::vec3(0, 23.0f, 0), {4.4f, 6.0f, 4.4f}), 12, Lit(kRoof));
            m_mb.AddSphere(Transform(t + glm::vec3(0, 26.2f, 0), glm::vec3(0.35f)), 4, 6, Lit(kGold));
        }
    }
    {
        const glm::vec3 t = P(keep.x, 0.0f, keep.y + 1.5f);
        m_mb.AddCylinder(Transform(t + glm::vec3(0, 19.0f, 0), {7.0f, 12.0f, 7.0f}), 16, stone());
        m_mb.AddCylinder(Transform(t + glm::vec3(0, 25.3f, 0), {7.8f, 0.7f, 7.8f}), 16, stone());
        m_mb.AddCone(Transform(t + glm::vec3(0, 31.0f, 0), {8.2f, 11.0f, 8.2f}), 16, Lit(kRoof));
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
    b.Mesh().AddBox(glm::vec3(kCenter.x, tutorial::kSeaLevel - 1.0f, kCenter.y), glm::vec3(2400.0f, 2.0f, 2400.0f), glm::vec4(0.025f, 0.07f, 0.1f, 1.0f));

    StoneCircle(b, kArrival);
    BuildVillage(b);
    b.RoyalCastle(kCastleHill, kHillTop);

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

    // Trees: broadleaf groves in the meadows, pines up the far side of the hill and along the cliffs.
    auto open = [&](glm::vec2 p, float margin) {
        return PathDistance(p.x, p.y) > 4.0f + margin && glm::distance(p, kArrival) > 18.0f + margin &&
               glm::distance(p, kCastleHill) > kPlateauRadius + 4.0f + margin && CoastDistance(p.x, p.y) > 8.0f &&
               glm::distance(p, kVillage) > kVillageRadius + 16.0f + margin && VillageRoadDistance(p.x, p.y) > 4.0f + margin;
    };
    for (int i = 0; i < 1400; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float grove = 0.5f + 0.5f * std::sin(p.x * 0.031f + 1.3f) * std::cos(p.y * 0.027f - 0.4f);
        const bool hillside = glm::distance(p, kCastleHill) < kHillRadius;
        const float chance = hillside ? 0.22f : grove * grove * 0.8f;
        if (!b.Chance(chance) || !open(p, 1.0f)) continue;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        if (hillside || CoastDistance(p.x, p.y) < 30.0f || b.Chance(0.25f)) {
            b.PineTree(base, b.R(7.0f, 13.0f));
        } else {
            b.BroadleafTree(base, b.R(6.0f, 10.0f));
        }
    }
    for (int i = 0; i < 700; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (!open(p, 0.0f)) continue;
        b.Bush({p.x, Ground(p.x, p.y), p.y}, b.R(0.6f, 1.4f));
    }
    // Grass and flowers, thickest in the meadow where you wake.
    for (int i = 0; i < 9000; ++i) {
        const bool near = i < 3500;
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * (near ? 90.0f : kLandRadius);
        const glm::vec2 p = (near ? kArrival : kCenter) + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (PathDistance(p.x, p.y) < 2.2f || CoastDistance(p.x, p.y) < 4.0f || glm::distance(p, kCastleHill) < kPlateauRadius) continue;
        if (glm::distance(p, kArrival) < 3.5f) continue;
        if (glm::distance(p, kVillage) < kVillageRadius + 4.0f || VillageRoadDistance(p.x, p.y) < 2.4f) continue;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        if (b.Chance(0.4f)) {
            Flower(b, base);
        } else {
            b.GrassTuft(base);
        }
    }

    const std::size_t triangles = b.Mesh().TriangleCount();
    MV_INFO("Mainland built: {} triangles, {} lights", triangles, lighting.pointLights.size());
    TutorialCastleScene scene{b.Mesh().Build(), lighting, fires, nullptr};
    scene.spawnPosition = glm::vec3(kArrival.x, Ground(kArrival.x, kArrival.y), kArrival.y);
    scene.triangleCount = triangles;
    scene.mapTitle = "Miravelle";
    scene.landmarks = {
        {kCastleHill, MapIcon::Castle, "King Vedrick's Castle", true},
        {kArrival + glm::vec2(0.0f, -12.0f), MapIcon::Graveyard, "The Waking Stones"},
        {kVillage + glm::vec2(0.0f, -6.0f), MapIcon::Village, "Brightwater", true},
        {kVillage + glm::vec2(0.0f, 27.0f), MapIcon::Tavern, "The Gilded Flagon"},
        {kVillage + glm::vec2(-60.0f, 30.0f), MapIcon::Chapel, "Brightwater Chapel"},
    };
    return scene;
}

} // namespace mv
