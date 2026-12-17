#pragma once

#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace mv {

// Finds walking routes around obstacles with A* on a fine grid laid over the collision world.
// Cells are tested lazily (and remembered) the first time a search reaches them, so there is
// no up-front cost. Lives in shared code so the server can plan NPC routes the same way.
class Pathfinder {
public:
    struct Result {
        std::vector<glm::vec3> waypoints; // from the first point to walk to, ending at the goal
        bool reachedGoal = false;         // false: the route ends at the closest reachable spot
    };

    Pathfinder(const CollisionWorld& world, const MotorSettings& motor, float cellSize = 0.5f);
    // Planning only within part of the world (the land you're on).
    Pathfinder(const CollisionWorld& world, const MotorSettings& motor, glm::vec2 regionMin, glm::vec2 regionMax, float cellSize = 0.5f);

    // Plans a route from `start` (feet position) to `goal`. Returns an empty route when there is
    // nowhere better to go than where you already are.
    Result FindPath(const glm::vec3& start, const glm::vec3& goal, int maxExpansions = 300000);

    // True when a character can walk straight from `from` to `to` (feet heights follow the ground).
    bool CanWalkStraight(const glm::vec3& from, const glm::vec2& to) const;

    float CellSize() const { return m_cellSize; }

    // Forgets which cells are walkable, after something in the world moved (a gate opened or closed).
    void Forget();

private:
    enum : std::uint8_t { Unknown = 0, Open = 1, Blocked = 2 };

    int Index(int x, int z) const { return z * m_cellsX + x; }
    glm::ivec2 CellOf(glm::vec2 p) const;
    glm::vec2 CenterOf(int x, int z) const;
    // Tests a cell reached from a neighbour whose feet were at `fromHeight`. Returns false if blocked.
    bool Visit(int x, int z, float fromHeight);
    // CanWalkStraight, but through the cell cache: cheap enough to straighten a long route with.
    bool CanWalkCells(const glm::vec3& from, const glm::vec2& to);
    bool Standable(glm::vec2 p, float fromHeight, float& height) const;
    Result Search(const glm::vec3& start, const glm::vec3& goal, int maxExpansions);
    bool NearestGround(const glm::vec3& goal, glm::vec3& out) const;

    const CollisionWorld& m_world;
    MotorSettings m_motor;
    float m_cellSize;
    glm::vec2 m_origin;
    int m_cellsX = 0;
    int m_cellsZ = 0;

    // Per-cell cache (filled lazily).
    std::vector<std::uint8_t> m_state;
    std::vector<float> m_height;

    // Per-search scratch, reset cheaply with a search stamp.
    std::vector<std::uint32_t> m_stamp;
    std::vector<float> m_cost;
    std::vector<std::int32_t> m_parent;
    std::vector<std::uint8_t> m_closed;
    std::uint32_t m_search = 0;
};

} // namespace mv
