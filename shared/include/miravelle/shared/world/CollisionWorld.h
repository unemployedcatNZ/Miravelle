#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace mv {

// The solid shapes of an area, used for character movement.
// Lives in shared code so the server can run exactly the same movement rules as the client.
//
// Shapes are upright: oriented boxes or vertical cylinders, each with a bottom and top height.
// A shape whose top is within a character's step height can be stood on; anything taller blocks.
class CollisionWorld {
public:
    using GroundFunction = std::function<float(float x, float z)>;

    explicit CollisionWorld(GroundFunction ground, glm::vec2 minXZ, glm::vec2 maxXZ);

    // size = full extents; yaw rotates around the vertical axis (radians), matching mv::Transform.
    void AddBox(const glm::vec3& center, const glm::vec3& size, float yaw = 0.0f);
    void AddCylinder(const glm::vec2& center, float radius, float bottom, float top);

    // A box that can be switched off and on again (a gate that opens). Built in code on both sides,
    // so it isn't saved with the other shapes or counted in their fingerprint. Returns its handle.
    std::size_t AddSwitchableBox(const glm::vec3& center, const glm::vec3& size, float yaw = 0.0f);
    void SetSolid(std::size_t handle, bool solid);

    // Terrain height only.
    float TerrainHeight(float x, float z) const { return m_ground(x, z); }

    // Highest surface under (x, z) that a character with feet at feetY can stand on.
    float GroundHeight(float x, float z, float feetY, float stepHeight) const;

    // Pushes a standing circle out of every shape that blocks it. Returns the corrected position.
    glm::vec2 ResolveCircle(glm::vec2 position, float radius, float feetY, float height, float stepHeight) const;

    // Casts a ray against the terrain and solid shapes. On a hit, `hit` is the surface point
    // (for shapes, their top at that spot) and the function returns true.
    // `distance`, if given, gets how far along the ray the hit is.
    bool Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, glm::vec3& hit, float* distance = nullptr) const;

    // The sea: nobody can walk to where the ground lies below this (falling past it is another matter).
    void SetWadeFloor(float height) { m_wadeFloor = height; }
    float WadeFloor() const { return m_wadeFloor; }

    const glm::vec2& MinBounds() const { return m_min; }
    const glm::vec2& MaxBounds() const { return m_max; }
    std::size_t ShapeCount() const { return m_shapes.size(); }

    // The solid shapes as bytes, so the server can load exactly what the client built (the ground is code, not data).
    std::vector<std::uint8_t> SaveShapes() const;
    // Adds the shapes from SaveShapes(). Returns false (adding nothing) if the data is not a shape file.
    bool LoadShapes(std::span<const std::uint8_t> data);
    // A fingerprint of the shapes; client and server compare these to be sure they share one world.
    std::uint64_t ShapesHash() const;

private:
    struct Shape {
        glm::vec2 center;
        glm::vec2 axisX;       // box local X axis in world XZ
        glm::vec2 axisZ;       // box local Z axis in world XZ
        glm::vec2 halfExtents; // box only
        float radius;          // cylinder only
        float bottom;
        float top;
        bool cylinder;
        bool switchable = false; // see AddSwitchableBox
        float solidBottom = 0.0f, solidTop = 0.0f; // its heights while solid
    };

    void AddShape(const Shape& s);
    void Insert(std::uint32_t index, glm::vec2 boundsMin, glm::vec2 boundsMax);
    void Gather(glm::vec2 boundsMin, glm::vec2 boundsMax, std::vector<std::uint32_t>& out) const;
    static bool Contains(const Shape& s, glm::vec2 p, float margin);

    GroundFunction m_ground;
    float m_wadeFloor = -1e9f;
    glm::vec2 m_min;
    glm::vec2 m_max;
    float m_cellSize = 8.0f;
    int m_cellsX = 1;
    int m_cellsZ = 1;
    std::vector<Shape> m_shapes;
    std::vector<std::vector<std::uint32_t>> m_cells;
    mutable std::vector<std::uint32_t> m_scratch;
    mutable std::vector<std::uint32_t> m_stamp;
    mutable std::uint32_t m_query = 0;
    // Nothing is higher than this (found when first needed): a ray climbing above it has missed everything.
    mutable float m_terrainCeiling = -1e30f;
    mutable float m_ceiling = -1e30f;
    mutable std::size_t m_ceilingShapes = static_cast<std::size_t>(-1);
    float Ceiling() const;
};

} // namespace mv
