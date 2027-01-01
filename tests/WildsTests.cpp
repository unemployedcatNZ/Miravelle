// The wild country that joins the mainland's headlands into one land (MainlandWilds.h).

#include "TestFramework.h"

#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"
#include "miravelle/shared/world/MainlandWilds.h"
#include "miravelle/shared/world/Pathfinder.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <string>
#include <vector>

using namespace mv;

namespace {

template <typename F>
void EachRoad(const F& road)
{
    using namespace mainland;
    const auto go = [&](const auto& points) { road(std::vector<glm::vec2>(std::begin(points), std::end(points))); };
    go(kLakesideRoad);
    go(kEmberWay);
    go(kSteamRoad);
    go(kValeRoad);
    go(kDownsPath);
    go(kStormcrownStair);
}

} // namespace

MV_TEST("The mainland is one broad land: every place on it joined to every other by land at least 80 m wide")
{
    using namespace mainland;
    // Flood out from Kingsreach over ground at least 40 m from any water, old coast or new.
    constexpr float kCell = 10.0f, kClear = 40.0f;
    const glm::vec2 min(560.0f, -1260.0f);
    constexpr int kWide = 144, kDeep = 168;
    std::vector<char> reached(static_cast<std::size_t>(kWide * kDeep), 0);
    std::queue<glm::ivec2> open;
    const auto visit = [&](glm::ivec2 c) {
        if (c.x < 0 || c.y < 0 || c.x >= kWide || c.y >= kDeep) return;
        char& seen = reached[static_cast<std::size_t>(c.y * kWide + c.x)];
        const glm::vec2 p = min + glm::vec2(c) * kCell;
        if (seen || std::max(HeadlandCoastDistance(p.x, p.y), WildsCoast(p.x, p.y)) < kClear) return;
        seen = 1;
        open.push(c);
    };
    visit(glm::ivec2((kCity - min) / kCell));
    while (!open.empty()) {
        const glm::ivec2 c = open.front();
        open.pop();
        for (const glm::ivec2 step : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) visit(c + step);
    }
    // Dawnwatch and the theatre stand out on the coast itself, and the lookout's reached through the mountains: near is enough.
    for (const glm::vec2 place : {kVillage, kRogueCamp, kWidowsFork, kVampireCastle, kLandsEnd, kHospital, kGuild, kHollow, kFarm, kDreadmere, kDawnwatch, kTheatre,
             kEmberwood, kRedstone, kToadstools, kSprings, kLookout, kLavenderFarm, kDownTop, kOrgan}) {
        bool near = false;
        for (int z = 0; z < kDeep; ++z) {
            for (int x = 0; x < kWide; ++x) near = near || (reached[static_cast<std::size_t>(z * kWide + x)] && glm::distance(min + glm::vec2(x, z) * kCell, place) < 60.0f);
        }
        MV_CHECK(near);
    }
}

MV_TEST("The wild country leaves the old headlands' ground alone, but for its roads")
{
    using namespace mainland;
    for (float x = 600.0f; x < 1960.0f; x += 7.0f) {
        for (float z = -1220.0f; z < 330.0f; z += 7.0f) {
            if (HeadlandCoastDistance(x, z) < 10.0f || WildRoadDistance(x, z) < 20.0f) continue;
            MV_CHECK(WildsHeight(5.0f, x, z) == 5.0f);
            for (const Wild wild : {Wild::Downs, Wild::Emberwood, Wild::Redstone, Wild::Springs, Wild::Stormcrown, Wild::Lavender, Wild::Silvermere}) MV_CHECK(WildAt(wild, x, z) == 0.0f);
        }
    }
}

MV_TEST("The roads through the wild country are dry and never steep")
{
    EachRoad([](const std::vector<glm::vec2>& road) {
        for (std::size_t i = 0; i + 1 < road.size(); ++i) {
            for (float t = 0.0f; t < 1.0f; t += 0.02f) {
                const glm::vec2 p = glm::mix(road[i], road[i + 1], t), q = p + glm::normalize(road[i + 1] - road[i]);
                MV_CHECK(mainland::CoastDistance(p.x, p.y) > 8.0f && mainland::Height(p.x, p.y) > tutorial::kSeaLevel + 2.0f);
                MV_CHECK(std::abs(mainland::Height(q.x, q.y) - mainland::Height(p.x, p.y)) < 0.55f);
            }
        }
    });
}

MV_TEST("You can walk every road through the wild country from end to end, and out to the sights beside them")
{
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(data));
    Pathfinder finder(world, MotorSettings{}, mainland::kMapCenter - mainland::kMapHalfSize, mainland::kMapCenter + mainland::kMapHalfSize);
    const auto walkable = [&](glm::vec2 from, glm::vec2 to) {
        const auto on = [&](glm::vec2 p) { return glm::vec3(p.x, world.TerrainHeight(p.x, p.y), p.y); };
        const bool reached = finder.FindPath(on(from), on(to), 60000).reachedGoal;
        if (!reached) std::printf("     no way from (%.0f, %.0f) to (%.0f, %.0f)\n", from.x, from.y, to.x, to.y);
        return reached;
    };
    EachRoad([&](const std::vector<glm::vec2>& road) {
        for (std::size_t i = 0; i + 1 < road.size(); ++i) MV_CHECK(walkable(road[i], road[i + 1]));
    });
    using namespace mainland;
    MV_CHECK(walkable(kDreadmere + glm::vec2(20.0f, 0.0f), kSteamRoad[7]));   // into Dreadmere from the west
    MV_CHECK(walkable(kDreadmere - glm::vec2(20.0f, 0.0f), kEmberWay[17]));   // and from the east
    MV_CHECK(walkable(kSteamRoad[3], kPools[0].center + glm::vec2(0.0f, 13.0f))); // the highest spring
    MV_CHECK(walkable(kSteamRoad[1], kToadstools + glm::vec2(7.0f, 0.0f)));
    MV_CHECK(walkable(kValeRoad[8], kLavenderFarm));
}
