#include "world/DayNight.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <chrono>
#include <cmath>

namespace mv::daynight {

float TimeOfDay()
{
    const double seconds = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    return static_cast<float>(std::fmod(seconds, kDaySeconds) / kDaySeconds);
}

SceneLighting Apply(const SceneLighting& day, float t)
{
    SceneLighting l = day;
    const float a = glm::two_pi<float>() * t;
    // East is -x in this world: the sun rises there, is highest at noon, and sets in the west.
    const glm::vec3 sun = glm::normalize(glm::vec3(-std::sin(a), -std::cos(a) * 0.9f, -0.3f));
    const float elevation = sun.y;
    const float daylight = glm::smoothstep(-0.1f, 0.3f, elevation);
    const float dusk = std::exp(-(elevation / 0.16f) * (elevation / 0.16f)) * glm::smoothstep(-0.3f, 0.0f, elevation);
    const float night = 1.0f - daylight;

    // Shadows come from the sun by day and the moon by night; kept off the horizon so they don't stretch forever.
    glm::vec3 light = elevation > 0.0f ? sun : -sun;
    light.y = std::max(light.y, 0.18f);
    l.sunDirection = glm::normalize(light);
    const glm::vec3 sunset(1.45f, 0.6f, 0.28f);
    const glm::vec3 moon(0.26f, 0.33f, 0.52f);
    l.sunColor = elevation > 0.0f ? glm::mix(day.sunColor, sunset, dusk) * glm::smoothstep(0.0f, 0.1f, elevation)
                                  : moon * glm::smoothstep(0.0f, 0.15f, -elevation);

    l.skyAmbient = glm::mix(glm::vec3(0.07f, 0.09f, 0.17f), day.skyAmbient, daylight) + glm::vec3(0.12f, 0.05f, 0.02f) * dusk;
    l.groundAmbient = glm::mix(glm::vec3(0.025f, 0.025f, 0.04f), day.groundAmbient, daylight);
    l.skyZenith = glm::mix(glm::mix(glm::vec3(0.012f, 0.02f, 0.06f), day.skyZenith, daylight), glm::vec3(0.24f, 0.2f, 0.42f), dusk * 0.5f);
    l.skyHorizon = glm::mix(glm::mix(glm::vec3(0.05f, 0.065f, 0.12f), day.skyHorizon, daylight), glm::vec3(0.95f, 0.5f, 0.3f), dusk * 0.75f);
    l.exposure = day.exposure * (1.0f + 0.3f * night); // eyes adjust to the dark a little
    return l;
}

} // namespace mv::daynight
