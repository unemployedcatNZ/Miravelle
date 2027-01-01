#pragma once

#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <cstdint>
#include <queue>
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

    // The same, a little at a time, so a hard search never holds up whoever asked: Begin, then Advance (each call
    // looking at up to `cells` cells) until it returns true, then TakeResult. Beginning again drops the search before.
    void Begin(const glm::vec3& start, const glm::vec3& goal, int maxExpansions = 300000);
    bool Advance(int cells);
    bool Searching() const { return m_phase != Phase::Idle; }
    Result TakeResult();
    void Cancel() { m_phase = Phase::Idle; }

    // True when a character can walk straight from `from` to `to` (feet heights follow the ground).
    bool CanWalkStraight(const glm::vec3& from, const glm::vec2& to) const;

    // Node counts cover every phase since Begin. Storage and allocation time
    // accumulate for the lifetime of this grid, excluding frontier and route vectors.
    struct Stats {
        std::size_t expanded = 0, flooded = 0, pages = 0, bytes = 0;
        double allocationMs = 0;
    };
    const Stats& Statistics() const { return m_stats; }

    float CellSize() const { return m_cellSize; }

    // Forgets which cells are walkable, after something in the world moved (a gate opened or closed).
    void Forget();

private:
    enum : std::uint8_t { Unknown = 0, Open = 1, Blocked = 2 };

    int Index(int x, int z) const { return z * m_cellsX + x; }
    glm::ivec2 CellOf(glm::vec2 p) const;
    glm::vec2 CenterOf(int x, int z) const;
    static constexpr int kSide = 64;
    static constexpr int kArea = kSide * kSide;
    struct Page {
        std::array<std::uint8_t, kArea> state, closed;
        std::array<float, kArea> height, cost;
        std::array<std::int32_t, kArea> parent;
        std::array<std::uint32_t, kArea> stamp, floodStamp;
    };
    std::size_t Slot(int x, int z) const { return static_cast<std::size_t>((z / kSide) * m_columns + x / kSide); }
    static std::size_t Offset(int x, int z) { return static_cast<std::size_t>((z % kSide) * kSide + x % kSide); }
    Page& PageAt(int x, int z);
    Page& Allocate(std::unique_ptr<Page>& slot);
    // Tests a cell reached from a neighbour whose feet were at `fromHeight`. Returns false if blocked.
    bool Visit(Page& page, int x, int z, float fromHeight);
    bool Visit(int x, int z, float fromHeight) { return Visit(PageAt(x, z), x, z, fromHeight); }
    // CanWalkStraight, but through the cell cache: cheap enough to straighten a long route with.
    bool CanWalkCells(const glm::vec3& from, const glm::vec2& to);
    bool Standable(glm::vec2 p, float fromHeight, float& height) const;
    // Open ground beside `goal` (within `reach` metres), leaving out anywhere known to be closed off.
    bool NearestGround(const glm::vec3& goal, float reach, glm::vec3& out) const;

    // The search from the start toward m_target.
    void StartSearch(const glm::vec3& target, int maxExpansions);
    bool AdvanceSearch(int& cells); // true: over (m_result says how it went)
    void CollectRoute(int best);
    // Whether m_target is closed off (the inside of a house): spreading out from it, against the way we'd walk.
    void StartFlood(const glm::vec3& from);
    enum class Flood : std::uint8_t { Going, ClosedOff, Open };
    Flood AdvanceFlood(int& cells);
    bool Finish();

    Stats m_stats;
    const CollisionWorld& m_world;
    MotorSettings m_motor;
    float m_cellSize;
    glm::vec2 m_origin;
    int m_cellsX = 0;
    int m_cellsZ = 0;

    // Stable page addresses. Parent links and frontier entries keep global row-major indices.
    int m_columns = 0;
    std::vector<std::unique_ptr<Page>> m_pages;
    std::uint32_t m_search = 0;

    // The search under way.
    enum class Phase : std::uint8_t {
        Idle,
        OnTop,    // briefly, for a way up onto the raised thing that was clicked
        Search,   // for the way there
        Flood,    // the search is getting long: is the goal closed off?
        LastTry,  // it isn't (or somewhere beside it isn't): search on to the end
    };
    struct Node {
        float f;
        int index;
        bool operator<(const Node& o) const { return f > o.f; } // min-heap
    };
    struct FloodCell {
        int index;
        float height;
    };
    Phase m_phase = Phase::Idle;
    glm::vec3 m_start{0.0f};
    glm::vec3 m_goal{0.0f};   // where they asked to go
    glm::vec3 m_target{0.0f}; // where the search is heading: the goal, or ground beside it
    int m_maxExpansions = 0;
    int m_limit = 0;          // expansions allowed this search
    int m_expansions = 0;
    int m_best = 0;           // closest to the target so far, used if it can't be reached
    float m_bestH = 0.0f;
    int m_alternatives = 0;   // spots tried in place of a closed-off goal
    std::priority_queue<Node> m_open;
    std::vector<FloodCell> m_flood;
    std::size_t m_floodNext = 0;
    std::uint32_t m_floodId = 0;
    Result m_result;
};

} // namespace mv
