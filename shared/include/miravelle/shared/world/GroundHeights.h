#pragma once

#include "miravelle/shared/world/TutorialTerrain.h"

#include <filesystem>
#include <span>
#include <vector>

// Render data for the water and grass shaders. Collision always uses TerrainHeight directly.
namespace mv::ground {

inline constexpr float kSpacing = 2.0f;
inline const int kWidth = static_cast<int>((tutorial::kWorldMax.x - tutorial::kWorldMin.x) / kSpacing) + 1;
inline const int kDepth = static_cast<int>((tutorial::kWorldMax.y - tutorial::kWorldMin.y) / kSpacing) + 1;
inline const auto kCount = static_cast<std::size_t>(kWidth) * kDepth;

std::vector<float> Sample();
bool Write(const std::filesystem::path& path, std::span<const float> heights);
// Empty on missing, stale or damaged data.
std::vector<float> Read(const std::filesystem::path& path);

} // namespace mv::ground
