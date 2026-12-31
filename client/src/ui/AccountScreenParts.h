#pragma once

// Small helpers the account screens share.

#include "ui/Theme.h"

namespace mv {

inline bool Inside(glm::vec2 p, const glm::vec4& r) { return p.x >= r.x && p.y >= r.y && p.x < r.z && p.y < r.w; }

} // namespace mv
