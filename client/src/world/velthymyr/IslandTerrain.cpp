#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <random>

// The ground, the shore and the sea stacks.
namespace mv::island {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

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

} // namespace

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

} // namespace mv::island
