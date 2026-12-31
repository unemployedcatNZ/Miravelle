#pragma once

// The parts of Velthymyr, each built by its own file and put together in TutorialCastle.cpp.

#include "world/props/PropBuilder.h"

#include "miravelle/shared/world/TutorialTerrain.h"

namespace mv::island {

inline float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }

// Places that must stay clear of trees, bushes and grass (buildings, the square, fields).
struct Clearing {
    glm::vec2 center;
    float radius;
};

void BuildTerrainAndSea(PropBuilder& b, std::vector<glm::vec3>& seaRocks);
void BuildCurtainWalls(PropBuilder& b);
void BuildGatehouse(PropBuilder& b);
void BuildKeep(PropBuilder& b);
void BuildCourtyard(PropBuilder& b);
void BuildBattlefield(PropBuilder& b);

// A small grove of trees the player can fell, at the edge of the village nearest the castle.
// The spots are kept clear of the ordinary (scenery) trees.
std::vector<glm::vec4> PlanGrove(std::vector<Clearing>& clearings);

void BuildVillage(PropBuilder& b, std::vector<Clearing>& clearings);
void BuildNature(PropBuilder& b, const std::vector<Clearing>& clearings);

// Built after everything else, so the rest of the island comes out exactly as it was.
void BuildEastWoods(PropBuilder& b);

void BuildHeroesGuild(PropBuilder& b);

// Everything along the way up, built after the rest so the island's other scenery stays as it was.
void BuildHill(PropBuilder& b);

SceneLighting MakeLighting();

// How high the burnt and broken buildings still stand.
float RuinTop(float x, float z);

bool RuinColor(glm::vec4& color, const glm::vec3& at, bool ground);
SceneLighting MakeBurnedLighting();

// What the fire left, on top of the burnt island: fires still going, rubble, smoke, and blood where people fell.
void BuildDevastation(PropBuilder& b, const std::vector<PropBuilder::TreeSpec>& trees, std::vector<glm::vec3>& smoke);

} // namespace mv::island
