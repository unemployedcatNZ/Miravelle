#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// The headland the Heroes' Guild stands on.
namespace mv::island {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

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

} // namespace mv::island
