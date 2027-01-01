#include "TestFramework.h"

#include "miravelle/shared/world/GroundHeights.h"

#include <bit>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>

using namespace mv;

MV_TEST("Baked ground heights match the original serial shader input at every grid point")
{
    const auto grid = ground::Read(MV_GROUND_FILE);
    MV_CHECK(grid.size() == ground::kCount);
    if (grid.size() != ground::kCount) return;
    const auto lo = tutorial::kWorldMin;
    MV_CHECK(lo + glm::vec2(ground::kWidth - 1, ground::kDepth - 1) * ground::kSpacing == tutorial::kWorldMax);
    for (int z = 0; z < ground::kDepth; ++z) {
        for (int x = 0; x < ground::kWidth; ++x) {
            const float expected = tutorial::TerrainHeight(lo.x + static_cast<float>(x) * ground::kSpacing,
                lo.y + static_cast<float>(z) * ground::kSpacing);
            const float actual = grid[static_cast<std::size_t>(z) * ground::kWidth + x];
            if (std::bit_cast<std::uint32_t>(expected) != std::bit_cast<std::uint32_t>(actual)) {
                MV_CHECK(false);
                return;
            }
        }
    }
}

MV_TEST("Ground height reader rejects absent, stale, damaged and wrong-sized assets")
{
    namespace fs = std::filesystem;
    const auto path = fs::temp_directory_path() / ("miravelle-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".heights");
    MV_CHECK(ground::Read(path).empty());
    auto values = ground::Read(MV_GROUND_FILE);
    if (values.empty()) {
        MV_CHECK(false);
        return;
    }
    MV_CHECK(ground::Write(path, values));
    MV_CHECK(ground::Read(path) == values);
    // Flip one byte in each metadata field, the digest and the payload, restoring it after each check.
    const auto flip = [&](int offset) {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        file.seekg(offset);
        const int byte = file.get();
        file.seekp(offset);
        file.put(static_cast<char>(byte ^ 1));
        MV_CHECK(file.good());
    };
    for (const int offset : {0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 72}) {
        flip(offset);
        MV_CHECK(ground::Read(path).empty());
        flip(offset);
    }
    const auto size = fs::file_size(path);
    fs::resize_file(path, size + 1);
    MV_CHECK(ground::Read(path).empty());
    fs::resize_file(path, size - 1);
    MV_CHECK(ground::Read(path).empty());
    fs::remove(path);
    values.front() = std::numeric_limits<float>::infinity();
    MV_CHECK(!ground::Write(path, values));
    MV_CHECK(!ground::Write(path, {}));
}
