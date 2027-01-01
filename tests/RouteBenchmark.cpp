#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/Pathfinder.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <queue>
#include <string_view>

using namespace mv;
namespace {
using Clock = std::chrono::steady_clock;
double Ms(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

struct Trip {
    glm::vec2 from, to;
    bool roof = false;
};

// Experimental two-level search, restricted to the benchmark. Approximate
// one entrance per mainland page, then verify every leg with the fine grid.
struct Trial {
    std::size_t expanded = 0, flooded = 0, coarse = 0;
    bool fallback = false;

    Pathfinder::Result Search(Pathfinder& finder, glm::vec3 from, glm::vec3 to, int limit = 300000)
    {
        auto result = finder.FindPath(from, to, limit);
        expanded += finder.Statistics().expanded;
        flooded += finder.Statistics().flooded;
        return result;
    }

    Pathfinder::Result Hierarchical(const CollisionWorld& world, Pathfinder& finder, glm::vec3 start, glm::vec3 goal)
    {
        const auto low = mainland::kMapCenter - mainland::kMapHalfSize;
        const float side = 64 * finder.CellSize();
        const int width = static_cast<int>(std::ceil(2 * mainland::kMapHalfSize / side));
        const auto index = [&](glm::vec3 p) {
            const glm::ivec2 cell = glm::ivec2((glm::vec2(p.x, p.z) - low) / side);
            return cell.y * width + cell.x;
        };
        struct Entrance {
            glm::vec3 point{};
            float cost = 1e30f;
            int parent = -1;
            bool closed = false;
        };
        using Node = std::pair<float, int>;
        std::priority_queue<Node, std::vector<Node>, std::greater<>> open;
        std::vector<Entrance> pages(static_cast<std::size_t>(width * width));
        pages[index(start)] = {start, 0};
        open.emplace(0.0f, index(start));
        while (!open.empty() && coarse < 128) {
            const int id = open.top().second;
            open.pop();
            auto& here = pages[id];
            if (here.closed) continue;
            here.closed = true;
            ++coarse;
            if (id == index(goal)) break;
            const glm::ivec2 cell{id % width, id / width};
            for (const glm::ivec2 step : {glm::ivec2{1,0}, {-1,0}, {0,1}, {0,-1}}) {
                const auto next = cell + step;
                if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= width) continue;
                const int n = next.y * width + next.x;
                if (pages[n].closed) continue;
                const glm::vec2 dir(step);
                const glm::vec2 edge = low + (glm::vec2(cell) + 0.5f + dir * 0.5f) * side;
                // Sample crossings from the middle out. Check the direction of travel.
                for (int offset : {0, 1, -1, 2, -2, 3, -3}) {
                    const auto p = edge + glm::vec2(dir.y, dir.x) * (offset * side / 8 + 0.25f);
                    const auto a = p - dir * 0.25f, b = p + dir * 0.25f;
                    if (glm::any(glm::greaterThanEqual(glm::max(a, b), low + mainland::kMapHalfSize * 2.0f))) continue;
                    const glm::vec3 from(a.x, world.TerrainHeight(a.x, a.y), a.y);
                    if (!finder.CanWalkStraight(from, a) || !finder.CanWalkStraight(from, b)) continue;
                    const glm::vec3 entrance(b.x, world.TerrainHeight(b.x, b.y), b.y);
                    const float cost = here.cost + glm::distance(here.point, entrance);
                    if (cost < pages[n].cost) {
                        pages[n] = {entrance, cost, id};
                        open.emplace(cost + glm::distance(entrance, goal), n);
                    }
                    break;
                }
            }
        }
        if (pages[index(goal)].closed) {
            std::vector<glm::vec3> legs{goal};
            for (int n = index(goal); pages[n].parent >= 0; n = pages[n].parent) legs.push_back(pages[n].point);
            auto from = start;
            Pathfinder::Result route;
            for (auto it = legs.rbegin(); it != legs.rend(); ++it) {
                auto part = Search(finder, from, *it, 4096);
                if (!part.reachedGoal || part.waypoints.empty() || part.waypoints.back() != *it) break;
                route.waypoints.insert(route.waypoints.end(), part.waypoints.begin(), part.waypoints.end());
                from = *it;
            }
            if (from == goal) {
                route.reachedGoal = true;
                return route;
            }
        }
        fallback = true;
        return Search(finder, start, goal);
    }
};

// Separate quality check outside the timed search. Match the route tests' motor and arrival radius.
bool Walk(const CollisionWorld& world, glm::vec3 start, const Pathfinder::Result& result)
{
    CharacterState state;
    state.position = start;
    state.grounded = true;
    MoveInput input;
    input.speed = 6;
    for (const auto& point : result.waypoints) {
        for (int frame = 0; ; ++frame) {
            const glm::vec2 delta(point.x - state.position.x, point.z - state.position.z);
            if (glm::length(delta) < 0.3f) break;
            if (frame >= 1200) return false;
            input.direction = glm::normalize(delta);
            StepCharacter(state, input, world, 1.0f / 60.0f);
        }
    }
    return result.reachedGoal;
}

void Run(const CollisionWorld& world, const char* group, int trial, const std::vector<Trip>& trips, bool island = false)
{
    const glm::vec2 center = island ? glm::vec2(0) : mainland::kMapCenter;
    const float half = island ? tutorial::kWorldHalfSize : mainland::kMapHalfSize;
    const auto init = Clock::now();
    Pathfinder finder(world, MotorSettings{}, center - half, center + half);
    const double initMs = Ms(init);
    int index = 0;
    for (const auto& [a, b, roof] : trips) {
        const glm::vec3 start(a.x, world.TerrainHeight(a.x, a.y), a.y);
        const glm::vec3 goal(b.x, roof ? world.GroundHeight(b.x, b.y, 1000, 0) : world.TerrainHeight(b.x, b.y), b.y);
        const auto before = finder.Statistics();
        const auto begin = Clock::now();
        Trial plan;
        const auto result = std::string_view(group) == "hierarchy" ? plan.Hierarchical(world, finder, start, goal)
                                                                  : plan.Search(finder, start, goal);
        const double elapsed = Ms(begin);
        const auto& stats = finder.Statistics();
        double length = 0;
        auto last = start;
        std::uint64_t hash = 14695981039346656037ull;
        for (const auto& p : result.waypoints) {
            length += glm::distance(last, p);
            last = p;
            for (float v : {p.x, p.y, p.z}) hash = (hash ^ std::bit_cast<std::uint32_t>(v)) * 1099511628211ull;
        }
        const int walked = trial == 0 && !island && !roof ? int(Walk(world, start, result)) : -1;
        std::printf("%s,%d,%d,%.6f,%.6f,%zu,%zu,%zu,%zu,%.6f,%d,%zu,%.5f,%llu,%zu,%d,%d\n", group, trial, index++,
            initMs, elapsed, plan.expanded, plan.flooded, stats.pages, stats.bytes, stats.allocationMs - before.allocationMs,
            int(result.reachedGoal), result.waypoints.size(), length, static_cast<unsigned long long>(hash), plan.coarse, int(plan.fallback), walked);
    }
    std::fflush(stdout);
}
} // namespace

int main()
{
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    if (!world.LoadShapes(data)) return 1;
    std::vector<Trip> island, town;
    for (int i = 0; i < 20; ++i) island.push_back({{-7,-80}, {float(i % 5 - 2) * 7, -70.0f + float(i / 5) * 15}});
    for (int x = 0; x < 7; ++x)
        for (int z = 0; z < 7; ++z) town.push_back({{1106,-102}, {1085.0f + 7 * x, -145.0f + 7 * z}, true});
    std::puts("group,trial,trip,init_ms,route_ms,expanded,flooded,pages,bytes,page_ms,reached,waypoints,length_m,hash,coarse,fallback,walked");
    using namespace mainland;
    for (int trial = 0; trial < 3; ++trial) {
        Run(world, "island", trial, island, true);
        Run(world, "town", trial, town);
        const std::vector<Trip> journeys{{kWesternRoad[0], kWesternRoad[11]}, {kPilgrimsRoad[0], kPilgrimsRoad[7]},
            {kPlayersRoad[0], kPlayersRoad[8]}, {kWestTrail[0], kWestTrail[7]},
            {kWesternRoad[11], kWesternRoad[0]}, {kPlayersRoad[8], kPlayersRoad[0]},
            {kArrival, kWesternRoad[1]}, {kArrival, kPilgrimsRoad[2]}};
        Run(world, "long", trial, journeys);
        Run(world, "hierarchy", trial, journeys);
    }
}
