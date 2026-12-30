#pragma once

#include "miravelle/engine/render/Mesh.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <initializer_list>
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

    // A tapered cylinder: radius 0.5 at y = -0.5, 0.5 * topScale at y = 0.5, smooth sides, capped (limbs, bodies).
    void AddTaper(const glm::mat4& transform, int segments, float topScale, const glm::vec4& color);

    // Unit cone: base radius 0.5 at y = -0.5, tip at y = 0.5.
    void AddCone(const glm::mat4& transform, int segments, const glm::vec4& color);

    // Unit sphere: radius 0.5. Low ring/segment counts give a faceted, low-poly look.
    void AddSphere(const glm::mat4& transform, int rings, int segments, const glm::vec4& color);
    // As AddSphere, but smooth-shaded: normals vary across the surface, so it reads as round rather than faceted.
    void AddSmoothSphere(const glm::mat4& transform, int rings, int segments, const glm::vec4& color);

    // A flat disc lying on the XZ plane (for scorch marks, puddles, decals), facing up.
    void AddDisc(const glm::vec3& center, float radius, int segments, const glm::vec4& color);

    // A grid of quads used for terrain. height(x, z) is sampled once per grid point;
    // color(position, normal) then picks the surface colour.
    void AddHeightGrid(const glm::vec2& minXZ, const glm::vec2& maxXZ, int cellsX, int cellsZ,
        const std::function<float(float, float)>& height,
        const std::function<glm::vec4(const glm::vec3&, const glm::vec3&)>& color);

    // Adds a raw triangle with a computed flat normal.
    void AddTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec4& color);

    // Open-ended surface through elliptical rings, ordered bottom to top in model space.
    struct Ring {
        glm::vec3 center;
        glm::vec2 radii;
        glm::vec4 color;
    };
    void AddProfile(std::initializer_list<Ring> rings, int segments);

    // Smooth-shaded cloth, seen from both sides: point(u, v) for u and v from 0 to 1. `front` is the colour on the side
    // facing cross(along u, along v), `back` the colour on the other.
    void AddCloth(int columns, int rows, const std::function<glm::vec3(float, float)>& point, const glm::vec4& front, const glm::vec4& back);

    // Wreckage: a way to burn or break down everything built while it's set (the same area, after a disaster).
    struct Ruin {
        // How high anything still stands at (x, z): shapes wholly above are gone, upright ones reaching past are cut
        // down to it. Leave empty (or return a huge number) where nothing has fallen.
        std::function<float(float x, float z)> top;
        // Recolours a shape (or, for terrain, a point of it) at `at`; false leaves the shape out (leaves, grass).
        // `ground` is true for the terrain, which is never left out.
        std::function<bool(glm::vec4& color, const glm::vec3& at, bool ground)> recolor;
    };
    // `offset` is added to positions before asking the ruin about them (for things built around the origin).
    void SetRuin(const Ruin* ruin, glm::vec3 offset = glm::vec3(0.0f)) { m_ruin = ruin; m_ruinOffset = offset; }
    const Ruin* GetRuin() const { return m_ruin; }

    Mesh Build() const;
    void Clear();

    std::size_t VertexCount() const { return m_vertices.size(); }
    std::size_t TriangleCount() const { return m_indices.size() / 3; }

private:
    std::uint32_t Push(const glm::vec3& position, const glm::vec3& normal, const glm::vec4& color);
    // Applies the ruin to a unit shape about to be added: false if it's gone.
    bool Wreck(glm::mat4& transform, glm::vec4& color) const;
    void AddBoxShape(const glm::mat4& transform, const glm::vec4& color);
    void AddCylinderShape(const glm::mat4& transform, int segments, const glm::vec4& color);

    const Ruin* m_ruin = nullptr;
    glm::vec3 m_ruinOffset{0.0f};

    std::vector<Vertex> m_vertices;
    std::vector<std::uint32_t> m_indices;
};

// Helpers for building transforms in scene code.
glm::mat4 Transform(const glm::vec3& position, const glm::vec3& scale,
    float yaw = 0.0f, float pitch = 0.0f, float roll = 0.0f);

} // namespace mv
