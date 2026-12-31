#pragma once

// Colours and small helpers the props share.

#include "world/props/BuildingParts.h"

#include <cmath>

namespace mv::props {

inline const glm::vec3 kSoot{0.055f, 0.05f, 0.045f};
inline const glm::vec3 kCharredWood{0.05f, 0.042f, 0.036f};
inline const glm::vec3 kCanvas{0.42f, 0.37f, 0.27f};
inline const glm::vec3 kSlate{0.11f, 0.11f, 0.13f};
inline const glm::vec3 kIron{0.12f, 0.12f, 0.13f};
inline const glm::vec3 kThatch{0.30f, 0.23f, 0.11f};
inline glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
inline glm::vec3 Apply(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }

// Yaw that turns local +X to point along `dir` (XZ), matching mv::Transform.
inline float YawAlong(glm::vec2 dir) { return std::atan2(-dir.y, dir.x); }

} // namespace mv::props
