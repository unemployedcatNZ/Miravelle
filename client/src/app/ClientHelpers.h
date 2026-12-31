#pragma once

// Small things several parts of the client use.

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv {

// Shortest signed angle from a to b (radians).
inline float AngleDelta(float a, float b)
{
    float d = std::fmod(b - a + glm::pi<float>(), glm::two_pi<float>());
    if (d < 0.0f) d += glm::two_pi<float>();
    return d - glm::pi<float>();
}

inline const glm::vec4 kWarningColor{0.95f, 0.5f, 0.45f, 1.0f};
inline const glm::vec4 kRewardColor{0.886f, 0.714f, 0.361f, 1.0f};
inline constexpr float kFloaterSeconds = 1.3f;
inline constexpr float kRemoteLabelDistance = 60.0f;

} // namespace mv
