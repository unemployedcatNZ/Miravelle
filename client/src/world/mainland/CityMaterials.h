#pragma once

// Colours and small helpers Kingsreach's buildings share.

#include "world/props/BuildingParts.h"

namespace mv::city {

inline glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
inline glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
inline const glm::vec3 kLimestone{0.50f, 0.47f, 0.41f};
inline const glm::vec3 kSlate{0.07f, 0.12f, 0.30f};
inline const glm::vec3 kGold{0.55f, 0.40f, 0.10f};
inline const glm::vec3 kWindow{2.4f, 1.6f, 0.7f};
inline const glm::vec3 kLamp{2.6f, 1.5f, 0.5f};
inline const glm::vec3 kWater{0.04f, 0.10f, 0.12f};

} // namespace mv::city
