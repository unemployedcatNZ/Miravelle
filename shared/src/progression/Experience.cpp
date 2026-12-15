#include "miravelle/shared/progression/Experience.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace mv {

namespace experience {

namespace {

// Tuning: the base amount, how sharply it climbs with level, and the extra growth per level.
constexpr double kBase = 100.0;
constexpr double kPower = 1.5;
constexpr double kGrowth = 1.055;

// totals[L] = total XP on first reaching level L (index 0 unused).
const std::array<std::int64_t, kMaxLevel + 1>& Totals()
{
    static const auto table = [] {
        std::array<std::int64_t, kMaxLevel + 1> t{};
        t[1] = 0;
        for (int level = 1; level < kMaxLevel; ++level) {
            const double raw = kBase * std::pow(static_cast<double>(level), kPower) * std::pow(kGrowth, static_cast<double>(level - 1));
            const auto step = static_cast<std::int64_t>(std::llround(raw / 10.0)) * 10;
            t[static_cast<std::size_t>(level + 1)] = t[static_cast<std::size_t>(level)] + step;
        }
        return t;
    }();
    return table;
}

} // namespace

std::int64_t TotalForLevel(int level)
{
    level = std::clamp(level, 1, kMaxLevel);
    return Totals()[static_cast<std::size_t>(level)];
}

std::int64_t ToNextLevel(int level)
{
    if (level >= kMaxLevel) {
        return 0;
    }
    level = std::max(level, 1);
    return TotalForLevel(level + 1) - TotalForLevel(level);
}

int LevelForTotal(std::int64_t totalXp)
{
    const auto& t = Totals();
    // The last level whose starting total we've reached.
    const auto it = std::upper_bound(t.begin() + 1, t.end(), totalXp);
    return std::clamp(static_cast<int>(it - t.begin()) - 1, 1, kMaxLevel);
}

} // namespace experience

Experience::Experience(std::int64_t totalXp)
    : m_total(std::clamp<std::int64_t>(totalXp, 0, experience::TotalForLevel(experience::kMaxLevel)))
    , m_level(experience::LevelForTotal(m_total))
{
}

int Experience::Add(std::int64_t amount)
{
    if (amount <= 0) {
        return 0;
    }
    const std::int64_t cap = experience::TotalForLevel(experience::kMaxLevel);
    m_total = std::min(cap, m_total + std::min(amount, cap));
    const int before = m_level;
    m_level = experience::LevelForTotal(m_total);
    return m_level - before;
}

std::int64_t Experience::IntoLevel() const
{
    return m_total - experience::TotalForLevel(m_level);
}

std::int64_t Experience::LevelSize() const
{
    return experience::ToNextLevel(m_level);
}

float Experience::Progress() const
{
    const std::int64_t size = LevelSize();
    return size > 0 ? static_cast<float>(static_cast<double>(IntoLevel()) / static_cast<double>(size)) : 1.0f;
}

} // namespace mv
