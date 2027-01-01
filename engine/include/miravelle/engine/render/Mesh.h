#pragma once

#include "miravelle/engine/render/MeshChunks.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace mv {

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    // rgb = surface colour (linear). a = 1 for normally lit surfaces, 0 for flickering glow (fire, embers),
    // 0.5 for steady glow (markers, magic).
    glm::vec4 color;
};

// Geometry stored on the GPU, ready to draw. A whole area's worth is split into chunks, and only those in view are drawn.
class Mesh {
public:
    Mesh(const std::vector<Vertex>& vertices, std::vector<std::uint32_t> indices);
    ~Mesh();

    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    // `toClip` takes the mesh's own space to clip space.
    void Draw(const glm::mat4& toClip) const;

    std::size_t IndexCount() const { return m_indexCount; }

private:
    void Release();

    unsigned m_vao = 0;
    unsigned m_vbo = 0;
    unsigned m_ebo = 0;
    std::size_t m_indexCount = 0;
    std::vector<MeshChunk> m_chunks; // empty for a small mesh, always drawn whole
};

} // namespace mv
