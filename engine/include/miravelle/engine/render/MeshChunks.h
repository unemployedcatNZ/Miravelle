#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

// Splits a large mesh into squares of ground, so that only those in view need drawing.
namespace mv {

struct Vertex;

// Part of a mesh's index list, and the box that holds everything in it.
struct MeshChunk {
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
};

// Sorts the triangles in `indices` into squares `cellSize` metres across. Triangles bigger than a square share a chunk
// of their own. Within a chunk they keep their order.
std::vector<MeshChunk> SplitIntoChunks(std::span<const Vertex> vertices, std::vector<std::uint32_t>& indices, float cellSize);

// Whether any of the box could be seen through `toClip` (model space to clip space). May say yes to a box just outside.
bool BoxInView(const glm::mat4& toClip, const glm::vec3& min, const glm::vec3& max);

} // namespace mv
