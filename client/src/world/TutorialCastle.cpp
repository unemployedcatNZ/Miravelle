#include "TutorialCastle.h"

#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include "miravelle/shared/Log.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace mv {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

float Ground(float x, float z) { return TerrainHeight(x, z); }

// Places that must stay clear of trees, bushes and grass (buildings, the square, fields).
struct Clearing {
    glm::vec2 center;
    float radius;
};

bool IsClear(const std::vector<Clearing>& clearings, float x, float z, float margin)
{
    for (const Clearing& c : clearings) {
        const glm::vec2 d = glm::vec2(x, z) - c.center;
        if (glm::dot(d, d) < (c.radius + margin) * (c.radius + margin)) {
            return false;
        }
    }
    return true;
}

// =============================================================================================
// Terrain, sea and shore
// =============================================================================================

// A stack of weathered rock filling the unit box `body` places: tapering layers, each a little off the one below.
void AddSeaStack(PropBuilder& b, const glm::mat4& body, const glm::mat4& cap, unsigned seed)
{
    // Shaped by its own numbers, so the rest of the island is laid out as before.
    std::mt19937 own(seed);
    auto D = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(own); };
    constexpr float kLayers[] = {-0.5f, -0.28f, -0.02f, 0.24f, 0.5f};
    float width = 1.45f;
    for (int i = 0; i < 4; ++i) {
        const float low = kLayers[i], high = kLayers[i + 1] + 0.02f;
        const float taper = D(0.74f, 0.88f);
        const glm::vec4 stone(glm::vec3(0.2f, 0.19f, 0.18f) * D(0.85f, 1.15f), 1.0f);
        b.Mesh().AddTaper(body * Transform(glm::vec3(D(-0.06f, 0.06f), (low + high) * 0.5f, D(-0.06f, 0.06f)), glm::vec3(width, high - low, width), D(0.0f, kPi)),
            7, taper, stone);
        width *= taper * D(1.0f, 1.1f); // small ledges where a layer overhangs
    }
    b.Mesh().AddTaper(cap, 6, 0.6f, glm::vec4(0.22f, 0.21f, 0.2f, 1.0f));
}

void BuildTerrainAndSea(PropBuilder& b, std::vector<glm::vec3>& seaRocks)
{
    b.Mesh().AddHeightGrid({-kWorldHalfSize, -kWorldHalfSize}, {kWorldHalfSize, kWorldHalfSize}, 336, 336, TerrainHeight, TerrainColor);

    // The sea.
    b.Mesh().AddBox(glm::vec3(0.0f, kSeaLevel - 1.0f, 0.0f), glm::vec3(3000.0f, 2.0f, 3000.0f), OpenWater({0.018f, 0.04f, 0.055f}));

    // Sea stacks scattered around the island, out past the shallows.
    std::vector<glm::vec2> stacks;
    for (int i = 0; i < 11; ++i) {
        const float angle = kPi * 2.0f * (static_cast<float>(i) + b.R(-0.3f, 0.3f)) / 11.0f;
        stacks.push_back(kIslandCenter + glm::vec2(std::cos(angle), std::sin(angle)) * (kIslandRadius + b.R(16.0f, 32.0f)));
    }
    for (glm::vec2 s : stacks) {
        // Any that the east woods now stand on are sent far out to sea, out of sight (rather than left out, so the
        // random numbers, and with them the rest of the island, come out as before).
        const bool shown = CliffDistance(s.x, s.y) <= -12.0f;
        s = shown ? s + glm::normalize(s - kIslandCenter) * 34.0f : glm::vec2(5000.0f);
        const float h = b.R(25.0f, 45.0f) * 0.45f;
        const float w = b.R(6.0f, 12.0f);
        const glm::mat4 body = Transform(glm::vec3(s.x, kSeaLevel + h * 0.5f - 4.0f, s.y), glm::vec3(w, h, w * b.R(0.7f, 1.2f)), b.R(0, kPi));
        const glm::mat4 cap = Transform(glm::vec3(s.x + b.R(-1, 1), kSeaLevel + h - 4.5f, s.y + b.R(-1, 1)), glm::vec3(w * 0.7f, 4.0f, w * 0.6f), b.R(0, kPi), b.R(-0.2f, 0.2f));
        if (!shown) continue;
        AddSeaStack(b, body, cap, static_cast<unsigned>(std::abs(s.x * 211.0f + s.y * 97.0f)));
        seaRocks.emplace_back(s.x, s.y, w * 0.65f);
    }
}

// =============================================================================================
// The castle
// =============================================================================================

void BuildCurtainWalls(PropBuilder& b)
{
    using Breach = PropBuilder::Breach;
    constexpr float H = 9.5f;  // wall height
    constexpr float T = 3.0f;  // wall thickness
    constexpr float S = 30.0f; // half-size of the square

    // South wall, either side of the gatehouse. The western half took catapult hits.
    b.Wall({-26.0f, -S}, {-5.0f, -S}, T, H, {0, -1}, {Breach{0.25f, 0.6f, 5.0f, 7.0f}});
    b.Wall({5.0f, -S}, {26.0f, -S}, T, H, {0, -1});
    // East wall: the great breach where the attackers broke in.
    b.Wall({S, -26.0f}, {S, 26.0f}, T, H, {1, 0}, {Breach{0.33f, 0.6f, 0.0f, 2.2f}});
    // North wall, at the cliff edge. Part of it has fallen toward the sea.
    b.Wall({-26.0f, S}, {26.0f, S}, T, H, {0, 1}, {Breach{0.6f, 0.82f, 1.5f, 4.5f}});
    // West wall: mostly intact.
    b.Wall({-S, -26.0f}, {-S, 26.0f}, T, H, {-1, 0}, {Breach{0.62f, 0.72f, 6.0f, 7.5f}});

    using Roof = PropBuilder::Roof;
    b.Tower({-S, -S}, 5.5f, 16.0f, 0.0f, Roof::Slate);
    b.Tower({-S, S}, 5.5f, 15.0f, 0.0f, Roof::Burned, 0.35f);
    b.Tower({S, S}, 5.5f, 14.0f, 0.75f, Roof::None, 0.4f); // collapsed
    b.Tower({S, -S}, 5.5f, 14.5f, 0.2f, Roof::None, 0.25f);

    // Rubble from the breaches and the collapsed tower, spilling both ways.
    b.RubblePile({S - 4.0f, 0.0f, -1.0f}, 6.0f, 70, 0.4f);
    b.RubblePile({S + 5.0f, 0.0f, 0.0f}, 7.0f, 80, 0.4f);
    b.RubblePile({S - 5.0f, 0.0f, S - 5.0f}, 6.0f, 60, 0.5f);
    b.RubblePile({S + 4.0f, 0.0f, S + 5.0f}, 5.0f, 50, 0.5f);
    b.RubblePile({10.0f, 0.0f, S + 4.0f}, 5.0f, 45, 0.3f);
    b.RubblePile({-15.0f, 0.0f, -S - 3.0f}, 3.5f, 30, 0.3f);

    // The tower fire burns on the top floor of the north-west tower.
    b.Fire({-30.0f, 14.9f, 30.0f}, 1.3f, 22.0f);
}

void BuildGatehouse(PropBuilder& b)
{
    constexpr float z = -30.0f;
    for (int side = -1; side <= 1; side += 2) {
        const float x = 7.5f * static_cast<float>(side);
        b.SolidBox(glm::vec3(x, 6.0f, z), glm::vec3(5.0f, 14.0f, 8.0f), b.StoneColor(0.25f));
        for (int i = 0; i < 3; ++i) {
            const float mx = x - 1.7f + 1.7f * static_cast<float>(i);
            b.Mesh().AddBox(glm::vec3(mx, 13.7f, z - 3.6f), glm::vec3(1.0f, 1.4f, 0.8f), b.StoneColor(0.2f));
        }
    }
    // Arch over the passage, cracked and sagging.
    b.Mesh().AddBox(Transform(glm::vec3(0.0f, 9.6f, z), glm::vec3(10.0f, 3.2f, 7.0f), 0.0f, 0.0f, 0.03f), b.StoneColor(0.35f));
    b.Mesh().AddBox(glm::vec3(0.0f, 7.7f, z - 3.0f), glm::vec3(10.0f, 0.6f, 1.0f), b.StoneColor(0.5f));

    // The gate: one door torn off and lying in the mud, the other hanging from a hinge.
    b.Mesh().AddBox(Transform(glm::vec3(-1.8f, 0.22f, -37.0f), glm::vec3(3.8f, 0.3f, 6.6f), 0.25f), b.WoodColor(0.8f));
    b.Collision().AddBox(glm::vec3(-1.8f, 0.22f, -37.0f), glm::vec3(3.8f, 0.3f, 6.6f), 0.25f);
    b.SolidBox(glm::vec3(3.4f, 3.3f, -33.6f), glm::vec3(0.3f, 6.6f, 3.6f), b.WoodColor(0.6f), 0.6f);
    b.Fire({-1.5f, 0.35f, -37.5f}, 0.9f, 14.0f);

    // Battering ram abandoned in the gateway.
    b.Log({-2.5f, 0.55f, -42.0f}, {1.5f, 0.6f, -34.5f}, 0.45f, b.WoodColor(0.4f), 10);
    b.Mesh().AddCone(PropBuilder::Between({1.5f, 0.6f, -34.5f}, {2.0f, 0.62f, -33.6f}, 0.95f, 0.95f), 8, glm::vec4(0.12f, 0.12f, 0.13f, 1.0f));
}

void BuildKeep(PropBuilder& b)
{
    using Breach = PropBuilder::Breach;
    constexpr float H = 17.0f;
    constexpr float T = 2.2f;
    constexpr float x0 = -11.0f, x1 = 11.0f, z0 = 8.0f, z1 = 24.0f;

    b.Wall({x0, z0}, {-1.8f, z0}, T, H, {0, -1}, {}, true, 0.35f);
    b.Wall({1.8f, z0}, {x1, z0}, T, H, {0, -1}, {Breach{0.55f, 1.0f, 8.0f, 13.0f}}, true, 0.35f);
    b.Wall({x1, z0}, {x1, z1}, T, H, {1, 0}, {Breach{0.0f, 0.7f, 6.0f, 12.0f}}, true, 0.4f);
    b.Wall({x0, z1}, {x1, z1}, T, H, {0, 1}, {Breach{0.6f, 1.0f, 9.0f, 14.0f}}, true, 0.35f);
    b.Wall({x0, z0}, {x0, z1}, T, H, {-1, 0}, {}, true, 0.3f);

    // Wall above the doorway, and its lintel.
    b.Mesh().AddBox(glm::vec3(0.0f, (5.2f + 15.5f) * 0.5f, z0), glm::vec3(3.8f, 15.5f - 5.2f, T), b.StoneColor(0.5f));
    b.Mesh().AddBox(glm::vec3(0.0f, 5.0f, z0 - 0.2f), glm::vec3(4.4f, 0.5f, T + 0.4f), b.StoneColor(0.6f));

    // Step up to the door, and the floor.
    b.SolidBox(glm::vec3(0.0f, 0.15f, z0 - 2.2f), glm::vec3(5.0f, 0.3f, 2.0f), b.StoneColor(0.2f));
    b.SolidBox(glm::vec3(0.0f, 0.06f, (z0 + z1) * 0.5f), glm::vec3(x1 - x0 - 1.0f, 0.12f, z1 - z0 - 1.0f), glm::vec4(glm::vec3(0.30f, 0.29f, 0.27f) * 0.55f, 1.0f));

    // The roof burned and fell in: blackened beams lying across the hall and leaning on walls.
    for (int i = 0; i < 9; ++i) {
        const float z = b.R(z0 + 1.5f, z1 - 1.5f);
        if (b.Chance(0.4f)) {
            b.Log({x0 + 1.0f, b.R(8.0f, 15.0f), z}, {b.R(-2.0f, 4.0f), 0.2f, z + b.R(-3.0f, 3.0f)}, 0.25f, b.WoodColor(1.0f));
        } else {
            b.Log({b.R(-9.0f, -4.0f), 0.25f, z}, {b.R(3.0f, 9.0f), 0.25f, z + b.R(-4.0f, 4.0f)}, 0.25f, b.WoodColor(1.0f));
        }
    }
    for (float x = -8.0f; x <= 4.0f; x += 4.0f) {
        b.Beam({x, H - 0.8f, z0 + 0.5f}, {x + b.R(-0.5f, 0.5f), H - 0.8f, z1 - 0.5f}, 0.4f, b.WoodColor(1.0f));
    }
    b.RubblePile({7.0f, 0.0f, 13.0f}, 4.0f, 45, 0.6f);
    b.RubblePile({13.5f, 0.0f, 15.0f}, 4.0f, 40, 0.5f);
    b.Fire({-3.0f, 0.15f, 17.0f}, 1.5f, 20.0f);
}

void BuildCourtyard(PropBuilder& b)
{
    b.Well({-8.0f, 0.0f, -6.0f});

    // Jones's smelter in the south-east corner, its mouth toward the middle of the yard.
    b.Smelter({game::kSmelterPosition.x, 0.0f, game::kSmelterPosition.y}, -glm::quarter_pi<float>());

    // Supply carts: one burning, one abandoned.
    b.Cart({-14.0f, 0.0f, -18.0f}, 0.4f, 0.9f, true);
    b.Fire({-14.0f, 0.5f, -18.0f}, 1.1f, 15.0f);
    b.Cart({16.0f, 0.0f, -20.0f}, -0.9f, 0.15f, false);
    b.Crate({18.5f, 0.0f, -17.0f}, 1.1f);
    b.Crate({19.3f, 0.0f, -18.4f}, 0.9f);

    // Barrels and stores along the west wall.
    for (int i = 0; i < 8; ++i) {
        b.Barrel({-25.5f + b.R(-0.8f, 0.8f), 0.0f, -8.0f + static_cast<float>(i) * 1.1f}, b.Chance(0.3f), b.Chance(0.3f) ? 0.7f : 0.0f);
    }
    for (int i = 0; i < 5; ++i) {
        b.Crate({-24.0f + b.R(-1.0f, 1.0f), 0.0f, 3.0f + static_cast<float>(i) * 1.3f}, b.R(0.8f, 1.2f), b.R(0.0f, 0.6f));
    }

    // Smouldering debris in the middle of the yard.
    b.Fire({10.0f, 0.1f, -8.0f}, 0.7f, 11.0f);
    b.Fire({26.0f, 1.0f, -1.0f}, 0.8f, 12.0f);

    // Fallen defenders' gear.
    for (int i = 0; i < 14; ++i) {
        const glm::vec3 p(b.R(-20.0f, 22.0f), 0.0f, b.R(-24.0f, 2.0f));
        if (b.Chance(0.5f)) {
            b.Shield(p);
        } else {
            b.Spear(p);
        }
    }

    // Torn banners on the inside of the south wall.
    b.Banner({-20.0f, 9.3f, -28.4f}, 4.5f, 0.0f, 0.0f);
    b.Banner({-12.0f, 9.3f, -28.4f}, 2.2f, 0.0f, 0.6f);
    b.Banner({16.0f, 9.3f, -28.4f}, 4.2f, 0.0f, 0.1f);

    for (int i = 0; i < 14; ++i) {
        b.ScorchMark(b.R(-25.0f, 25.0f), b.R(-25.0f, 5.0f), b.R(0.8f, 2.0f));
    }
}

void BuildBattlefield(PropBuilder& b)
{
    // Siege ladders still against the south wall.
    b.Ladder({-18.0f, 0.0f, -34.5f}, {-18.5f, 9.8f, -31.4f}, 0.9f, 0.3f);
    b.Ladder({20.0f, 0.0f, -34.8f}, {19.6f, 9.6f, -31.4f}, 0.9f, 0.7f);
    b.Ladder({-10.5f, 0.0f, -36.0f}, {-13.0f, 0.4f, -42.0f}, 0.9f, 0.5f); // knocked down

    // Arrows in the ground before the gate and stuck in the wall.
    for (int i = 0; i < 90; ++i) {
        const float x = b.R(-22.0f, 22.0f);
        const float z = b.R(-58.0f, -33.0f);
        b.Arrow({x, Ground(x, z) - 0.15f, z}, glm::vec3(b.R(-0.3f, 0.3f), -1.0f, b.R(0.3f, 0.9f)));
    }
    for (int i = 0; i < 40; ++i) {
        const glm::vec3 tip(b.R(-25.0f, 25.0f), b.R(1.0f, 8.5f), -31.4f);
        if (std::abs(tip.x) < 5.0f) {
            continue;
        }
        b.Arrow(tip, glm::vec3(b.R(-0.3f, 0.3f), b.R(-0.4f, 0.1f), 1.0f));
    }

    // Banners hanging on the outer face of the gatehouse.
    b.Banner({-7.5f, 12.5f, -34.1f}, 5.5f, 0.0f, 0.15f);
    b.Banner({7.5f, 12.5f, -34.1f}, 3.0f, 0.0f, 0.5f);

    // Siege line of sharpened stakes across the approach, broken where roads pass.
    for (float x = -70.0f; x <= 70.0f; x += 1.3f) {
        const float z = -72.0f + 0.004f * x * x + b.R(-0.4f, 0.4f);
        if (RoadDistance(x, z) < 6.0f || b.Chance(0.15f)) {
            continue;
        }
        b.Stake({x, Ground(x, z), z}, glm::vec3(b.R(-0.15f, 0.15f), 0.0f, b.R(0.45f, 0.7f)), b.R(1.8f, 2.6f), b.R(0.35f, 1.0f));
    }

    // Wrecked catapult.
    {
        const glm::vec3 p(-26.0f, Ground(-26.0f, -86.0f), -86.0f);
        const glm::vec4 wood = b.WoodColor(0.85f);
        b.Mesh().AddBox(Transform(p + glm::vec3(-1.4f, 0.8f, 0.0f), glm::vec3(0.4f, 0.4f, 6.0f), 0.0f, 0.0f, 0.1f), wood);
        b.Mesh().AddBox(Transform(p + glm::vec3(1.4f, 0.6f, 0.0f), glm::vec3(0.4f, 0.4f, 6.0f), 0.0f, 0.0f, 0.1f), wood);
        for (float z : {-2.6f, 0.0f, 2.6f}) {
            b.Mesh().AddBox(p + glm::vec3(0.0f, 0.75f, z), glm::vec3(3.2f, 0.3f, 0.3f), wood);
        }
        b.Beam(p + glm::vec3(-1.4f, 0.8f, -1.0f), p + glm::vec3(-0.2f, 4.0f, 0.2f), 0.35f, wood);
        b.Beam(p + glm::vec3(1.4f, 0.6f, -1.0f), p + glm::vec3(0.2f, 3.1f, 0.0f), 0.35f, wood); // snapped
        b.Beam(p + glm::vec3(0.0f, 0.3f, 3.0f), p + glm::vec3(0.8f, 1.6f, -5.0f), 0.4f, wood);  // fallen throwing arm
        for (int i = 0; i < 3; ++i) {
            const float zx = i < 2 ? -2.0f : 2.0f;
            const float side = i == 1 ? 1.0f : -1.0f;
            b.Mesh().AddCylinder(Transform(p + glm::vec3(1.75f * side, 0.6f, zx), glm::vec3(1.3f, 0.2f, 1.3f), 0.0f, 0.0f, kPi * 0.5f), 12, wood);
        }
        b.Collision().AddBox(p + glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(3.6f, 2.0f, 6.2f));
        b.Fire(p + glm::vec3(0.3f, 0.6f, 0.5f), 1.2f, 16.0f);
        b.Rock(p + glm::vec3(4.0f, 0.5f, 3.0f), 1.3f, 0.0f, true); // unused shot
        b.Rock(p + glm::vec3(4.8f, 0.4f, 1.6f), 1.1f, 0.0f, true);
    }

    // Ruined siege camp along the road further south.
    for (int i = 0; i < 11; ++i) {
        const float z = b.R(-140.0f, -100.0f);
        const float side = b.Chance(0.5f) ? -1.0f : 1.0f;
        const float x = RoadCenterX(z) + side * b.R(8.0f, 30.0f);
        if (RoadDistance(x, z) < 5.0f) {
            continue;
        }
        b.Tent({x, Ground(x, z), z}, b.Chance(0.45f), b.Chance(0.4f) ? b.R(0.5f, 0.9f) : 0.0f);
    }
    {
        const float x = RoadCenterX(-108.0f) + 12.0f;
        b.Fire({x, Ground(x, -108.0f) + 0.05f, -108.0f}, 0.9f, 14.0f);
    }

    // Dead, burnt trees on the battlefield.
    for (int i = 0; i < 40; ++i) {
        const float x = b.R(-90.0f, 90.0f);
        const float z = b.R(-150.0f, 40.0f);
        if (std::max(std::abs(x), std::abs(z)) < 48.0f || RoadDistance(x, z) < 7.0f || IslandCliffDistance(x, z) < 8.0f) {
            continue;
        }
        b.DeadTree({x, Ground(x, z), z});
    }

    // Loose rocks along the cliff edge.
    for (int i = 0; i < 120; ++i) {
        const float x = b.R(-150.0f, 140.0f);
        const float z = b.R(-150.0f, 90.0f);
        const float e = IslandCliffDistance(x, z);
        if (e > 1.0f && e < 7.0f) {
            const float size = b.R(0.5f, 2.0f);
            b.Rock({x, Ground(x, z) + 0.2f, z}, size, 0.0f, size > 1.2f);
        }
    }

    for (const Crater& c : kCraters) {
        b.RubblePile({c.x, Ground(c.x, c.z) - 0.6f, c.z}, c.radius * 0.6f, 8, 0.6f);
    }
}

// =============================================================================================
// The abandoned village
// =============================================================================================

// Lowest ground under a rectangle, so buildings never float.
float BaseHeight(glm::vec2 c, float w, float d, float yaw)
{
    float lowest = Ground(c.x, c.y);
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    for (float sx : {-0.5f, 0.5f}) {
        for (float sz : {-0.5f, 0.5f}) {
            const float lx = sx * w, lz = sz * d;
            lowest = std::min(lowest, Ground(c.x + lx * cs + lz * sn, c.y - lx * sn + lz * cs));
        }
    }
    return lowest;
}

// Yaw so a building's door (local +Z) faces the given direction.
float FacingYaw(glm::vec2 dir) { return std::atan2(dir.x, dir.y); }

// A small grove of trees the player can fell, at the edge of the village nearest the castle.
// The spots are kept clear of the ordinary (scenery) trees.
std::vector<glm::vec4> PlanGrove(std::vector<Clearing>& clearings)
{
    // Its own random numbers, so the rest of the scenery comes out the same as before.
    std::mt19937 rng(4242u);
    auto R = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    const glm::vec2 center = kGroveCenter;
    std::vector<glm::vec4> trees;
    for (int i = 0; i < 400 && trees.size() < 6; ++i) {
        const float a = R(0.0f, 2.0f * kPi);
        const float r = R(0.0f, 11.0f);
        const float x = center.x + std::cos(a) * r, z = center.y + std::sin(a) * r;
        if (RoadDistance(x, z) < 6.0f || IslandCliffDistance(x, z) < 8.0f || !IsClear(clearings, x, z, 3.0f)) {
            continue;
        }
        trees.emplace_back(x, Ground(x, z), z, R(6.5f, 8.5f));
        clearings.push_back({{x, z}, 2.0f});
    }
    return trees;
}

void BuildVillage(PropBuilder& b, std::vector<Clearing>& clearings)
{
    using State = PropBuilder::HouseState;
    struct HouseSpot {
        glm::vec2 pos;
        glm::vec2 facing;
        float w, d;
        State state;
    };
    const glm::vec2 N{0, 1}, S{0, -1}, E{1, 0}, W{-1, 0};
    const HouseSpot houses[] = {
        {{-92.0f, -57.0f}, N, 6.0f, 8.0f, State::Intact},
        {{-100.0f, -31.0f}, S, 5.5f, 7.5f, State::Burned},
        {{-106.0f, -58.0f}, N, 6.0f, 9.0f, State::Collapsed},
        {{-131.0f, -54.0f}, N, 6.5f, 8.0f, State::Intact},
        {{-138.0f, -23.0f}, S, 6.0f, 8.0f, State::Burned},
        {{-148.0f, -48.0f}, N, 5.5f, 7.0f, State::Intact},
        {{-162.0f, -18.0f}, S, 6.0f, 8.0f, State::Collapsed},
        {{-107.0f, -16.0f}, W, 6.0f, 8.0f, State::Intact},
        {{-136.0f, -5.0f}, E, 5.5f, 7.0f, State::Burned},
        {{-100.0f, -76.0f}, W, 6.0f, 8.0f, State::Intact},
        {{-125.0f, -80.0f}, E, 5.5f, 7.5f, State::Burned},
        {{-175.0f, -40.0f}, E, 6.0f, 8.5f, State::Intact},
    };

    for (const HouseSpot& h : houses) {
        const float yaw = FacingYaw(h.facing);
        const float base = BaseHeight(h.pos, h.w + 1.0f, h.d + 1.0f, yaw);
        b.House({h.pos.x, base, h.pos.y}, yaw, h.w, h.d, h.state);
        clearings.push_back({h.pos, std::max(h.w, h.d) * 0.75f + 1.5f});

        // A woodpile or barrels beside most houses.
        const glm::vec2 side = glm::vec2(h.facing.y, -h.facing.x) * (h.w * 0.5f + 1.4f);
        const glm::vec2 p = h.pos + side;
        if (b.Chance(0.5f)) {
            b.Woodpile({p.x, Ground(p.x, p.y), p.y}, yaw);
        } else {
            b.Barrel({p.x, Ground(p.x, p.y), p.y}, b.Chance(0.3f));
            b.Barrel({p.x + 0.9f, Ground(p.x + 0.9f, p.y + 0.4f), p.y + 0.4f}, false);
        }
    }

    // Two houses are still smouldering.
    b.Fire({-100.0f, BaseHeight({-100.0f, -31.0f}, 6.5f, 8.5f, 0.0f) + 0.2f, -31.5f}, 0.8f, 12.0f);
    b.Fire({-136.5f, BaseHeight({-136.0f, -5.0f}, 6.5f, 8.0f, 0.0f) + 0.2f, -5.0f}, 0.7f, 11.0f);

    // Garden fences behind some houses.
    auto fenceRect = [&](glm::vec2 c, glm::vec2 half, float broken) {
        const glm::vec2 corners[] = {c + glm::vec2(-half.x, -half.y), c + glm::vec2(half.x, -half.y), c + glm::vec2(half.x, half.y),
            c + glm::vec2(-half.x, half.y)};
        for (int i = 0; i < 4; ++i) {
            const glm::vec2 a = corners[i], e = corners[(i + 1) % 4];
            b.Fence({a.x, 0.0f, a.y}, {e.x, 0.0f, e.y}, broken);
        }
    };
    fenceRect({-92.0f, -68.0f}, {5.0f, 3.5f}, 0.35f);
    fenceRect({-131.0f, -65.0f}, {5.5f, 4.0f}, 0.5f);
    fenceRect({-148.0f, -58.0f}, {4.5f, 3.5f}, 0.25f);

    // The village square: a well and market stalls, abandoned mid-trade.
    const glm::vec2 square = kVillageCenter;
    b.Well({square.x - 4.0f, Ground(square.x - 4.0f, square.y - 7.0f), square.y - 7.0f});
    b.MarketStall({square.x + 6.0f, Ground(square.x + 6.0f, square.y - 8.0f), square.y - 8.0f}, FacingYaw(N), false);
    b.MarketStall({square.x - 9.0f, Ground(square.x - 9.0f, square.y + 7.0f), square.y + 7.0f}, FacingYaw(S), false);
    b.MarketStall({square.x + 9.0f, Ground(square.x + 9.0f, square.y + 7.0f), square.y + 7.0f}, FacingYaw(S) + 0.3f, true);
    clearings.push_back({square, 13.0f});
    b.Cart({-142.0f, Ground(-142.0f, -36.0f), -36.0f}, 0.35f, 0.0f, false);
    for (int i = 0; i < 6; ++i) {
        const float x = square.x + b.R(-8.0f, 8.0f), z = square.y + b.R(-5.0f, 5.0f);
        if (RoadDistance(x, z) > 1.5f) {
            b.Crate({x, Ground(x, z), z}, b.R(0.6f, 0.9f), b.R(0.0f, 0.3f));
        }
    }

    // Chapel and graveyard on the south-west edge of the village.
    const glm::vec2 chapel{-152.0f, -66.0f};
    b.Chapel({chapel.x, BaseHeight(chapel, 9.0f, 20.0f, 0.0f), chapel.y}, FacingYaw(N));
    clearings.push_back({chapel + glm::vec2(0.0f, -1.5f), 12.0f});
    const glm::vec2 graveyard{-170.0f, -66.0f};
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 5; ++col) {
            if (b.Chance(0.2f)) continue;
            const float x = graveyard.x - 4.0f + static_cast<float>(col) * 2.0f + b.R(-0.3f, 0.3f);
            const float z = graveyard.y - 6.0f + static_cast<float>(row) * 3.2f + b.R(-0.3f, 0.3f);
            b.Gravestone({x, Ground(x, z), z}, b.R(-0.15f, 0.15f));
        }
    }
    fenceRect(graveyard, {6.5f, 8.5f}, 0.2f);
    clearings.push_back({graveyard, 9.0f});

    // Fields south of the village, with a scarecrow and haystacks.
    b.CropRows({-128.0f, 0.0f, -112.0f}, 0.0f, 14.0f, 18.0f);
    b.CropRows({-104.0f, 0.0f, -114.0f}, 0.15f, 12.0f, 16.0f);
    fenceRect({-121.0f, -103.0f}, {8.0f, 10.0f}, 0.4f);
    b.Scarecrow({-121.0f, Ground(-121.0f, -102.0f), -102.0f});
    clearings.push_back({{-121.0f, -103.0f}, 12.0f});
    clearings.push_back({{-97.0f, -106.0f}, 10.0f});
    // Room for Chum's pig pen (built last, so it doesn't change the rest of the scenery), and for Chum.
    clearings.push_back({kPigPenCenter, 9.5f});
    clearings.push_back({kHillCenter, kHillPlateauRadius + 2.0f}); // the monastery
    // The mine: its yard, and the ridge over the tunnel and chamber.
    clearings.push_back({MineWorld(0.0f, -6.0f), 17.0f});
    clearings.push_back({MineWorld(0.0f, 12.0f), 7.0f});
    clearings.push_back({MineWorld(0.0f, kMineChamberDepth), kMineChamberRadius + 4.0f});
    clearings.push_back({kPigPenCenter + glm::vec2(0.0f, -kPigPenHalfSize.y - 2.0f), 3.0f});
    for (const glm::vec2 h : {glm::vec2(-108.0f, -95.0f), glm::vec2(-104.0f, -93.0f), glm::vec2(-135.0f, -96.0f)}) {
        b.Haystack({h.x, Ground(h.x, h.y), h.y});
        clearings.push_back({h, 2.5f});
    }
}

// =============================================================================================
// Woods, bushes, grass and boulders
// =============================================================================================

void BuildNature(PropBuilder& b, const std::vector<Clearing>& clearings)
{
    auto blocked = [&](float x, float z, float margin) {
        return std::max(std::abs(x), std::abs(z)) < 58.0f || RoadDistance(x, z) < 4.5f + margin || IslandCliffDistance(x, z) < 7.0f ||
               !IsClear(clearings, x, z, margin);
    };

    // Woodland: dense to the west and south, thinning toward the battlefield.
    int trees = 0;
    for (int i = 0; i < 9000 && trees < 1600; ++i) {
        const float x = b.R(-340.0f, 70.0f);
        const float z = b.R(-340.0f, 40.0f);
        if (blocked(x, z, 1.0f)) {
            continue;
        }
        const float dist = std::sqrt(x * x + z * z);
        const float patches = glm::smoothstep(0.38f, 0.62f, Fbm(x * 0.009f + 11.0f, z * 0.009f - 4.0f, 3));
        const float woods = std::max(patches, glm::smoothstep(-160.0f, -230.0f, x) * 0.8f);
        const float nearVillage = glm::length(glm::vec2(x, z) - kVillageCenter) < kVillageRadius ? 0.15f : 1.0f;
        const float density = woods * glm::smoothstep(70.0f, 150.0f, dist) * nearVillage;
        if (b.R(0.0f, 1.0f) > density) {
            continue;
        }
        const glm::vec3 p(x, Ground(x, z), z);
        if (Fbm(x * 0.012f + 50.0f, z * 0.012f, 2) > 0.52f) {
            b.PineTree(p, b.R(7.0f, 15.0f));
        } else {
            b.BroadleafTree(p, b.R(6.0f, 11.0f));
        }
        ++trees;
    }

    // Orchard trees and a few old oaks around the village.
    for (int i = 0; i < 24; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi);
        const float r = b.R(18.0f, kVillageRadius);
        const float x = kVillageCenter.x + std::cos(a) * r, z = kVillageCenter.y + std::sin(a) * r;
        if (!blocked(x, z, 1.5f)) {
            b.BroadleafTree({x, Ground(x, z), z}, b.R(5.0f, 9.0f));
        }
    }

    // Bushes, grass and boulders scattered through the greener land.
    for (int i = 0; i < 900; ++i) {
        const float x = b.R(-300.0f, 60.0f), z = b.R(-300.0f, 40.0f);
        if (!blocked(x, z, 0.5f) && glm::length(glm::vec2(x, z)) > 85.0f) {
            b.Bush({x, Ground(x, z), z}, b.R(0.6f, 1.6f));
        }
    }
    for (int i = 0; i < 9000; ++i) {
        const float x = b.R(-260.0f, 60.0f), z = b.R(-260.0f, 40.0f);
        const float dist = glm::length(glm::vec2(x, z));
        if (dist < 80.0f || RoadDistance(x, z) < 2.5f || IslandCliffDistance(x, z) < 5.0f || !IsClear(clearings, x, z, -1.0f)) {
            continue;
        }
        if (b.R(0.0f, 1.0f) < glm::smoothstep(80.0f, 140.0f, dist) * (0.4f + 0.6f * Fbm(x * 0.05f, z * 0.05f, 2))) {
            b.GrassTuft({x, Ground(x, z), z});
        }
    }
    for (int i = 0; i < 140; ++i) {
        const float x = b.R(-330.0f, 70.0f), z = b.R(-330.0f, 40.0f);
        if (!blocked(x, z, 1.0f)) {
            const float size = b.R(0.8f, 3.2f);
            b.Rock({x, Ground(x, z) + size * 0.15f, z}, size, 0.0f, size > 1.2f);
        }
    }
}

// =============================================================================================
// The east woods, past the village: a deep forest, the path through it, and the Wizard's Tower
// =============================================================================================

// Built after everything else, so the rest of the island comes out exactly as it was.
void BuildEastWoods(PropBuilder& b)
{
    // Only on the new land (the island as it was already has its own scenery).
    // (The land as it was then: the guild's headland, added later, gets its own scenery in BuildHeroesGuild.)
    auto newLand = [](float x, float z, float margin) { return EastWoodsCliffDistance(x, z) > 7.0f + margin && IslandCliffDistance(x, z) < 6.0f; };
    // The guild's path was cut through these woods later: what grew where it runs is built and thrown away, so
    // the random numbers (and with them everything else here) come out as they always did.
    // Trees stand well back from it, so their crowns don't hang over the way (a click on one means "chop it").
    auto onGuildPath = [](float x, float z, float margin) { return GuildPathDistance(x, z) < 6.5f + margin; };
    auto open = [](float x, float z, float margin) {
        return ForestPathDistance(x, z) > 3.2f + margin && glm::length(glm::vec2(x, z) - kWizardTower) > kWizardTowerClearing + margin &&
               glm::length(glm::vec2(x, z) - kLakeCenter) > kLakeRadius + 15.0f + margin;
    };

    // The forest: thick and old, pines and broadleaves mixed, with a few dead trees.
    int trees = 0;
    for (int i = 0; i < 12000 && trees < 1100; ++i) {
        const float x = b.R(-400.0f, -200.0f), z = b.R(-140.0f, 50.0f);
        if (!newLand(x, z, 0.0f) || !open(x, z, 1.0f)) continue;
        const float patches = 0.55f + 0.45f * glm::smoothstep(0.3f, 0.6f, Fbm(x * 0.02f - 7.0f, z * 0.02f + 3.0f, 3));
        if (b.R(0.0f, 1.0f) > patches) continue;
        const glm::vec3 p(x, Ground(x, z), z);
        const float kind = Fbm(x * 0.015f + 70.0f, z * 0.015f, 2);
        auto grow = [&] {
            if (b.Chance(0.03f)) {
                b.DeadTree(p);
            } else if (kind > 0.5f) {
                b.PineTree(p, b.R(9.0f, 17.0f));
            } else {
                b.BroadleafTree(p, b.R(7.0f, 13.0f));
            }
        };
        if (onGuildPath(x, z, 1.0f)) {
            b.Hidden(grow);
        } else {
            grow();
        }
        ++trees;
    }

    // Undergrowth: bushes, long grass and mossy boulders, thinner on the path.
    for (int i = 0; i < 700; ++i) {
        const float x = b.R(-400.0f, -200.0f), z = b.R(-140.0f, 50.0f);
        if (newLand(x, z, 0.0f) && open(x, z, -0.5f)) {
            if (onGuildPath(x, z, 0.0f)) {
                b.Hidden([&] { b.Bush({x, Ground(x, z), z}, b.R(0.6f, 1.8f)); });
            } else {
                b.Bush({x, Ground(x, z), z}, b.R(0.6f, 1.8f));
            }
        }
    }
    for (int i = 0; i < 6000; ++i) {
        const float x = b.R(-400.0f, -200.0f), z = b.R(-140.0f, 50.0f);
        if (newLand(x, z, -2.0f) && ForestPathDistance(x, z) > 1.8f && glm::length(glm::vec2(x, z) - kLakeCenter) > kLakeRadius + 2.0f) {
            if (GuildPathDistance(x, z) < 1.8f) {
                b.Hidden([&] { b.GrassTuft({x, Ground(x, z), z}); });
            } else {
                b.GrassTuft({x, Ground(x, z), z});
            }
        }
    }
    for (int i = 0; i < 70; ++i) {
        const float x = b.R(-400.0f, -200.0f), z = b.R(-140.0f, 50.0f);
        if (newLand(x, z, 0.0f) && open(x, z, 1.0f)) {
            const float size = b.R(0.8f, 3.0f);
            if (onGuildPath(x, z, 1.0f)) {
                b.Hidden([&] { b.Rock({x, Ground(x, z) + size * 0.15f, z}, size, 0.0f, false); });
            } else {
                b.Rock({x, Ground(x, z) + size * 0.15f, z}, size, 0.0f, size > 1.2f);
            }
        }
    }

    // Lanterns along the last stretch of the path, lit by the wizard for whoever finds the way.
    for (const float t : {0.35f, 0.62f, 0.86f}) {
        const glm::vec2 a = kForestPath[3], c = kForestPath[5];
        const glm::vec2 p = glm::mix(a, c, t) + glm::vec2(0.0f, 2.6f);
        b.Lantern({p.x, Ground(p.x, p.y), p.y}, 2.2f, true);
    }
    // A signpost where the path leaves the village lane.
    {
        const glm::vec2 s = kForestPath[0] + glm::vec2(-3.0f, 3.5f);
        const glm::vec3 base(s.x, Ground(s.x, s.y), s.y);
        b.Beam(base - glm::vec3(0, 0.3f, 0), base + glm::vec3(0, 2.2f, 0), 0.14f, b.WoodColor());
        b.Mesh().AddBox(Transform(base + glm::vec3(-0.6f, 1.8f, 0.0f), {1.3f, 0.3f, 0.08f}, 0.2f), b.WoodColor());
        b.Collision().AddCylinder(s, 0.15f, base.y - 0.3f, base.y + 2.2f);
    }

    // Willows and alders leaning over the lake, round the open bank.
    for (int i = 0, placed = 0; i < 200 && placed < 14; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = b.R(kLakeRadius + 6.0f, kLakeRadius + 14.0f);
        const float x = kLakeCenter.x + std::cos(a) * r, z = kLakeCenter.y + std::sin(a) * r;
        const glm::vec2 hut = kLakeCenter + glm::vec2(std::cos(-1.44f), std::sin(-1.44f)) * (kLakeRadius + 10.5f);
        if (ForestPathDistance(x, z) < 4.0f || glm::distance(glm::vec2(x, z), hut) < 9.0f || glm::distance(glm::vec2(x, z), kJettyStart) < 5.0f) continue;
        b.BroadleafTree({x, Ground(x, z), z}, b.R(6.0f, 9.0f));
        ++placed;
    }
    b.Lake();

    // The tower, its door looking back down the path.
    const glm::vec2 toPath = glm::normalize(kForestPath[5] - kWizardTower);
    b.WizardTower(kWizardTower, Ground(kWizardTower.x, kWizardTower.y), std::atan2(toPath.y, toPath.x));
}

// =============================================================================================
// South of the tower: the long path over the neck of land, the headland, and the Heroes' Guild
// =============================================================================================

void BuildHeroesGuild(PropBuilder& b)
{
    // Only on the headland (the woods already have their trees), off the path and the guild's terrace.
    auto headland = [](float x, float z, float margin) { return CliffDistance(x, z) > 7.0f + margin && EastWoodsCliffDistance(x, z) < 6.0f; };
    auto open = [](float x, float z, float margin) {
        // Clear of the terrace wall, and a wider glade in front of the gate so the hall can be seen from the path.
        return GuildPathDistance(x, z) > 6.5f + margin && glm::length(glm::vec2(x, z) - kHeroesGuild) > kGuildGrounds + 6.0f + margin &&
               glm::length(glm::vec2(x, z) - (kHeroesGuild + glm::vec2(0.0f, 32.0f))) > 16.0f + margin;
    };
    for (int i = 0, trees = 0; i < 6000 && trees < 260; ++i) {
        const float x = b.R(-410.0f, -290.0f), z = b.R(-215.0f, -105.0f);
        if (!headland(x, z, 0.0f) || !open(x, z, 1.0f)) continue;
        const glm::vec3 p(x, Ground(x, z), z);
        // Wind off the sea: more pines, and a few trees that died standing.
        if (b.Chance(0.08f)) {
            b.DeadTree(p);
        } else if (b.Chance(0.65f)) {
            b.PineTree(p, b.R(8.0f, 15.0f));
        } else {
            b.BroadleafTree(p, b.R(6.0f, 11.0f));
        }
        ++trees;
    }
    for (int i = 0; i < 1800; ++i) {
        const float x = b.R(-410.0f, -290.0f), z = b.R(-215.0f, -105.0f);
        if (headland(x, z, -2.0f) && GuildPathDistance(x, z) > 1.8f && glm::length(glm::vec2(x, z) - kHeroesGuild) > 24.0f) b.GrassTuft({x, Ground(x, z), z});
    }
    for (int i = 0; i < 160; ++i) {
        const float x = b.R(-410.0f, -290.0f), z = b.R(-215.0f, -105.0f);
        if (headland(x, z, 0.0f) && open(x, z, -0.5f)) b.Bush({x, Ground(x, z), z}, b.R(0.6f, 1.6f));
    }
    // Along the way: old waymarker stones, leaning and mossy, each with a gilded star long dulled.
    for (const float t : {0.18f, 0.45f, 0.72f, 0.93f}) {
        const std::size_t n = std::size(kGuildPath);
        const float at = t * static_cast<float>(n - 1);
        const std::size_t i = std::min(static_cast<std::size_t>(at), n - 2);
        const glm::vec2 a = kGuildPath[i], c = kGuildPath[i + 1];
        const glm::vec2 dir = glm::normalize(c - a);
        const glm::vec2 p = glm::mix(a, c, at - static_cast<float>(i)) + glm::vec2(dir.y, -dir.x) * 3.0f;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        const float lean = b.R(-0.15f, 0.15f);
        b.Mesh().AddBox(Transform(base + glm::vec3(0, 0.8f, 0), {0.7f, 1.9f, 0.45f}, std::atan2(dir.x, dir.y), lean, lean * 0.5f), glm::vec4(0.5f, 0.47f, 0.4f, 1.0f));
        b.Mesh().AddBox(Transform(base + glm::vec3(0, 1.4f, 0), {0.3f, 0.3f, 0.5f}, std::atan2(dir.x, dir.y), lean, kPi * 0.25f), glm::vec4(0.45f, 0.35f, 0.12f, 1.0f));
        b.Collision().AddCylinder(p, 0.35f, base.y - 0.3f, base.y + 1.8f);
    }
    b.HeroesGuild();
}

// =============================================================================================
// The hill behind the pig pen: the path up it, and the monastery on top
// =============================================================================================

// Everything along the way up, built after the rest so the island's other scenery stays as it was.
void BuildHill(PropBuilder& b)
{
    const glm::vec3 kWildflowers[] = {{0.55f, 0.5f, 0.12f}, {0.45f, 0.18f, 0.5f}, {0.6f, 0.6f, 0.55f}, {0.6f, 0.2f, 0.12f}, {0.25f, 0.3f, 0.6f}};
    float along = 0.0f;
    const std::size_t points = std::size(kHillPath);
    auto pathPoint = [&](float t, glm::vec2& dir) {
        // A point a fraction t of the way along the path, and the way it runs there.
        float total = 0.0f;
        for (std::size_t i = 0; i + 1 < points; ++i) total += glm::distance(kHillPath[i], kHillPath[i + 1]);
        float want = t * total;
        for (std::size_t i = 0; i + 1 < points; ++i) {
            const float len = glm::distance(kHillPath[i], kHillPath[i + 1]);
            if (want <= len || i + 2 == points) {
                dir = (kHillPath[i + 1] - kHillPath[i]) / len;
                return kHillPath[i] + dir * std::min(want, len);
            }
            want -= len;
        }
        dir = {0.0f, 1.0f};
        return kHillPath[0];
    };
    auto pathDistance = [&](float x, float z) {
        float best = 1e9f;
        for (std::size_t i = 0; i + 1 < points; ++i) {
            const glm::vec2 a = kHillPath[i], ab = kHillPath[i + 1] - a;
            const float t = std::clamp(glm::dot(glm::vec2(x, z) - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
            best = std::min(best, glm::distance(glm::vec2(x, z), a + ab * t));
        }
        return best;
    };
    (void)along;

    // Along the path: edging stones, log steps set into the steeper climb, lanterns, a signpost at the bottom,
    // a bench looking back over the village, and a wayside shrine at the bend.
    for (float t = 0.02f; t < 0.99f; t += 0.018f) {
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(t, dir);
        const glm::vec2 side(-dir.y, dir.x);
        for (float s : {-1.0f, 1.0f}) {
            if (b.Chance(0.6f)) {
                const glm::vec2 e = p + side * s * b.R(2.0f, 2.5f);
                const float size = b.R(0.25f, 0.55f);
                b.Rock({e.x, Ground(e.x, e.y) + size * 0.1f, e.y}, size);
            }
        }
        if (t > 0.3f && static_cast<int>(t / 0.018f) % 2 == 0) {
            // A log step, half sunk into the path.
            const glm::vec3 l = {p.x - side.x * 1.4f, Ground(p.x - side.x * 1.4f, p.y - side.y * 1.4f) + 0.05f, p.y - side.y * 1.4f};
            const glm::vec3 r = {p.x + side.x * 1.4f, Ground(p.x + side.x * 1.4f, p.y + side.y * 1.4f) + 0.05f, p.y + side.y * 1.4f};
            b.Log(l, r, 0.11f, b.WoodColor(0.1f));
        }
    }
    for (float t : {0.08f, 0.33f, 0.58f, 0.82f}) {
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(t, dir);
        const glm::vec2 side(-dir.y, dir.x);
        const float s = t < 0.5f ? 1.0f : -1.0f;
        const glm::vec2 q = p + side * s * 2.75f;
        b.Lantern({q.x, Ground(q.x, q.y), q.y}, 2.3f, true);
    }
    {
        // Signpost at the foot of the path.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.03f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * -2.6f;
        const glm::vec3 base(q.x, Ground(q.x, q.y), q.y);
        b.Beam(base - glm::vec3(0, 0.3f, 0), base + glm::vec3(0, 2.4f, 0), 0.14f, b.WoodColor());
        b.Mesh().AddBox(base + glm::vec3(0.45f, 2.05f, 0.0f), {1.0f, 0.26f, 0.06f}, b.WoodColor(), std::atan2(-dir.y, dir.x) + 0.3f);
        b.Mesh().AddBox(base + glm::vec3(-0.4f, 1.65f, 0.0f), {0.9f, 0.24f, 0.06f}, b.WoodColor(), std::atan2(-dir.y, dir.x) + 2.6f);
        b.Collision().AddCylinder(q, 0.12f, base.y, base.y + 2.4f);
    }
    {
        // A bench at the first bend, facing back down over the village.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.22f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * 2.65f;
        const float y = Ground(q.x, q.y);
        const float yaw = std::atan2(-dir.y, dir.x);
        b.Mesh().AddBox({q.x, y + 0.45f, q.y}, {1.8f, 0.1f, 0.5f}, b.WoodColor(), yaw);
        b.Mesh().AddBox({q.x - dir.x * 0.0f, y + 0.8f, q.y}, {1.8f, 0.4f, 0.08f}, b.WoodColor(), yaw);
        for (float s : {-0.75f, 0.75f}) b.Mesh().AddBox({q.x + dir.x * s, y + 0.2f, q.y + dir.y * s}, {0.12f, 0.5f, 0.45f}, b.WoodColor(), yaw);
        b.Collision().AddBox({q.x, y + 0.5f, q.y}, {1.8f, 1.0f, 0.6f}, yaw);
    }
    {
        // A wayside shrine at the turn: a little roofed niche with a statue, candles and offered flowers.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.47f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * -4.6f;
        const float y = Ground(q.x, q.y);
        const float yaw = std::atan2(-dir.y, dir.x);
        const glm::vec4 stone = b.PaleStone();
        b.SolidBox({q.x, y + 0.9f, q.y}, {1.4f, 2.2f, 1.0f}, stone, yaw);
        b.Mesh().AddBox({q.x, y + 2.15f, q.y}, {1.8f, 0.2f, 1.4f}, b.PaleStone(), yaw);
        b.Statue({q.x + dir.x * 0.0f, y + 0.35f, q.y}, yaw + kPi * 0.5f, 0.7f);
        for (int i = 0; i < 4; ++i) {
            b.Candle({q.x + b.R(-0.5f, 0.5f) - dir.y * 0.7f, y, q.y + b.R(-0.5f, 0.5f) + dir.x * 0.7f}, b.R(0.12f, 0.25f), 0.04f);
        }
        for (int i = 0; i < 6; ++i) {
            const glm::vec3 f(q.x - dir.y * 0.9f + b.R(-0.6f, 0.6f), y + 0.08f, q.y + dir.x * 0.9f + b.R(-0.6f, 0.6f));
            b.Mesh().AddBox(f, glm::vec3(0.1f), glm::vec4(kWildflowers[i % 5], 1.0f));
        }
        b.WarmLight({q.x - dir.y * 0.8f, y + 0.6f, q.y + dir.x * 0.8f}, 0.5f, 5.0f);
    }

    // Fences either side of the path, from just above the pen to the monastery's gate, so the way up stays the way up.
    // The lanterns and the bench stand inside them; the shrine looks in over the fence from just outside.
    {
        constexpr float kFenceOffset = 3.3f; // close by the path's edge, where the ground is still level with it
        constexpr float kFenceHeight = 1.45f;
        for (float s : {-1.0f, 1.0f}) {
            glm::vec3 prev{};
            bool have = false;
            for (float t = 0.05f; t <= 1.0f; t += 0.012f) {
                glm::vec2 dir;
                const glm::vec2 p = pathPoint(t, dir);
                const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * s * kFenceOffset;
                if (glm::length(q - kHillCenter) < 22.0f) break; // close to the top: the last length is joined to the wall below
                const glm::vec3 here(q.x, Ground(q.x, q.y), q.y);
                if (have && glm::distance(glm::vec2(prev.x, prev.z), q) > 1.6f) {
                    b.Fence(prev, here, 0.0f, kFenceHeight);
                    prev = here;
                } else if (!have) {
                    prev = here;
                    have = true;
                }
            }
            // Run the last length straight onto the ring wall beside the gateway, whichever side is this fence's, leaving no gap.
            const glm::vec2 wa = kHillCenter + glm::vec2(-18.6f, 2.9f), wb = kHillCenter + glm::vec2(-18.6f, -2.9f);
            const glm::vec2 here(prev.x, prev.z);
            const glm::vec2 w = s > 0.0f ? wa : wb; // the path arrives heading north-east, so its left (+1) side is the north one
            for (int k = 1; k <= 3; ++k) {
                // In a few lengths, so each follows the ground.
                const glm::vec2 m = glm::mix(here, w, static_cast<float>(k) / 3.0f);
                const glm::vec3 next(m.x, Ground(m.x, m.y), m.y);
                b.Fence(prev, next, 0.0f, kFenceHeight);
                prev = next;
            }
        }
    }

    // The hillside: pines and broadleaf trees, bushes, ferns, outcrops of rock, wildflowers and long grass.
    auto onHill = [&](float x, float z) {
        const float hd = glm::length(glm::vec2(x, z) - kHillCenter);
        return hd > kHillPlateauRadius + 1.5f && hd < kHillRadius + 12.0f && IslandCliffDistance(x, z) > 6.0f &&
               glm::length(glm::vec2(x, z) - kPigPenCenter) > 11.0f;
    };
    int trees = 0;
    for (int i = 0; i < 1400 && trees < 85; ++i) {
        const float x = b.R(kHillCenter.x - 55.0f, kHillCenter.x + 55.0f), z = b.R(kHillCenter.y - 50.0f, kHillCenter.y + 40.0f);
        if (!onHill(x, z) || pathDistance(x, z) < 5.0f || RoadDistance(x, z) < 4.0f) continue;
        if (b.R(0.0f, 1.0f) > 0.45f + 0.55f * Fbm(x * 0.05f + 7.0f, z * 0.05f, 2)) continue;
        const glm::vec3 p(x, Ground(x, z), z);
        if (b.Chance(0.6f)) {
            b.PineTree(p, b.R(8.0f, 16.0f));
        } else {
            b.BroadleafTree(p, b.R(6.0f, 11.0f));
        }
        ++trees;
    }
    for (int i = 0; i < 500; ++i) {
        const float x = b.R(kHillCenter.x - 52.0f, kHillCenter.x + 52.0f), z = b.R(kHillCenter.y - 50.0f, kHillCenter.y + 40.0f);
        if (!onHill(x, z) || pathDistance(x, z) < 3.0f) continue;
        const float roll = b.R(0.0f, 1.0f);
        const glm::vec3 p(x, Ground(x, z), z);
        if (roll < 0.3f) {
            b.Bush(p, b.R(0.6f, 1.5f));
        } else if (roll < 0.5f) {
            // A fern: a fan of green fronds.
            for (int k = 0; k < 6; ++k) {
                const float a = kPi * 2.0f * static_cast<float>(k) / 6.0f + b.R(-0.3f, 0.3f);
                b.Mesh().AddBox(Transform(p + glm::vec3(std::cos(a) * 0.3f, 0.25f, std::sin(a) * 0.3f), {0.6f, 0.04f, 0.16f}, -a, 0.0f, 0.5f),
                    glm::vec4(0.06f, 0.14f, 0.04f, 1.0f) * b.R(0.9f, 1.3f));
            }
        } else if (roll < 0.8f) {
            // Wildflowers in little clumps.
            const glm::vec3 c = kWildflowers[static_cast<int>(b.R(0.0f, 4.99f))];
            for (int k = 0; k < 5; ++k) {
                const glm::vec3 f = p + glm::vec3(b.R(-0.5f, 0.5f), 0.0f, b.R(-0.5f, 0.5f));
                const float h = b.R(0.15f, 0.35f);
                b.Mesh().AddBox(f + glm::vec3(0, h * 0.5f, 0), {0.03f, h, 0.03f}, glm::vec4(0.06f, 0.12f, 0.04f, 1.0f));
                b.Mesh().AddBox(f + glm::vec3(0, h, 0), glm::vec3(0.09f), glm::vec4(c, 1.0f));
            }
        } else {
            b.GrassTuft(p);
        }
    }
    for (int i = 0; i < 30; ++i) {
        // Outcrops: grey rock breaking through the steep ground.
        const float x = b.R(kHillCenter.x - 42.0f, kHillCenter.x + 42.0f), z = b.R(kHillCenter.y - 42.0f, kHillCenter.y + 30.0f);
        if (!onHill(x, z) || pathDistance(x, z) < 4.5f) continue;
        for (int k = 0; k < 3; ++k) {
            const float size = b.R(0.9f, 2.6f);
            const float ox = x + b.R(-1.5f, 1.5f), oz = z + b.R(-1.5f, 1.5f);
            b.Rock({ox, Ground(ox, oz) + size * 0.1f, oz}, size, 0.0f, size > 1.4f);
        }
    }
    {
        // A fallen trunk by the path, grown over with mushrooms.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.66f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * 6.5f;
        const glm::vec3 a(q.x - dir.x * 2.5f, Ground(q.x - dir.x * 2.5f, q.y - dir.y * 2.5f) + 0.3f, q.y - dir.y * 2.5f);
        const glm::vec3 c(q.x + dir.x * 2.5f, Ground(q.x + dir.x * 2.5f, q.y + dir.y * 2.5f) + 0.3f, q.y + dir.y * 2.5f);
        b.Log(a, c, 0.32f, b.WoodColor(0.15f));
        for (int k = 0; k < 7; ++k) {
            const glm::vec3 m = glm::mix(a, c, b.R(0.1f, 0.9f)) + glm::vec3(b.R(-0.2f, 0.2f), 0.3f, b.R(-0.2f, 0.2f));
            b.Mesh().AddBox(m, {0.05f, 0.12f, 0.05f}, glm::vec4(0.6f, 0.56f, 0.45f, 1.0f));
            b.Mesh().AddCone(Transform(m + glm::vec3(0, 0.08f, 0), {0.2f, 0.1f, 0.2f}), 6, glm::vec4(0.45f, 0.12f, 0.06f, 1.0f));
        }
        b.Collision().AddBox((a + c) * 0.5f, {glm::distance(a, c), 0.6f, 0.6f}, std::atan2(-dir.y, dir.x));
    }

    // And on top, the monastery.
    b.Monastery(kHillCenter, kHillTop);
}

// =============================================================================================
// Lighting
// =============================================================================================

SceneLighting MakeLighting()
{
    // Late evening after the battle: a low, smoky sun in the west, painted warm, with cool violet in the shadows
    // and a deep blue sky overhead.
    SceneLighting l;
    l.sunDirection = glm::normalize(glm::vec3(-0.85f, 0.22f, 0.25f));
    l.sunColor = glm::vec3(1.5f, 0.76f, 0.38f);
    l.skyAmbient = glm::vec3(0.25f, 0.24f, 0.40f);
    l.groundAmbient = glm::vec3(0.13f, 0.08f, 0.05f);
    l.skyZenith = glm::vec3(0.07f, 0.09f, 0.21f);
    l.skyHorizon = glm::vec3(0.52f, 0.30f, 0.19f);
    l.fogDensity = 0.0042f;
    l.ocean = true;
    l.seaLevel = kSeaLevel;
    l.seaColor = glm::vec3(0.02f, 0.085f, 0.15f);
    l.coastMin = glm::vec2(-kWorldHalfSize);
    l.coastMax = glm::vec2(kWorldHalfSize);
    l.exposure = 1.0f;
    l.grade.saturation = 1.2f;
    l.shadowCenter = glm::vec3(0.0f);
    l.shadowExtent = 70.0f;
    return l;
}

// =============================================================================================
// Velthymyr burned (The Hero Returns): the same island after the dragon's servants have been through it
// =============================================================================================

float Hash(int x, int z)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

// Smooth noise, 0..1, varying over about `cell` metres.
float Noise(float x, float z, float cell)
{
    const float fx = x / cell, fz = z / cell;
    const int ix = static_cast<int>(std::floor(fx)), iz = static_cast<int>(std::floor(fz));
    const float tx = fx - static_cast<float>(ix), tz = fz - static_cast<float>(iz);
    const float sx = tx * tx * (3.0f - 2.0f * tx), sz = tz * tz * (3.0f - 2.0f * tz);
    const float a = glm::mix(Hash(ix, iz), Hash(ix + 1, iz), sx);
    const float b = glm::mix(Hash(ix, iz + 1), Hash(ix + 1, iz + 1), sx);
    return glm::mix(a, b, sz);
}

// The guild's headland was spared: Joshua is waiting there.
bool Spared(float x, float z) { return glm::distance(glm::vec2(x, z), kGuildLandCenter) < kGuildLandRadius + 6.0f; }

// How high the burnt and broken buildings still stand.
float RuinTop(float x, float z)
{
    const glm::vec2 p(x, z);
    const float n = Noise(x, z, 3.2f);
    // The castle, thrown down to jagged stumps of wall.
    if (std::abs(x) < 36.0f && z > -37.0f && z < 36.0f) return Ground(x, z) + 0.7f + 6.5f * n * n;
    // The monastery, burnt to the ground.
    if (glm::distance(p, kHillCenter) < 25.0f) return kHillTop + 0.25f + 2.2f * n;
    // The village, the chapel, Sam's hut by the mine and Tobin's by the lake.
    if (glm::distance(p, kVillageCenter) < 50.0f) return Ground(x, z) + 0.5f + 2.6f * n;
    if (glm::distance(p, glm::vec2(-152.0f, -66.0f)) < 12.0f) return Ground(x, z) + 1.0f + 3.0f * n;
    if (glm::distance(p, glm::vec2(-118.3f, -138.6f)) < 9.0f) return Ground(x, z) + 0.5f + 1.6f * n;
    if (glm::distance(p, FishermansHut()) < 6.5f) return Ground(x, z) + 0.4f + 1.3f * n;
    return 1e9f;
}

bool RuinColor(glm::vec4& color, const glm::vec3& at, bool ground)
{
    if (color.a < 0.5f || Spared(at.x, at.z)) return true; // glowing things, and the headland
    glm::vec3 c(color);
    // Water and sea: only darkened by the smoke over them.
    if (c.b > c.r * 1.15f && c.b >= c.g) {
        color = glm::vec4(c * 0.8f, color.a);
        return true;
    }
    const bool green = c.g > c.r * 1.04f && c.g > c.b * 1.1f;
    if (green && !ground) return false; // leaves, grass and bushes, burnt away
    const float n = Noise(at.x, at.z, 2.5f);
    const float lum = glm::dot(c, glm::vec3(0.3f, 0.59f, 0.11f));
    if (ground) {
        const glm::vec3 ash = glm::mix(glm::vec3(0.045f, 0.04f, 0.036f), glm::vec3(0.15f, 0.135f, 0.12f), n * n);
        c = glm::mix(c, ash, green ? 0.92f : 0.6f);
    } else {
        c = glm::mix(c, glm::vec3(lum) * glm::vec3(0.62f, 0.56f, 0.5f), 0.6f) * (0.42f + 0.3f * n);
    }
    color = glm::vec4(c, color.a);
    return true;
}

SceneLighting MakeBurnedLighting()
{
    // The same low sun, through a pall of smoke: everything red, dim and close.
    SceneLighting l = MakeLighting();
    l.sunColor = glm::vec3(0.95f, 0.34f, 0.13f);
    l.skyAmbient = glm::vec3(0.17f, 0.11f, 0.11f);
    l.groundAmbient = glm::vec3(0.14f, 0.05f, 0.025f);
    l.skyZenith = glm::vec3(0.045f, 0.028f, 0.03f);
    l.skyHorizon = glm::vec3(0.34f, 0.12f, 0.055f);
    l.fogDensity = 0.0085f;
    l.grade.saturation = 1.05f;
    l.grade.vignette = 0.4f;
    return l;
}

// What the fire left, on top of the burnt island: fires still going, rubble, smoke, and blood where people fell.
void BuildDevastation(PropBuilder& b, const std::vector<PropBuilder::TreeSpec>& trees, std::vector<glm::vec3>& smoke)
{
    // On the ground, or a floor just above it: not on top of the walls and towers that once stood there (their
    // collision is still full height).
    auto at = [&](glm::vec2 p, float lift = 0.0f) {
        return glm::vec3(p.x, b.Collision().GroundHeight(p.x, p.y, Ground(p.x, p.y) + 1.2f, 0.0f) + lift, p.y);
    };
    auto scatter = [&](glm::vec2 center, float radius) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * radius;
        return center + glm::vec2(std::cos(a), std::sin(a)) * d;
    };
    // The woods still burning: a fire at the foot of one tree in five, a few of them big.
    for (std::size_t i = 0; i < trees.size(); i += 5) {
        const glm::vec3 base = trees[i].base;
        if (Spared(base.x, base.z)) continue;
        const float a = b.R(0.0f, 2.0f * kPi);
        b.Fire(base + glm::vec3(std::cos(a), 0.0f, std::sin(a)) * (trees[i].trunkRadius + 0.5f), b.Chance(0.2f) ? 1.6f : b.R(0.7f, 1.1f), 12.0f);
        if (i % 60 == 0) smoke.push_back(base);
    }
    // The castle: rubble across the courtyard and fires in the wreck.
    for (int i = 0; i < 18; ++i) b.RubblePile(at(scatter({0.0f, 2.0f}, 27.0f)), b.R(1.5f, 3.5f), static_cast<int>(b.R(6.0f, 14.0f)), 0.6f);
    for (int i = 0; i < 9; ++i) b.Fire(at(scatter({0.0f, 0.0f}, 26.0f)), b.R(0.8f, 1.5f), 16.0f);
    smoke.push_back(at({-6.0f, 10.0f}));
    smoke.push_back(at({14.0f, -8.0f}));
    // The monastery.
    for (int i = 0; i < 6; ++i) b.RubblePile(at(scatter(kHillCenter, 14.0f)), b.R(1.5f, 3.0f), static_cast<int>(b.R(6.0f, 12.0f)), 0.7f);
    for (int i = 0; i < 6; ++i) b.Fire(at(scatter(kHillCenter, 15.0f)), b.R(0.8f, 1.4f), 14.0f);
    smoke.push_back(at(kHillCenter));
    // The village.
    for (int i = 0; i < 14; ++i) b.Fire(at(scatter(kVillageCenter, 40.0f)), b.R(0.8f, 1.5f), 14.0f);
    for (int i = 0; i < 8; ++i) b.RubblePile(at(scatter(kVillageCenter, 38.0f)), b.R(1.0f, 2.5f), static_cast<int>(b.R(5.0f, 10.0f)), 0.7f);
    smoke.push_back(at(kVillageCenter + glm::vec2(8.0f, 6.0f)));
    smoke.push_back(at(kVillageCenter + glm::vec2(-14.0f, -10.0f)));
    // Tobin and Rona's hut.
    b.Fire(at(FishermansHut() + glm::vec2(0.8f, -0.5f)), 1.3f, 14.0f);
    smoke.push_back(at(FishermansHut()));
    // Blood where each of them fell (they lie on their backs, so most of it is behind them).
    for (const game::NpcDef& npc : game::TutorialNpcs()) {
        if (npc.diesWith.empty()) continue;
        const glm::vec2 back = npc.position - glm::vec2(std::sin(npc.restingYaw), std::cos(npc.restingYaw)) * 0.85f;
        const glm::vec4 blood(0.13f, 0.008f, 0.008f, 1.0f);
        // On whatever they stood on (Tobin's jetty), as their bodies are.
        const float standing = b.Collision().GroundHeight(npc.position.x, npc.position.y, 1000.0f, 0.0f);
        auto under = [&](glm::vec2 p, float lift) {
            return glm::vec3(p.x, b.Collision().GroundHeight(p.x, p.y, standing + 0.5f, 0.0f) + lift, p.y);
        };
        b.Mesh().AddDisc(under(back, 0.035f), 1.05f, 14, blood);
        for (int i = 0; i < 6; ++i) b.Mesh().AddDisc(under(scatter(back, 1.9f), 0.04f), b.R(0.12f, 0.4f), 8, blood * 1.25f);
    }
}

} // namespace

TutorialCastleScene BuildTutorialCastle(bool burned)
{
    SceneLighting lighting = burned ? MakeBurnedLighting() : MakeLighting();
    std::vector<FireLight> fires;
    auto collision = std::make_unique<CollisionWorld>(TerrainHeight, kWorldMin, kWorldMax);
    collision->SetWadeFloor(kWadeFloor);
    PropBuilder builder(lighting, fires, *collision, 1337u);
    // Every tree is built on its own so it can be cut down.
    std::vector<PropBuilder::TreeSpec> trees;
    builder.SetTreeSink(&trees);
    const MeshBuilder::Ruin ruin{RuinTop, RuinColor};
    if (burned) builder.Mesh().SetRuin(&ruin);

    BuildTerrainAndSea(builder, lighting.seaRocks);
    BuildCurtainWalls(builder);
    BuildGatehouse(builder);
    BuildKeep(builder);
    BuildCourtyard(builder);
    BuildBattlefield(builder);

    std::vector<Clearing> clearings;
    BuildVillage(builder, clearings);
    std::vector<glm::vec4> grove = PlanGrove(clearings);
    // Rocks between the mine's hut and the fields, to be mined for stone.
    const glm::vec2 kRockPatch{-121.0f, -125.0f};
    clearings.push_back({kRockPatch, 8.0f});
    BuildNature(builder, clearings);
    for (const glm::vec4& t : grove) {
        builder.BroadleafTree(glm::vec3(t), t.w);
    }
    builder.PigPen(kPigPenCenter, kPigPenHalfSize);
    BuildHill(builder);
    builder.Mine();
    BuildEastWoods(builder);
    BuildHeroesGuild(builder);
    builder.Shore({-419.0f, -300.0f}, {130.0f, 135.0f}, 14000, CliffDistance);
    std::vector<TutorialCastleScene::RockSpec> rocks;
    for (const glm::vec3 r : {glm::vec3(-4.5f, -3.5f, 1.3f), glm::vec3(-1.0f, -5.0f, 1.0f), glm::vec3(2.5f, -3.0f, 1.4f), glm::vec3(5.0f, 0.5f, 1.1f),
             glm::vec3(1.0f, 1.0f, 1.6f), glm::vec3(-3.0f, 2.0f, 1.2f), glm::vec3(-6.0f, -0.5f, 0.9f), glm::vec3(3.5f, 4.0f, 1.0f),
             glm::vec3(-0.5f, 4.5f, 1.2f)}) {
        const glm::vec2 at = kRockPatch + glm::vec2(r.x, r.y);
        rocks.push_back({glm::vec3(at.x, Ground(at.x, at.y), at.y), r.z});
    }
    std::vector<glm::vec3> smoke;
    if (burned) {
        builder.Mesh().SetRuin(nullptr);
        BuildDevastation(builder, trees, smoke);
    }

    const std::size_t triangles = builder.Mesh().TriangleCount();
    MV_INFO("Tutorial area built: {} triangles, {} vertices, {} fires, {} collision shapes", triangles, builder.Mesh().VertexCount(), fires.size(),
        collision->ShapeCount());
    if (lighting.pointLights.size() > static_cast<std::size_t>(Renderer::kMaxPointLights)) {
        MV_INFO("{} lights; the renderer uses the {} nearest the camera", lighting.pointLights.size(), Renderer::kMaxPointLights);
    }

    TutorialCastleScene scene{builder.Mesh().Build(), lighting, fires, std::move(collision)};
    scene.spawnPosition = SpawnPoint();
    scene.spawnYawDegrees = 90.0f; // facing north, toward the castle gate
    scene.triangleCount = triangles;
    scene.smoke = std::move(smoke);
    // Inside the church the sky's light fades, leaving the candles. (Not once it has burned: there's no roof.)
    if (!burned) scene.indoors.push_back({kHillCenter + glm::vec2(2.25f, 2.0f), {15.5f, 6.6f}});
    // The mine's tunnel and chamber.
    {
        const float tunnelEnd = kMineChamberDepth - kMineChamberRadius;
        scene.indoors.push_back({MineWorld(0.0f, tunnelEnd * 0.5f), {kMineTunnelHalfWidth + 0.6f, tunnelEnd * 0.5f}, true});
        scene.indoors.push_back({MineWorld(0.0f, kMineChamberDepth), glm::vec2(kMineChamberRadius + 0.6f), true});
    }
    scene.trees = std::move(trees);
    scene.rocks = std::move(rocks);
    MV_INFO("{} trees", scene.trees.size());

    // Minimap landmarks. Badges are about 8 m across on the map, so keep them well apart.
    // Names are working titles until the area's lore is settled.
    scene.mapTitle = "Velthymyr";
    scene.landmarks = {
        {{0.0f, 0.0f}, MapIcon::Castle, "The Castle", true},
        {kVillageCenter + glm::vec2(4.0f, 14.0f), MapIcon::Village, "Abandoned Village", true},
        {kVillageCenter + glm::vec2(2.0f, -6.0f), MapIcon::Market, "Village Market"},
        {{-152.0f, -66.0f}, MapIcon::Chapel, "Village Chapel"},
        {{-170.0f, -64.0f}, MapIcon::Graveyard, "Graveyard"},
        {kPigPenCenter, MapIcon::Village, "Pig Pen"},
        {kHillCenter, MapIcon::Chapel, "Monastery"},
        {{RoadCenterX(-120.0f), -120.0f}, MapIcon::Camp, "Siege Camp"},
        {MineWorld(0.0f, -4.0f), MapIcon::Mine, "Old Mine"},
        {kWizardTower, MapIcon::Tower, "Wizard's Tower", true},
        {kLakeCenter + glm::vec2(0.0f, 4.0f), MapIcon::Well, "Willowmere"},
        {kHeroesGuild, MapIcon::Guild, "Heroes' Guild", true},
    };
    return scene;
}

void UpdateFireLights(TutorialCastleScene& scene, float timeSeconds)
{
    scene.lighting.time = timeSeconds;
    for (const FireLight& fire : scene.fires) {
        const float t = timeSeconds + fire.phase;
        const float flicker = 0.82f + 0.12f * std::sin(t * 9.1f) + 0.07f * std::sin(t * 23.7f + 1.3f) + 0.05f * std::sin(t * 4.3f);
        scene.lighting.pointLights[fire.lightIndex].color = fire.baseColor * flicker;
    }
}

} // namespace mv
