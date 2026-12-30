#include "miravelle/shared/world/Pathfinder.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mv {

namespace {

constexpr float kClearance = 0.12f; // extra room kept from walls so the route isn't scraping them
constexpr float kMaxDrop = 1.2f;    // highest ledge a route will step down from
constexpr int kLongSearch = 1500;   // cells looked at before asking whether the goal can be reached at all
constexpr int kClosedOffCells = 2500; // the largest space looked round to see whether it's closed off (625 square metres)
constexpr int kMaxAlternatives = 6; // spots tried beside a closed-off goal before settling for as near as we can get

float Octile(glm::ivec2 a, glm::ivec2 b)
{
    const float dx = static_cast<float>(std::abs(a.x - b.x));
    const float dz = static_cast<float>(std::abs(a.y - b.y));
    return std::max(dx, dz) + 0.41421356f * std::min(dx, dz);
}

} // namespace

Pathfinder::Pathfinder(const CollisionWorld& world, const MotorSettings& motor, float cellSize)
    : Pathfinder(world, motor, world.MinBounds(), world.MaxBounds(), cellSize)
{
}

Pathfinder::Pathfinder(const CollisionWorld& world, const MotorSettings& motor, glm::vec2 regionMin, glm::vec2 regionMax, float cellSize)
    : m_world(world)
    , m_motor(motor)
    , m_cellSize(cellSize)
    , m_origin(regionMin)
{
    const glm::vec2 size = regionMax - regionMin;
    m_cellsX = std::max(1, static_cast<int>(std::ceil(size.x / cellSize)));
    m_cellsZ = std::max(1, static_cast<int>(std::ceil(size.y / cellSize)));
    const std::size_t count = static_cast<std::size_t>(m_cellsX) * static_cast<std::size_t>(m_cellsZ);
    m_state.assign(count, Unknown);
    m_height.assign(count, 0.0f);
    m_stamp.assign(count, 0);
    m_cost.assign(count, 0.0f);
    m_parent.assign(count, -1);
    m_closed.assign(count, 0);
    m_floodStamp.assign(count, 0);
}

glm::ivec2 Pathfinder::CellOf(glm::vec2 p) const
{
    const glm::vec2 c = (p - m_origin) / m_cellSize;
    return {std::clamp(static_cast<int>(std::floor(c.x)), 0, m_cellsX - 1), std::clamp(static_cast<int>(std::floor(c.y)), 0, m_cellsZ - 1)};
}

glm::vec2 Pathfinder::CenterOf(int x, int z) const
{
    return m_origin + (glm::vec2(static_cast<float>(x), static_cast<float>(z)) + 0.5f) * m_cellSize;
}

bool Pathfinder::Standable(glm::vec2 p, float fromHeight, float& height) const
{
    // Terrain rising more than a step blocks, just like in the character motor.
    if (m_world.TerrainHeight(p.x, p.y) > fromHeight + m_motor.stepHeight) {
        return false;
    }
    if (m_world.TerrainHeight(p.x, p.y) < m_world.WadeFloor()) return false; // too deep to wade
    height = m_world.GroundHeight(p.x, p.y, fromHeight, m_motor.stepHeight);
    if (height < fromHeight - kMaxDrop) {
        return false; // a ledge or cliff edge
    }
    const glm::vec2 pushed = m_world.ResolveCircle(p, m_motor.radius + kClearance, height, m_motor.height, m_motor.stepHeight);
    return glm::distance(pushed, p) < 1e-3f;
}

void Pathfinder::Forget()
{
    std::fill(m_state.begin(), m_state.end(), static_cast<std::uint8_t>(Unknown));
}

bool Pathfinder::Visit(int x, int z, float fromHeight)
{
    const int i = Index(x, z);
    if (m_state[i] == Unknown) {
        float h = 0.0f;
        m_state[i] = Standable(CenterOf(x, z), fromHeight, h) ? Open : Blocked;
        m_height[i] = h;
    }
    if (m_state[i] != Open) {
        return false;
    }
    // Cached heights come from the first approach; still refuse a climb that is too high.
    return m_height[i] <= fromHeight + m_motor.stepHeight && m_height[i] >= fromHeight - kMaxDrop;
}

bool Pathfinder::CanWalkCells(const glm::vec3& from, const glm::vec2& to)
{
    const glm::vec2 start(from.x, from.z);
    const float length = glm::distance(start, to);
    const int samples = std::max(1, static_cast<int>(std::ceil(length / (m_cellSize * 0.5f))));
    const glm::ivec2 first = CellOf(start);
    float height = from.y;
    glm::ivec2 last = first;
    for (int s = 1; s <= samples; ++s) {
        const glm::ivec2 cell = CellOf(glm::mix(start, to, static_cast<float>(s) / static_cast<float>(samples)));
        if (cell == last) continue;
        // A diagonal step between cells needs both of the cells beside it open too, as in the search.
        if (cell.x != last.x && cell.y != last.y && (!Visit(cell.x, last.y, height) || !Visit(last.x, cell.y, height))) return false;
        if (!Visit(cell.x, cell.y, height)) return false;
        height = m_height[Index(cell.x, cell.y)];
        last = cell;
    }
    return true;
}

bool Pathfinder::CanWalkStraight(const glm::vec3& from, const glm::vec2& to) const
{
    const glm::vec2 start(from.x, from.z);
    const float length = glm::distance(start, to);
    const int samples = std::max(1, static_cast<int>(std::ceil(length / (m_cellSize * 0.5f))));
    float height = from.y;
    for (int s = 1; s <= samples; ++s) {
        const glm::vec2 p = glm::mix(start, to, static_cast<float>(s) / static_cast<float>(samples));
        float h = 0.0f;
        if (!Standable(p, height, h)) {
            return false;
        }
        height = h;
    }
    return true;
}

Pathfinder::Result Pathfinder::FindPath(const glm::vec3& start, const glm::vec3& goal, int maxExpansions)
{
    Begin(start, goal, maxExpansions);
    while (!Advance(4096)) {
    }
    return TakeResult();
}

Pathfinder::Result Pathfinder::TakeResult()
{
    return std::exchange(m_result, Result{});
}

bool Pathfinder::Finish()
{
    m_phase = Phase::Idle;
    if (m_alternatives > 0) m_result.reachedGoal = false; // only somewhere near it
    return true;
}

void Pathfinder::Begin(const glm::vec3& start, const glm::vec3& goal, int maxExpansions)
{
    m_phase = Phase::Idle;
    m_result = {};
    m_start = start;
    m_goal = goal;
    m_maxExpansions = maxExpansions;
    m_alternatives = 0;
    m_flood.clear();
    if (++m_floodId == 0) { // wrapped: clear it
        std::fill(m_floodStamp.begin(), m_floodStamp.end(), 0u);
        m_floodId = 1;
    }
    // Short, clear trips need no search at all.
    if (CanWalkStraight(start, {goal.x, goal.z})) {
        m_result.waypoints.push_back(goal);
        m_result.reachedGoal = true;
        return;
    }
    // Clicked on top of something (a crate, a wall)? It may be reachable by stairs, so try briefly;
    // otherwise walk to the nearest open ground beside it.
    const float terrain = m_world.TerrainHeight(goal.x, goal.z);
    float h = 0.0f;
    if (goal.y > terrain + m_motor.stepHeight) {
        m_phase = Phase::OnTop;
        StartSearch(goal, std::min(maxExpansions, 8000));
        return;
    }
    glm::vec3 target = goal;
    if (!Standable({goal.x, goal.z}, goal.y, h) && !NearestGround(goal, 6.0f, target)) target = goal;
    m_phase = Phase::Search;
    StartSearch(target, maxExpansions);
}

bool Pathfinder::Advance(int cells)
{
    while (cells > 0) {
        switch (m_phase) {
        case Phase::Idle:
            return true;
        case Phase::OnTop: {
            if (!AdvanceSearch(cells)) return false;
            if (m_result.reachedGoal) return Finish();
            m_result = {};
            glm::vec3 beside = m_goal;
            if (!NearestGround(m_goal, 6.0f, beside)) beside = m_goal;
            m_phase = Phase::Search;
            StartSearch(beside, m_maxExpansions);
            break;
        }
        case Phase::Search: {
            const int allowed = std::min(cells, kLongSearch - m_expansions);
            int left = allowed;
            if (AdvanceSearch(left)) return Finish();
            cells -= allowed - left;
            if (m_expansions < kLongSearch) return false;
            // Taking a while: before looking over half the land, see whether the goal can be reached at all.
            m_phase = Phase::Flood;
            StartFlood(m_target);
            break;
        }
        case Phase::Flood: {
            const Flood flood = AdvanceFlood(cells);
            if (flood == Flood::Going) return false;
            if (flood == Flood::Open) {
                if (m_alternatives > 0) StartSearch(m_target, m_maxExpansions); // otherwise carry on where we left off
                m_phase = Phase::LastTry;
                break;
            }
            // Closed off. Somewhere just outside it instead?
            glm::vec3 beside;
            if (++m_alternatives <= kMaxAlternatives && NearestGround(m_goal, 12.0f, beside)) {
                m_target = beside;
                StartFlood(beside);
                break;
            }
            // Nowhere near can be reached: as close as the search has come already.
            CollectRoute(m_best);
            return Finish();
        }
        case Phase::LastTry:
            return AdvanceSearch(cells) && Finish();
        }
    }
    return m_phase == Phase::Idle;
}

bool Pathfinder::NearestGround(const glm::vec3& goal, float reach, glm::vec3& out) const
{
    const glm::vec2 goalXZ(goal.x, goal.z);
    const glm::ivec2 goalCell = CellOf(goalXZ);
    const int maxRing = static_cast<int>(reach / m_cellSize);
    for (int ring = 1; ring <= maxRing; ++ring) {
        float bestDistance = 1e30f;
        for (int dz = -ring; dz <= ring; ++dz) {
            for (int dx = -ring; dx <= ring; ++dx) {
                if (std::max(std::abs(dx), std::abs(dz)) != ring) {
                    continue;
                }
                const int x = goalCell.x + dx;
                const int z = goalCell.y + dz;
                if (x < 0 || z < 0 || x >= m_cellsX || z >= m_cellsZ) {
                    continue;
                }
                if (m_floodStamp[Index(x, z)] == m_floodId) {
                    continue; // closed off
                }
                const glm::vec2 c = CenterOf(x, z);
                float h = 0.0f;
                if (Standable(c, m_world.TerrainHeight(c.x, c.y), h) && glm::distance(c, goalXZ) < bestDistance) {
                    bestDistance = glm::distance(c, goalXZ);
                    out = {c.x, h, c.y};
                }
            }
        }
        if (bestDistance < 1e29f) {
            return true;
        }
    }
    return false;
}

void Pathfinder::StartSearch(const glm::vec3& target, int maxExpansions)
{
    if (++m_search == 0) { // stamp wrapped: clear it
        std::fill(m_stamp.begin(), m_stamp.end(), 0u);
        m_search = 1;
    }
    m_target = target;
    m_limit = maxExpansions;
    m_expansions = 0;
    m_open = {};
    const glm::ivec2 startCell = CellOf({m_start.x, m_start.z});
    const int startIndex = Index(startCell.x, startCell.y);
    // The start cell is always usable (we are standing in it, even if pressed against a wall).
    m_state[startIndex] = Open;
    m_height[startIndex] = m_start.y;
    m_stamp[startIndex] = m_search;
    m_cost[startIndex] = 0.0f;
    m_parent[startIndex] = -1;
    m_closed[startIndex] = 0;
    m_best = startIndex;
    m_bestH = Octile(startCell, CellOf({target.x, target.z}));
    m_open.push({m_bestH, startIndex});
}

bool Pathfinder::AdvanceSearch(int& cells)
{
    const glm::ivec2 goalCell = CellOf({m_target.x, m_target.z});
    const int goalIndex = Index(goalCell.x, goalCell.y);
    const auto touch = [&](int i) {
        if (m_stamp[i] != m_search) {
            m_stamp[i] = m_search;
            m_cost[i] = 1e30f;
            m_parent[i] = -1;
            m_closed[i] = 0;
        }
    };
    static constexpr int kDX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    static constexpr int kDZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};

    while (!m_open.empty() && m_expansions < m_limit) {
        if (cells <= 0) return false;
        const Node node = m_open.top();
        m_open.pop();
        if (m_closed[node.index]) {
            continue;
        }
        m_closed[node.index] = 1;
        ++m_expansions;
        --cells;
        if (node.index == goalIndex) {
            m_best = goalIndex;
            m_result.reachedGoal = true;
            break;
        }

        const int cx = node.index % m_cellsX;
        const int cz = node.index / m_cellsX;
        const float h = Octile({cx, cz}, goalCell);
        if (h < m_bestH) {
            m_bestH = h;
            m_best = node.index;
        }

        const float fromHeight = m_height[node.index];
        bool straightOpen[4] = {false, false, false, false};
        for (int d = 0; d < 8; ++d) {
            const int nx = cx + kDX[d];
            const int nz = cz + kDZ[d];
            if (nx < 0 || nz < 0 || nx >= m_cellsX || nz >= m_cellsZ) {
                continue;
            }
            if (d >= 4) {
                // No cutting corners: both side cells must be open for a diagonal step.
                const bool sideX = straightOpen[kDX[d] > 0 ? 0 : 1];
                const bool sideZ = straightOpen[kDZ[d] > 0 ? 2 : 3];
                if (!sideX || !sideZ) {
                    continue;
                }
            }
            if (!Visit(nx, nz, fromHeight)) {
                continue;
            }
            if (d < 4) {
                straightOpen[d] = true;
            }
            const int ni = Index(nx, nz);
            touch(ni);
            if (m_closed[ni]) {
                continue;
            }
            const float step = d < 4 ? 1.0f : 1.41421356f;
            const float cost = m_cost[node.index] + step;
            if (cost < m_cost[ni]) {
                m_cost[ni] = cost;
                m_parent[ni] = node.index;
                m_open.push({cost + Octile({nx, nz}, goalCell), ni});
            }
        }
    }

    CollectRoute(m_best);
    return true;
}

void Pathfinder::StartFlood(const glm::vec3& from)
{
    const glm::ivec2 cell = CellOf({from.x, from.z});
    const int index = Index(cell.x, cell.y);
    m_flood.clear();
    m_floodNext = 0;
    m_flood.push_back({index, from.y});
    m_floodStamp[index] = m_floodId;
}

Pathfinder::Flood Pathfinder::AdvanceFlood(int& cells)
{
    static constexpr int kDX[4] = {1, -1, 0, 0};
    static constexpr int kDZ[4] = {0, 0, 1, -1};
    const glm::ivec2 startCell = CellOf({m_start.x, m_start.z});
    const int startIndex = Index(startCell.x, startCell.y);
    while (m_floodNext < m_flood.size()) {
        if (cells <= 0) return Flood::Going;
        --cells;
        const FloodCell cell = m_flood[m_floodNext++];
        if (cell.index == startIndex || m_flood.size() > kClosedOffCells) return Flood::Open;
        // Every cell we could have stepped here from. (Diagonal steps need both sides open, so they lead nowhere new.)
        for (int d = 0; d < 4; ++d) {
            const int x = cell.index % m_cellsX + kDX[d], z = cell.index / m_cellsX + kDZ[d];
            if (x < 0 || z < 0 || x >= m_cellsX || z >= m_cellsZ) continue;
            const int index = Index(x, z);
            if (index == startIndex) return Flood::Open;
            if (m_floodStamp[index] == m_floodId) continue;
            // From as high as we'd drop or as low as we'd climb. Not remembered: these are asked from the wrong side.
            // If in doubt it counts as a way in, which costs only time.
            float h = 0.0f;
            if (!Standable(CenterOf(x, z), cell.height + kMaxDrop - m_motor.stepHeight, h) && !Standable(CenterOf(x, z), cell.height, h)) continue;
            m_floodStamp[index] = m_floodId;
            m_flood.push_back({index, h});
        }
    }
    return Flood::ClosedOff;
}

void Pathfinder::CollectRoute(int best)
{
    const glm::ivec2 startCell = CellOf({m_start.x, m_start.z});
    if (best == Index(startCell.x, startCell.y)) {
        return; // nowhere closer to go
    }

    // Walk back from the end to collect the cell route.
    std::vector<glm::vec3> cells;
    for (int i = best; i != -1; i = m_parent[i]) {
        const glm::vec2 c = CenterOf(i % m_cellsX, i / m_cellsX);
        cells.push_back({c.x, m_height[i], c.y});
    }
    std::reverse(cells.begin(), cells.end());
    cells.front() = m_start;
    if (m_result.reachedGoal) {
        cells.back() = m_target;
    }

    // Smooth: from each point, jump to the farthest later point reachable in a straight line.
    std::size_t current = 0;
    while (current + 1 < cells.size()) {
        std::size_t next = current + 1;
        const std::size_t farthest = std::min(cells.size() - 1, current + 80);
        for (std::size_t j = farthest; j > current + 1; --j) {
            if (CanWalkCells(cells[current], {cells[j].x, cells[j].z})) {
                next = j;
                break;
            }
        }
        m_result.waypoints.push_back(cells[next]);
        current = next;
    }
}

} // namespace mv
