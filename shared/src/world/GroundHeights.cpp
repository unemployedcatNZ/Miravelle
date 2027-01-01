#include "miravelle/shared/world/GroundHeights.h"

#include <sodium.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <system_error>
#include <thread>

namespace mv::ground {
namespace {

// Fixed little-endian format. Compare the complete header before allocating any samples.
static_assert(std::endian::native == std::endian::little && sizeof(float) == 4);
constexpr std::uint32_t kFormat = 1;
using Header = std::array<std::uint32_t, 10>;
using Digest = std::array<unsigned char, crypto_hash_sha256_BYTES>;

Header Expected()
{
    using namespace tutorial;
    return {0x4847564d, kFormat, kTerrainVersion, static_cast<unsigned>(kWidth), static_cast<unsigned>(kDepth),
        std::bit_cast<std::uint32_t>(kSpacing), std::bit_cast<std::uint32_t>(kWorldMin.x), std::bit_cast<std::uint32_t>(kWorldMin.y),
        std::bit_cast<std::uint32_t>(kWorldMax.x), std::bit_cast<std::uint32_t>(kWorldMax.y)};
}

Digest Checksum(std::span<const float> heights)
{
    Digest digest{};
    crypto_hash_sha256(digest.data(), reinterpret_cast<const unsigned char*>(heights.data()), heights.size_bytes());
    return digest;
}

bool Finite(std::span<const float> heights)
{
    return std::ranges::all_of(heights, [](float h) { return std::isfinite(h); });
}

} // namespace

std::vector<float> Sample()
{
    std::vector<float> heights(kCount);
    const int count = static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1u, 4u));
    const auto rows = [&](int worker) {
        for (int z = kDepth * worker / count; z < kDepth * (worker + 1) / count; ++z) {
            for (int x = 0; x < kWidth; ++x) {
                heights[static_cast<std::size_t>(z) * kWidth + x] = tutorial::TerrainHeight(
                    tutorial::kWorldMin.x + static_cast<float>(x) * kSpacing,
                    tutorial::kWorldMin.y + static_cast<float>(z) * kSpacing);
            }
        }
    };
    // The caller participates. Join before the result can be moved out of the lambda's reach.
    {
        std::vector<std::jthread> workers;
        for (int i = 1; i < count; ++i) {
            try {
                workers.emplace_back(rows, i);
            } catch (const std::system_error&) {
                rows(i);
            }
        }
        rows(0);
    }
    return heights;
}

bool Write(const std::filesystem::path& path, std::span<const float> heights)
{
    if (heights.size() != kCount || !Finite(heights)) return false;
    const auto header = Expected();
    const auto digest = Checksum(heights);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
    out.write(reinterpret_cast<const char*>(digest.data()), sizeof(digest));
    out.write(reinterpret_cast<const char*>(heights.data()), static_cast<std::streamsize>(heights.size_bytes()));
    out.close();
    return out.good();
}

std::vector<float> Read(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    const auto bytes = static_cast<std::streamsize>(kCount * sizeof(float));
    if (!in || in.tellg() != static_cast<std::streamoff>(sizeof(Header) + sizeof(Digest)) + bytes) return {};
    in.seekg(0);
    Header header{};
    Digest digest{};
    if (!in.read(reinterpret_cast<char*>(header.data()), sizeof(header)) || header != Expected() ||
        !in.read(reinterpret_cast<char*>(digest.data()), sizeof(digest))) return {};
    std::vector<float> heights(kCount);
    if (!in.read(reinterpret_cast<char*>(heights.data()), bytes) || Checksum(heights) != digest || !Finite(heights)) return {};
    return heights;
}

} // namespace mv::ground
