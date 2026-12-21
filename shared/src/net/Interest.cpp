#include "miravelle/shared/net/Interest.h"

#include <cmath>

namespace mv::net {

void InterestGrid::Insert(std::uint32_t id, glm::vec2 position)
{
    const int x = static_cast<int>(std::floor(position.x / m_cellSize));
    const int z = static_cast<int>(std::floor(position.y / m_cellSize));
    m_cells[Key(x, z)].push_back({id, position});
}

void InterestGrid::Query(glm::vec2 center, float radius, std::vector<std::uint32_t>& out) const
{
    const int x0 = static_cast<int>(std::floor((center.x - radius) / m_cellSize));
    const int x1 = static_cast<int>(std::floor((center.x + radius) / m_cellSize));
    const int z0 = static_cast<int>(std::floor((center.y - radius) / m_cellSize));
    const int z1 = static_cast<int>(std::floor((center.y + radius) / m_cellSize));
    const float radiusSquared = radius * radius;
    for (int z = z0; z <= z1; ++z) {
        for (int x = x0; x <= x1; ++x) {
            const auto it = m_cells.find(Key(x, z));
            if (it == m_cells.end()) continue;
            for (const Entry& e : it->second) {
                const glm::vec2 d = e.position - center;
                if (glm::dot(d, d) <= radiusSquared) {
                    out.push_back(e.id);
                }
            }
        }
    }
}

InterestChange UpdateInterest(std::uint32_t viewer, glm::vec2 viewerPosition, const InterestGrid& grid,
    const std::unordered_map<std::uint32_t, glm::vec2>& positions, std::unordered_set<std::uint32_t>& known,
    const std::function<bool(std::uint32_t)>& canSee)
{
    InterestChange change;

    // Drop anyone who has gone too far, or left the world altogether.
    for (auto it = known.begin(); it != known.end();) {
        const auto where = positions.find(*it);
        if (where == positions.end() || glm::distance(where->second, viewerPosition) > kInterestLeaveRadius || (canSee && !canSee(*it))) {
            change.left.push_back(*it);
            it = known.erase(it);
        } else {
            ++it;
        }
    }

    std::vector<std::uint32_t> nearby;
    grid.Query(viewerPosition, kInterestEnterRadius, nearby);
    for (const std::uint32_t id : nearby) {
        // Existing members already passed the leave-radius and phase checks above.
        if (id != viewer && !known.contains(id) && (!canSee || canSee(id))) {
            known.insert(id);
            change.entered.push_back(id);
        }
    }
    return change;
}

} // namespace mv::net
