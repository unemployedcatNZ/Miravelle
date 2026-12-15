#pragma once

#include <cstdint>

namespace mv {

// Character levels, 1 to 100, and the experience (XP) needed to reach each one.
//
// Each level takes much more than the last: the XP from level L to L + 1 is about
// 100 * L^1.5 * 1.055^(L - 1), rounded to the nearest 10. So level 2 takes 100 XP, level 10 a
// few thousand, and the climb from 99 to 100 takes nearly 19 million (270 million in all).
// Shared so the server and client agree on every number.
namespace experience {

inline constexpr int kMaxLevel = 100;

// XP needed to go from `level` to `level + 1`. Zero at (or past) the maximum level.
std::int64_t ToNextLevel(int level);

// Total XP a character has when they first reach `level` (0 for level 1).
std::int64_t TotalForLevel(int level);

// The level a character with this much total XP is at.
int LevelForTotal(std::int64_t totalXp);

} // namespace experience

// A character's experience: their total XP, and their level worked out from it.
class Experience {
public:
    Experience() = default;
    explicit Experience(std::int64_t totalXp);

    // Adds XP (negative amounts are ignored) and returns how many levels that gained.
    // XP stops counting at the maximum level.
    int Add(std::int64_t amount);

    std::int64_t Total() const { return m_total; }
    int Level() const { return m_level; }
    bool IsMaxLevel() const { return m_level >= experience::kMaxLevel; }

    // Progress through the current level: XP earned since reaching it, and XP the whole level takes.
    std::int64_t IntoLevel() const;
    std::int64_t LevelSize() const;
    // 0 to 1 through the current level (1 at the maximum level).
    float Progress() const;

private:
    std::int64_t m_total = 0;
    int m_level = 1;
};

} // namespace mv
