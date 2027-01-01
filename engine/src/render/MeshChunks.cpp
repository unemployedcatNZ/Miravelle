#include "miravelle/engine/render/MeshChunks.h"

#include "miravelle/engine/render/Mesh.h"

#include <algorithm>
#include <cmath>

namespace mv {

std::vector<MeshChunk> SplitIntoChunks(std::span<const Vertex> vertices, std::vector<std::uint32_t>& indices, float cellSize)
{
    if (indices.empty()) return {};
    glm::vec2 lo(1e30f), hi(-1e30f);
    for (const Vertex& v : vertices) {
        lo = glm::min(lo, glm::vec2(v.position.x, v.position.z));
        hi = glm::max(hi, glm::vec2(v.position.x, v.position.z));
    }
    const glm::ivec2 cells = glm::ivec2((hi - lo) / cellSize) + 1;
    const std::size_t triangles = indices.size() / 3, oversized = static_cast<std::size_t>(cells.x) * static_cast<std::size_t>(cells.y);

    // Which chunk each triangle belongs to, and the box round each chunk.
    std::vector<MeshChunk> chunks(oversized + 1, {0, 0, glm::vec3(1e30f), glm::vec3(-1e30f)});
    std::vector<std::uint32_t> home(triangles);
    for (std::size_t t = 0; t < triangles; ++t) {
        const glm::vec3 &a = vertices[indices[t * 3]].position, &b = vertices[indices[t * 3 + 1]].position, &c = vertices[indices[t * 3 + 2]].position;
        const glm::vec3 min = glm::min(a, glm::min(b, c)), max = glm::max(a, glm::max(b, c));
        std::size_t at = oversized;
        if (std::max(max.x - min.x, max.z - min.z) <= cellSize) {
            const glm::ivec2 cell((glm::vec2(min.x + max.x, min.z + max.z) * 0.5f - lo) / cellSize);
            at = static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(cells.x) + static_cast<std::size_t>(cell.x);
        }
        home[t] = static_cast<std::uint32_t>(at);
        chunks[at].indexCount += 3;
        chunks[at].min = glm::min(chunks[at].min, min);
        chunks[at].max = glm::max(chunks[at].max, max);
    }

    // Lay the chunks out one after another.
    std::vector<std::uint32_t> next(chunks.size());
    std::uint32_t total = 0;
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        chunks[i].firstIndex = next[i] = total;
        total += chunks[i].indexCount;
    }
    std::vector<std::uint32_t> sorted(indices.size());
    for (std::size_t t = 0; t < triangles; ++t) {
        for (std::size_t k = 0; k < 3; ++k) sorted[next[home[t]]++] = indices[t * 3 + k];
    }
    indices = std::move(sorted);
    std::erase_if(chunks, [](const MeshChunk& c) { return c.indexCount == 0; });
    return chunks;
}

bool BoxInView(const glm::mat4& toClip, const glm::vec3& min, const glm::vec3& max)
{
    const glm::mat4 rows = glm::transpose(toClip);
    for (int axis = 0; axis < 3; ++axis) {
        for (const float side : {1.0f, -1.0f}) {
            const glm::vec4 plane = rows[3] + rows[axis] * side;
            // The corner of the box furthest to the inside of this plane.
            const glm::vec3 corner(plane.x > 0.0f ? max.x : min.x, plane.y > 0.0f ? max.y : min.y, plane.z > 0.0f ? max.z : min.z);
            if (glm::dot(glm::vec3(plane), corner) + plane.w < 0.0f) return false;
        }
    }
    return true;
}

} // namespace mv
