#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <random>

// Groves and undergrowth across the island, and the woods in the east.
namespace mv::island {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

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

} // namespace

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

} // namespace mv::island
