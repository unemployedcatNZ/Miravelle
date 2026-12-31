#include "GameTestHelpers.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Chopping.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/net/protocol/Movement.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

// Chopping and mining, and the world's trees and rocks.
using namespace mv;
using namespace game_tests;

MV_TEST("Rocks need a pickaxe, not an axe")
{
    game::Character c = game::NewCharacter();
    c.bag.Add("stone_axe");
    game::TreeField rocks({{{3.0f, 0.0f, 0.0f}, 0.8f, true}});
    game::Chopping mine;
    game::Events events;
    MV_CHECK(!game::StartChopping(c, mine, rocks, 0, {4.5f, 0.0f}, events));
    c.bag.Add("stone_pickaxe");
    MV_CHECK(game::StartChopping(c, mine, rocks, 0, {4.5f, 0.0f}, events));
}

MV_TEST("Chopping needs an axe, a standing tree and being close; trees grow back")
{
    game::Character c = game::NewCharacter();
    game::TreeField trees = OneTree();
    game::Chopping chop;
    game::Events events;
    MV_CHECK(!game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events) && Has(events, game::EventType::ChopStopped));
    c.bag.Add("stone_axe");
    MV_CHECK(game::Equip(c, 0, events));
    events.clear();
    MV_CHECK(!game::StartChopping(c, chop, trees, 0, {9.0f, 0.0f}, events)); // too far
    MV_CHECK(!game::StartChopping(c, chop, trees, 5, {4.0f, 0.0f}, events)); // no such tree
    MV_CHECK(game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events));

    // Walking away stops it.
    game::Events own, world;
    std::mt19937 random(1);
    game::UpdateChopping(c, chop, trees, {12.0f, 0.0f}, 0.1f, random, own, world);
    MV_CHECK(chop.tree < 0 && Has(own, game::EventType::ChopStopped) && trees.Standing(0));

    // A tree never takes more than six blows, even at level 1 with bad luck.
    MV_CHECK(game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events));
    world.clear();
    std::mt19937 unlucky(12345);
    float seconds = 0.0f;
    while (chop.tree >= 0 && seconds < 20.0f) {
        game::UpdateChopping(c, chop, trees, {4.0f, 0.0f}, 0.05f, unlucky, own, world);
        seconds += 0.05f;
    }
    MV_CHECK(!trees.Standing(0) && seconds <= game::kChopSeconds * (game::kMaxBlows - 1 + game::kBlowFraction) + 0.06f);

    // Someone else can't start on a stump; it grows back after a while.
    MV_CHECK(!game::StartChopping(c, chop, trees, 0, {4.0f, 0.0f}, events));
    world.clear();
    trees.Update(game::TreeField::kRegrowSeconds - 1.0f, world);
    MV_CHECK(world.empty() && !trees.Standing(0));
    trees.Update(1.5f, world);
    MV_CHECK(Has(world, game::EventType::TreeRegrown) && trees.Standing(0));
}

MV_TEST("The exported gathering resources load and round-trip without changing IDs")
{
    std::ifstream in(std::filesystem::path(MV_WORLD_FILE).replace_extension(".trees"), std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<game::TreeInfo> trees;
    MV_CHECK(game::LoadTrees(bytes, trees));
    MV_CHECK(!trees.empty() && game::SaveTrees(trees) == bytes);
    for (const auto& tree : trees) {
        MV_CHECK(std::isfinite(tree.base.x) && std::isfinite(tree.base.y) && std::isfinite(tree.base.z));
        MV_CHECK(std::isfinite(tree.trunkRadius) && tree.trunkRadius > 0);
    }
}
