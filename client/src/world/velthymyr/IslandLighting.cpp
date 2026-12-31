#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

// The light over the island, before and after it burned.
namespace mv::island {

using namespace tutorial;

SceneLighting MakeLighting()
{
    // Late evening after the battle: a low, smoky sun in the west, painted warm, with cool violet in the shadows
    // and a deep blue sky overhead.
    SceneLighting l;
    l.sunDirection = glm::normalize(glm::vec3(-0.85f, 0.22f, 0.25f));
    l.sunColor = glm::vec3(1.5f, 0.76f, 0.38f);
    l.skyAmbient = glm::vec3(0.25f, 0.24f, 0.40f);
    l.groundAmbient = glm::vec3(0.13f, 0.08f, 0.05f);
    l.skyZenith = glm::vec3(0.07f, 0.09f, 0.21f);
    l.skyHorizon = glm::vec3(0.52f, 0.30f, 0.19f);
    l.fogDensity = 0.0042f;
    l.ocean = true;
    l.seaLevel = kSeaLevel;
    l.seaColor = glm::vec3(0.02f, 0.085f, 0.15f);
    l.coastMin = glm::vec2(-kWorldHalfSize);
    l.coastMax = glm::vec2(kWorldHalfSize);
    l.exposure = 1.0f;
    l.grade.saturation = 1.2f;
    l.shadowCenter = glm::vec3(0.0f);
    l.shadowExtent = 70.0f;
    return l;
}

SceneLighting MakeBurnedLighting()
{
    // The same low sun, through a pall of smoke: everything red, dim and close.
    SceneLighting l = MakeLighting();
    l.sunColor = glm::vec3(0.95f, 0.34f, 0.13f);
    l.skyAmbient = glm::vec3(0.17f, 0.11f, 0.11f);
    l.groundAmbient = glm::vec3(0.14f, 0.05f, 0.025f);
    l.skyZenith = glm::vec3(0.045f, 0.028f, 0.03f);
    l.skyHorizon = glm::vec3(0.34f, 0.12f, 0.055f);
    l.fogDensity = 0.0085f;
    l.grade.saturation = 1.05f;
    l.grade.vignette = 0.4f;
    return l;
}

} // namespace mv::island
