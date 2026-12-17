#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mv::net {

// Interest management: each player only hears about characters near them.
//
// Someone comes into view within kEnterRadius and stays in view until they're beyond kLeaveRadius,
// so a character walking along the edge doesn't flicker in and out.
inline constexpr float kInterestEnterRadius = 100.0f;
inline constexpr float kInterestLeaveRadius = 120.0f;

// A grid of who is where, so finding everyone near a spot doesn't mean checking everyone in the world.
class InterestGrid {
public:
    explicit InterestGrid(float cellSize = 40.0f) : m_cellSize(cellSize) {}

    void Clear() { m_cells.clear(); }
    void Insert(std::uint32_t id, glm::vec2 position);
    // Everyone within `radius` of `center` (order not defined).
    void Query(glm::vec2 center, float radius, std::vector<std::uint32_t>& out) const;

private:
    struct Entry {
        std::uint32_t id;
        glm::vec2 position;
    };
    std::int64_t Key(int x, int z) const { return (static_cast<std::int64_t>(x) << 32) ^ static_cast<std::uint32_t>(z); }
    float m_cellSize;
    std::unordered_map<std::int64_t, std::vector<Entry>> m_cells;
};

// Works out who `viewer` should now know about. `known` is updated; `entered` and `left` say what changed.
struct InterestChange {
    std::vector<std::uint32_t> entered;
    std::vector<std::uint32_t> left;
};
InterestChange UpdateInterest(std::uint32_t viewer, glm::vec2 viewerPosition, const InterestGrid& grid,
    const std::unordered_map<std::uint32_t, glm::vec2>& positions, std::unordered_set<std::uint32_t>& known,
    const std::function<bool(std::uint32_t)>& canSee = {}); // optional: false hides someone even up close (phasing)

} // namespace mv::net
