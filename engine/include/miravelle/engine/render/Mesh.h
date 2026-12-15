#pragma once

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

// Geometry stored on the GPU, ready to draw.
class Mesh {
public:
    Mesh(const std::vector<Vertex>& vertices, const std::vector<std::uint32_t>& indices);
    ~Mesh();

    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void Draw() const;

    std::size_t IndexCount() const { return m_indexCount; }

private:
    void Release();

    unsigned m_vao = 0;
    unsigned m_vbo = 0;
    unsigned m_ebo = 0;
    std::size_t m_indexCount = 0;
};

} // namespace mv
