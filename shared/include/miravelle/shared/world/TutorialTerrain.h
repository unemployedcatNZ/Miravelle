#pragma once

#include <glm/glm.hpp>

// Shape and colour of the land in the tutorial area: Velthymyr, a round island ringed by sea
// cliffs, with the castle on levelled ground at its north-eastern edge and an abandoned village
// further inland.
namespace mv::tutorial {

constexpr float kSeaLevel = -52.0f;
constexpr float kWorldHalfSize = 420.0f;

// The island of Velthymyr: a circle of land, centred inland so the castle sits on the coast.
const glm::vec2 kIslandCenter{-75.0f, -70.0f};
constexpr float kIslandRadius = 158.0f;

// The abandoned village.
const glm::vec2 kVillageCenter{-118.0f, -42.0f};
constexpr float kVillageRadius = 48.0f;
// A grove of trees for felling, on the castle side of the village.
const glm::vec2 kGroveCenter{-80.0f, -48.0f};
// Chum's pig pen, just north of the village. Its gate faces south, toward the houses.
const glm::vec2 kPigPenCenter{-121.0f, 9.0f};
const glm::vec2 kPigPenHalfSize{6.0f, 4.5f};
// Behind the pen a path climbs a steep hill to the monastery on its flat top.
const glm::vec2 kHillCenter{-100.0f, 50.0f};
constexpr float kHillTop = 14.0f;          // height of the flat top
constexpr float kHillPlateauRadius = 19.0f; // flat out to here
constexpr float kHillRadius = 40.0f;        // the slopes reach out to here
// The path's bends, from just behind the pen to the monastery gate.
inline constexpr glm::vec2 kHillPath[] = {{-121.0f, 14.5f}, {-125.0f, 24.0f}, {-127.5f, 35.0f}, {-124.0f, 45.0f}, {-118.5f, 50.5f}};

struct Crater {
    float x, z, radius;
};
extern const Crater kCraters[8];

float TerrainHeight(float x, float z);
glm::vec4 TerrainColor(const glm::vec3& position, const glm::vec3& normal);

// Distance (m) to the cliff edge; negative beyond it (over the sea).
float CliffDistance(float x, float z);

// X position of the main road (it runs north-south up to the castle gate).
float RoadCenterX(float z);

// Distance (m) to the nearest road or path (main road and the village lanes).
float RoadDistance(float x, float z);

bool InCourtyard(float x, float z);

// Where new characters start: on the main road south of the castle gate, facing north.
glm::vec3 SpawnPoint();

// Value noise in 0..1, for placing things naturally.
float Fbm(float x, float z, int octaves);

} // namespace mv::tutorial
