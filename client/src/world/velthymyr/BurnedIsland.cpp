#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// What the dragon's servants left: ruined walls, scorched ground and fires.
namespace mv::island {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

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

} // namespace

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

} // namespace mv::island
