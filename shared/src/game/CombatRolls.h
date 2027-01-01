#pragma once

// Chance in a fight, for the combat files to share.

#include <glm/glm.hpp>

#include <algorithm>
#include <random>

namespace mv::game {

inline int Roll(glm::ivec2 range, std::mt19937& random)
{
    return std::uniform_int_distribution<int>(range.x, std::max(range.x, range.y))(random);
}

} // namespace mv::game
