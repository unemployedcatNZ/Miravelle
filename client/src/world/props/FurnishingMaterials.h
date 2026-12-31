#pragma once

// Colours the monastery and its furnishings share.

#include "world/props/BuildingParts.h"

namespace mv::furnishings {

inline glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
inline glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
inline const glm::vec3 kPaleStone{0.44f, 0.42f, 0.38f};
inline const glm::vec3 kWarmStone{0.40f, 0.35f, 0.29f};
inline const glm::vec3 kIron{0.12f, 0.12f, 0.13f};
inline const glm::vec3 kFrame{0.03f, 0.03f, 0.035f};

// Stained glass: deep colours that glow faintly, so the windows read from inside and out.
inline const glm::vec3 kGlass[] = {{0.55f, 0.08f, 0.06f}, {0.06f, 0.14f, 0.5f}, {0.5f, 0.36f, 0.05f}, {0.07f, 0.32f, 0.12f}, {0.3f, 0.08f, 0.38f}};

} // namespace mv::furnishings
