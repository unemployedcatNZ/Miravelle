#pragma once

#include "miravelle/engine/render/Mesh.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace mv {

// Collects simple shapes into one combined mesh. Building a whole area into a few large
// meshes keeps draw calls low, which matters on modest graphics cards.
//
// All unit shapes are centred on the origin and fit inside a 1x1x1 cube;
// the transform positions, rotates and scales them.
class MeshBuilder {
public:
    // Unit cube: -0.5..0.5 on every axis.
    void AddBox(const glm::mat4& transform, const glm::vec4& color);
    // Convenience: axis-aligned box rotated by yaw (radians, around Y), positioned by its centre.
    void AddBox(const glm::vec3& center, const glm::vec3& size, const glm::vec4& color, float yaw = 0.0f);

    // Unit cylinder: radius 0.5, y from -0.5 to 0.5, with caps.
    void AddCylinder(const glm::mat4& transform, int segments, const glm::vec4& color);

    // Unit cone: base radius 0.5 at y = -0.5, tip at y = 0.5.
    void AddCone(const glm::mat4& transform, int segments, const glm::vec4& color);

    // Unit sphere: radius 0.5. Low ring/segment counts give a faceted, low-poly look.
    void AddSphere(const glm::mat4& transform, int rings, int segments, const glm::vec4& color);

    // A flat disc lying on the XZ plane (for scorch marks, puddles, decals), facing up.
    void AddDisc(const glm::vec3& center, float radius, int segments, const glm::vec4& color);

    // A grid of quads used for terrain. height(x, z) is sampled once per grid point;
    // color(position, normal) then picks the surface colour.
    void AddHeightGrid(const glm::vec2& minXZ, const glm::vec2& maxXZ, int cellsX, int cellsZ,
        const std::function<float(float, float)>& height,
        const std::function<glm::vec4(const glm::vec3&, const glm::vec3&)>& color);

    // Adds a raw triangle with a computed flat normal.
    void AddTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec4& color);

    Mesh Build() const;
    void Clear();

    std::size_t VertexCount() const { return m_vertices.size(); }
    std::size_t TriangleCount() const { return m_indices.size() / 3; }

private:
    std::uint32_t Push(const glm::vec3& position, const glm::vec3& normal, const glm::vec4& color);

    std::vector<Vertex> m_vertices;
    std::vector<std::uint32_t> m_indices;
};

// Helpers for building transforms in scene code.
glm::mat4 Transform(const glm::vec3& position, const glm::vec3& scale,
    float yaw = 0.0f, float pitch = 0.0f, float roll = 0.0f);

} // namespace mv
