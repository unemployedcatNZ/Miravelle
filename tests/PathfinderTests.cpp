#include "TestFramework.h"

#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"
#include "miravelle/shared/world/Gates.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/Pathfinder.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

using namespace mv;

namespace {

CollisionWorld FlatWorld()
{
    return CollisionWorld([](float, float) { return 0.0f; }, {-50.0f, -50.0f}, {50.0f, 50.0f});
}

// Follows waypoints with the real motor; returns where the character ends up.
glm::vec3 FollowRoute(const CollisionWorld& world, glm::vec3 start, const Pathfinder::Result& route)
{
    CharacterState state;
    state.position = start;
    state.grounded = true;
    MoveInput input;
    input.speed = 6.0f;
    for (const glm::vec3& waypoint : route.waypoints) {
        for (int i = 0; i < 60 * 20; ++i) {
            const glm::vec2 to = glm::vec2(waypoint.x, waypoint.z) - glm::vec2(state.position.x, state.position.z);
            if (glm::length(to) < 0.3f) {
                break;
            }
            input.direction = glm::normalize(to);
            StepCharacter(state, input, world, 1.0f / 60.0f);
        }
    }
    return state.position;
}

} // namespace

MV_TEST("A clear route is one straight line")
{
    CollisionWorld world = FlatWorld();
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {10, 0, 5});
    MV_CHECK(result.reachedGoal);
    MV_CHECK(result.waypoints.size() == 1);
    MV_CHECK(finder.Statistics().pages == 0 && finder.Statistics().expanded == 0);
}

MV_TEST("Navigation allocates only touched pages and reuses them across searches")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0, 1, 0}, {1, 2, 5});
    // The obstacle straddles four pages. The rest of the mainland-sized grid stays empty.
    Pathfinder finder(world, MotorSettings{}, {-832,-832}, {888,888});
    const auto directory = finder.Statistics().bytes;
    MV_CHECK(directory < 32 * 1024 && finder.Statistics().pages == 0);
    const auto route = finder.FindPath({-6,0,0}, {6,0,0});
    const auto first = finder.Statistics();
    MV_CHECK(route.reachedGoal && first.pages == 4 && first.expanded > 0);
    MV_CHECK(first.bytes == directory + 4 * 88 * 1024);
    finder.Forget();
    MV_CHECK(finder.FindPath({-6,0,0}, {6,0,0}).waypoints == route.waypoints);
    MV_CHECK(finder.Statistics().pages == first.pages && finder.Statistics().expanded == first.expanded);
    MV_CHECK(finder.FindPath({-6,0,0}, {-5,0,0}).reachedGoal);
    MV_CHECK(finder.Statistics().expanded == 0 && finder.Statistics().flooded == 0);
}

MV_TEST("A drop across a page edge remains one-way even when both heights are cached")
{
    CollisionWorld world([](float x, float) { return x < 0 ? 0.9f : 0.0f; }, {-32,-8}, {9,8});
    world.AddBox({-3, 1, 0}, {1, 3, 3}); // force a search, including a partial page on the right
    Pathfinder finder(world, MotorSettings{});
    const glm::vec3 high(-6, 0.9f, 0), low(6, 0, 0);
    const auto down = finder.FindPath(high, low);
    MV_CHECK(down.reachedGoal && finder.Statistics().pages == 2);
    MV_CHECK(!finder.FindPath(low, high).reachedGoal);
    MV_CHECK(finder.FindPath(high, low).reachedGoal);
}

MV_TEST("A gap wider than the body but narrower than route clearance stays blocked across pages")
{
    CollisionWorld world([](float, float) { return 0.0f; }, {-32,-32}, {32,32});
    // Centre the 0.9 m gap on a cell. The motor is 0.76 m wide, but routing needs 1 m.
    world.AddBox({0,1,-16.2f}, {1,2,32});
    world.AddBox({0,1,16.7f}, {1,2,32});
    Pathfinder finder(world, MotorSettings{});
    const auto route = finder.FindPath({-5,0,0.25f}, {5,0,0.25f});
    MV_CHECK(!route.reachedGoal && !route.waypoints.empty());
    for (const auto& p : route.waypoints) MV_CHECK(p.x < 0);
}

MV_TEST("Routes walk around a wall")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.5f, 5.0f}, {12.0f, 3.0f, 0.6f}); // a wall across the way
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {0, 0, 10});
    MV_CHECK(result.reachedGoal);
    MV_CHECK(result.waypoints.size() >= 2);
    const glm::vec3 end = FollowRoute(world, {0, 0, 0}, result);
    MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(0.0f, 10.0f)) < 0.5f);
}

MV_TEST("A closed room is unreachable but you walk up to it")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.5f, 15.0f}, {10.0f, 3.0f, 0.6f});
    world.AddBox({0.0f, 1.5f, 25.0f}, {10.0f, 3.0f, 0.6f});
    world.AddBox({5.0f, 1.5f, 20.0f}, {0.6f, 3.0f, 10.6f});
    world.AddBox({-5.0f, 1.5f, 20.0f}, {0.6f, 3.0f, 10.6f});
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {0, 0, 20}, 50000);
    MV_CHECK(!result.reachedGoal);
    MV_CHECK(!result.waypoints.empty()); // still walks up to the wall
}

MV_TEST("A closed-off spot is found out quickly, however much open land there is to search")
{
    CollisionWorld world([](float, float) { return 0.0f; }, {-400.0f, -400.0f}, {400.0f, 400.0f});
    world.AddBox({0.0f, 1.5f, 15.0f}, {10.0f, 3.0f, 0.6f});
    world.AddBox({0.0f, 1.5f, 25.0f}, {10.0f, 3.0f, 0.6f});
    world.AddBox({5.0f, 1.5f, 20.0f}, {0.6f, 3.0f, 10.6f});
    world.AddBox({-5.0f, 1.5f, 20.0f}, {0.6f, 3.0f, 10.6f});
    Pathfinder finder(world, MotorSettings{});
    const auto cellsNeeded = [&](const glm::vec3& from, const glm::vec3& to) {
        finder.Begin(from, to);
        int cells = 0;
        while (!finder.Advance(64)) cells += 64;
        return cells;
    };
    MV_CHECK(cellsNeeded({0, 0, 0}, {0, 0, 20}) < 12000); // out of 2,560,000
    const auto result = finder.TakeResult();
    MV_CHECK(!result.reachedGoal);
    MV_CHECK(!result.waypoints.empty());
    const glm::vec3 end = FollowRoute(world, {0, 0, 0}, result);
    MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(0.0f, 20.0f)) < 9.0f); // beside the room, at a corner if need be
    // From inside the room, the inside isn't closed off; and outside is.
    cellsNeeded({-3, 0, 17}, {3, 0, 23});
    MV_CHECK(finder.TakeResult().reachedGoal);
    cellsNeeded({0, 0, 20}, {0, 0, 0});
    MV_CHECK(!finder.TakeResult().reachedGoal);
}

MV_TEST("A route found a little at a time is the route found all at once")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.5f, 5.0f}, {80.0f, 3.0f, 0.6f}); // a long way round: well past where a search is called long
    Pathfinder whole(world, MotorSettings{}), sliced(world, MotorSettings{});
    const auto expected = whole.FindPath({0, 0, 0}, {0, 0, 10});
    sliced.Begin({0, 0, 0}, {0, 0, 10});
    MV_CHECK(sliced.Searching());
    int slices = 1;
    while (!sliced.Advance(7)) ++slices;
    const auto result = sliced.TakeResult();
    MV_CHECK(slices > 100);
    MV_CHECK(!sliced.Searching());
    MV_CHECK(expected.reachedGoal && result.reachedGoal);
    MV_CHECK(result.waypoints == expected.waypoints);
    // Beginning again drops the one before.
    sliced.Begin({0, 0, 0}, {0, 0, 10});
    sliced.Advance(50);
    sliced.Begin({0, 0, 0}, {3, 0, 1});
    MV_CHECK(sliced.Advance(1));
    MV_CHECK(sliced.TakeResult().waypoints.back() == glm::vec3(3, 0, 1));
}

MV_TEST("Clicks on and around Miravelle's houses never set off an endless search")
{
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(data));
    Pathfinder finder(world, MotorSettings{}, mainland::kMapCenter - mainland::kMapHalfSize, mainland::kMapCenter + mainland::kMapHalfSize);
    const auto top = [&](float x, float z) { return glm::vec3(x, world.GroundHeight(x, z, 1000.0f, 0.0f), z); };
    const glm::vec3 start(1106.0f, world.TerrainHeight(1106.0f, -102.0f), -102.0f);
    int most = 0;
    // The spot against a house wall that froze the game, and a grid of clicks over the houses round about.
    std::vector<glm::vec3> clicks{top(1106.0f, -127.0f)};
    for (int x = 0; x < 7; ++x) {
        for (int z = 0; z < 7; ++z) clicks.push_back(top(1085.0f + 7.0f * static_cast<float>(x), -145.0f + 7.0f * static_cast<float>(z)));
    }
    for (const glm::vec3& click : clicks) {
        finder.Begin(start, click);
        int cells = 0;
        while (!finder.Advance(64) && cells < 60000) cells += 64;
        if (&click == &clicks.front()) MV_CHECK(cells < 12000); // closed off: found out quickly
        most = std::max(most, cells);
        const auto result = finder.TakeResult();
        MV_CHECK(!result.waypoints.empty());
        if (!result.waypoints.empty()) {
            const glm::vec3 end = result.waypoints.back();
            MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(click.x, click.z)) < 14.0f);
        }
    }
    std::printf("     the longest of %zu searches looked at %d cells\n", clicks.size(), most);
    MV_CHECK(most < 50000); // some can be reached, but only by a long way round behind the houses
}

MV_TEST("Both lands come down to beaches you can walk on, and nobody wades out of their depth")
{
    using namespace tutorial;
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(TerrainHeight, kWorldMin, kWorldMax);
    MV_CHECK(world.LoadShapes(data));
    world.SetWadeFloor(kWadeFloor);
    MV_CHECK(kDrownHeight < kWadeFloor);

    // None of the land proper is flooded, and most of the shore is low and gentle.
    int shore = 0, beach = 0;
    for (float x = kWorldMin.x; x < kWorldMax.x; x += 5.0f) {
        for (float z = kWorldMin.y; z < kWorldMax.y; z += 5.0f) {
            const float coast = mainland::Contains(x, z) ? mainland::CoastDistance(x, z) : CliffDistance(x, z);
            if (coast > 2.0f) MV_CHECK(TerrainHeight(x, z) > kSeaLevel + 0.5f);
            if (coast < -9.0f && coast > -14.0f) {
                ++shore;
                if (const float h = TerrainHeight(x, z) - kSeaLevel; h > 0.0f && h < 3.0f) ++beach;
            }
        }
    }
    std::printf("     %d%% of the shore is beach\n", beach * 100 / shore);
    MV_CHECK(beach * 100 > shore * 65);

    // Walk out to sea from Velthymyr's north shore and Miravelle's east: stopped in the shallows, and able to come back.
    const MotorSettings motor;
    for (const auto& [from, out] : {std::pair{glm::vec2(-60.0f, 80.0f), glm::vec2(0.0f, 1.0f)}, std::pair{glm::vec2(690.0f, 20.0f), glm::vec2(-1.0f, 0.0f)}}) {
        CharacterState state;
        state.position = {from.x, TerrainHeight(from.x, from.y), from.y};
        state.grounded = true;
        float lowest = state.position.y;
        const auto walk = [&](glm::vec2 way) {
            for (int i = 0; i < 60 * 15; ++i) {
                StepCharacter(state, {way, 6.0f, false}, world, 1.0f / 60.0f, motor);
                lowest = std::min(lowest, state.position.y);
            }
        };
        walk(out);
        MV_CHECK(state.position.y < kSeaLevel && lowest > kDrownHeight);
        Pathfinder finder(world, motor, glm::vec2(state.position.x, state.position.z) - 100.0f, glm::vec2(state.position.x, state.position.z) + 100.0f);
        MV_CHECK(finder.FindPath(state.position, {from.x, TerrainHeight(from.x, from.y), from.y}, 60000).reachedGoal);
        // Clicking on the open sea goes no deeper either.
        const glm::vec2 sea = from + out * 70.0f;
        for (const glm::vec3& p : finder.FindPath({from.x, TerrainHeight(from.x, from.y), from.y}, {sea.x, kSeaLevel, sea.y}, 60000).waypoints) {
            MV_CHECK(world.TerrainHeight(p.x, p.z) >= kWadeFloor);
        }
        walk(-out);
        MV_CHECK(state.position.y > kSeaLevel);
    }
}

MV_TEST("The Western Road is open from the West Gate to Land's End, up to the vampires' courtyard and into the hospital's ward")
{
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(data));
    Pathfinder finder(world, MotorSettings{}, mainland::kMapCenter - mainland::kMapHalfSize, mainland::kMapCenter + mainland::kMapHalfSize);
    const auto on = [&](glm::vec2 p) { return glm::vec3(p.x, world.TerrainHeight(p.x, p.y), p.y); };
    const auto follow = [&](std::vector<glm::vec2> points) {
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            const auto route = finder.FindPath(on(points[i]), on(points[i + 1]), 60000);
            MV_CHECK(route.reachedGoal);
        }
    };
    std::vector<glm::vec2> west{mainland::kGates[1] - glm::vec2(12.0f, 0.0f)};
    west.insert(west.end(), std::begin(mainland::kWesternRoad), std::end(mainland::kWesternRoad));
    follow(west);
    std::vector<glm::vec2> castle(std::begin(mainland::kVampireRoad), std::end(mainland::kVampireRoad));
    castle.push_back(mainland::kVampireCastle + glm::vec2(0.0f, 20.0f));
    castle.push_back(mainland::kVampireCastle + glm::vec2(0.0f, 3.0f));
    follow(castle);
    std::vector<glm::vec2> hospital(std::begin(mainland::kHospitalLane), std::end(mainland::kHospitalLane));
    hospital.push_back(mainland::kHospital);
    hospital.push_back(mainland::kHospital + glm::vec2(17.0f, 0.0f));
    hospital.push_back(mainland::kHospital - glm::vec2(17.0f, 0.0f));
    follow(hospital);
    // Nothing solid stands where the ghosts drift, or where the vampires walk.
    for (float x = -18.0f; x <= 18.0f; x += 1.5f) {
        for (float z = -6.5f; z <= 6.5f; z += 1.0f) {
            const glm::vec2 p = mainland::kHospital + glm::vec2(x, z);
            MV_CHECK(glm::distance(world.ResolveCircle(p, 0.3f, mainland::kHospitalLevel, 1.8f, 0.3f), p) < 0.05f);
        }
    }
    for (float x = -16.5f; x <= 16.5f; x += 1.5f) {
        for (float z = 2.0f; z <= 24.0f; z += 1.5f) {
            const glm::vec2 p = mainland::kVampireCastle + glm::vec2(x, z);
            MV_CHECK(glm::distance(world.ResolveCircle(p, 0.3f, mainland::kVampireCastleLevel, 1.8f, 0.3f), p) < 0.05f);
        }
    }
}

MV_TEST("The Pilgrims' Road is open from the East Avenue over its causeway to the altar of Dawnwatch Abbey")
{
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(data));
    Pathfinder finder(world, MotorSettings{}, mainland::kMapCenter - mainland::kMapHalfSize, mainland::kMapCenter + mainland::kMapHalfSize);
    const auto on = [&](glm::vec2 p) { return glm::vec3(p.x, world.TerrainHeight(p.x, p.y), p.y); };
    std::vector<glm::vec2> way{{985.0f, -40.0f}};
    way.insert(way.end(), std::begin(mainland::kPilgrimsRoad), std::end(mainland::kPilgrimsRoad));
    way.push_back(mainland::kDawnwatchFloor);
    way.push_back(mainland::kDawnwatchFloor - glm::vec2(13.0f, 0.0f)); // before the altar
    for (std::size_t i = 0; i + 1 < way.size(); ++i) MV_CHECK(finder.FindPath(on(way[i]), on(way[i + 1]), 60000).reachedGoal);
    // Nothing solid stands where the Oathbroken walk.
    for (float x = -13.0f; x <= 13.0f; x += 1.0f) {
        for (float z = -6.0f; z <= 6.0f; z += 1.0f) {
            const glm::vec2 p = mainland::kDawnwatchFloor + glm::vec2(x, z);
            MV_CHECK(glm::distance(world.ResolveCircle(p, 0.3f, mainland::kDawnwatchLevel, 1.8f, 0.3f), p) < 0.05f);
        }
    }
}

MV_TEST("The Players' Road is open from the trail to the Lastsong Theatre, down its stairs and up onto the stage")
{
    std::ifstream file(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(data));
    Pathfinder finder(world, MotorSettings{}, mainland::kMapCenter - mainland::kMapHalfSize, mainland::kMapCenter + mainland::kMapHalfSize);
    const auto on = [&](glm::vec2 p) { return glm::vec3(p.x, world.GroundHeight(p.x, p.y, mainland::Height(p.x, p.y) + 1.5f, 0.0f), p.y); };
    std::vector<glm::vec2> way{{1442.0f, -640.0f}};
    way.insert(way.end(), std::begin(mainland::kPlayersRoad), std::end(mainland::kPlayersRoad));
    way.push_back(mainland::kTheatre);
    way.push_back(mainland::kTheatre + glm::vec2(14.0f, 0.0f)); // on the stage
    for (std::size_t i = 0; i + 1 < way.size(); ++i) MV_CHECK(finder.FindPath(on(way[i]), on(way[i + 1]), 60000).reachedGoal);
    MV_CHECK(on(way.back()).y > mainland::kTheatreLevel + 0.9f);
    // Back up through the seats, away from the stairs.
    MV_CHECK(finder.FindPath(on(mainland::kTheatre), on(mainland::kTheatre + glm::vec2(-28.0f, -14.0f)), 60000).reachedGoal);
    // Nothing solid stands where the minstrels walk.
    for (float x = -6.0f; x <= 6.0f; x += 1.0f) {
        for (float z = -9.5f; z <= 9.5f; z += 1.0f) {
            const glm::vec2 p = mainland::kTheatre + glm::vec2(x, z);
            MV_CHECK(glm::distance(world.ResolveCircle(p, 0.3f, mainland::kTheatreLevel, 1.8f, 0.3f), p) < 0.05f);
        }
    }
}

MV_TEST("Clicking a solid block walks beside it")
{
    CollisionWorld world = FlatWorld();
    world.AddBox({0.0f, 1.0f, 10.0f}, {2.0f, 2.0f, 2.0f}); // a big crate
    Pathfinder finder(world, MotorSettings{});
    const auto result = finder.FindPath({0, 0, 0}, {0, 2, 10});
    MV_CHECK(result.reachedGoal);
    const glm::vec3 end = result.waypoints.back();
    MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(0.0f, 10.0f)) < 2.5f);
}

MV_TEST("A gate blocks the way shut and lets you through open")
{
    CollisionWorld world = FlatWorld();
    // A fence across the way with a 2 m gap, and a gate hung in the gap.
    world.AddBox({-26.0f, 0.6f, 5.0f}, {50.0f, 1.2f, 0.2f}); // wall to wall
    world.AddBox({26.0f, 0.6f, 5.0f}, {50.0f, 1.2f, 0.2f});
    const std::uint64_t hash = world.ShapesHash();
    const std::size_t saved = world.SaveShapes().size();
    game::GateDef def;
    def.hinge = {-1.0f, 5.0f};
    def.latch = {1.0f, 5.0f};
    def.opensToward = {0.0f, 1.0f};
    game::Gates gates(world, {def});
    // Gates are built in code on both sides, so they don't change the world's fingerprint.
    MV_CHECK(world.ShapesHash() == hash && world.SaveShapes().size() == saved);

    Pathfinder finder(world, MotorSettings{});
    MV_CHECK(!finder.FindPath({0, 0, 0}, {0, 0, 8}, 20000).reachedGoal);
    MV_CHECK(gates.Set(0, true) && gates.IsOpen(0) && !gates.Set(0, true));
    finder.Forget();
    const auto route = finder.FindPath({0, 0, 0}, {0, 0, 8}, 20000);
    MV_CHECK(route.reachedGoal);
    const glm::vec3 end = FollowRoute(world, {0, 0, 0}, route);
    MV_CHECK(glm::distance(glm::vec2(end.x, end.z), glm::vec2(0.0f, 8.0f)) < 0.5f);
    MV_CHECK(gates.Set(0, false) && gates.OpenGates().empty());
    finder.Forget();
    MV_CHECK(!finder.FindPath({0, 0, 0}, {0, 0, 8}, 20000).reachedGoal);
}
