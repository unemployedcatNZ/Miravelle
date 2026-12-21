#pragma once

#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/world/CollisionWorld.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace mv::test {

// Standalone test clients read their own exports, just as the world process does.
inline std::uint64_t ExportCompatibility(std::filesystem::path collision)
{
    const auto read = [](const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("Missing export " + path.string());
        return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
    };
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    std::vector<game::TreeInfo> trees;
    if (!world.LoadShapes(read(collision)) || !game::LoadTrees(read(collision.replace_extension(".trees")), trees))
        throw std::runtime_error("Invalid collision or tree export");
    return game::CompatibilityId(game::TreeField(std::move(trees)).WorldHash(world.ShapesHash()));
}

} // namespace mv::test
