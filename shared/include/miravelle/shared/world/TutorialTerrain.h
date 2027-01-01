#pragma once

#include <glm/glm.hpp>

// Shape and colour of the land in the tutorial area: Velthymyr, a round island ringed by beaches
// and a few rocky bluffs, with the castle on levelled ground at its north-eastern edge and an abandoned village
// further inland.
namespace mv::tutorial {

constexpr float kSeaLevel = -3.2f;                 // just below the lowest of the land
constexpr float kWadeFloor = kSeaLevel - 0.75f;    // you can wade in until the bottom is this low, and no further
constexpr float kDrownHeight = kSeaLevel - 1.4f;   // below this (having jumped off a bluff) the sea takes you
// Raise this whenever the shape of the ground changes: a client and server with different ground refuse each other.
constexpr unsigned kTerrainVersion = 5;
constexpr float kWorldHalfSize = 420.0f; // the island's square (its terrain and map)
// The whole world the collision shapes cover: the island, and the mainland far out to the east (MainlandTerrain.h).
const glm::vec2 kWorldMin{-420.0f, -1260.0f};
const glm::vec2 kWorldMax{2000.0f, 420.0f};

// The island of Velthymyr: a circle of land, centred inland so the castle sits on the coast.
const glm::vec2 kIslandCenter{-75.0f, -70.0f};
constexpr float kIslandRadius = 158.0f;

// The east woods: land reaching out past the village (east, -X), joined to the island by a wooded neck. A path
// runs on from the end of the village's main lane, through the forest, to the Wizard's Tower in a clearing.
const glm::vec2 kEastWoodsCenter{-300.0f, -45.0f};
constexpr float kEastWoodsRadius = 88.0f;
const glm::vec2 kWizardTower{-340.0f, -52.0f};
constexpr float kWizardTowerClearing = 18.0f; // open ground around it, out to here
inline constexpr glm::vec2 kForestPath[] = {{-215.0f, -18.0f}, {-238.0f, -23.0f}, {-262.0f, -35.0f}, {-288.0f, -44.0f}, {-312.0f, -50.0f}, {-328.0f, -52.0f}};
// A little way into the woods the path forks: left (north) a branch leads down to a lake in a hollow, and a jetty
// running out into it where the fisherman keeps his lines.
const glm::vec2 kLakeCenter{-278.0f, 0.0f};
constexpr float kLakeRadius = 17.0f;
inline constexpr glm::vec2 kLakePath[] = {{-246.0f, -27.0f}, {-252.0f, -20.0f}, {-258.0f, -15.0f}, {-262.5f, -12.5f}};
const glm::vec2 kJettyStart{-263.6f, -11.8f}; // on the shore
const glm::vec2 kJettyEnd{-272.6f, -4.4f};    // out over the water
float LakeWaterLevel();
// The fisherman's hut on the bank, and its campfire between the hut and the water.
glm::vec2 FishermansHut();
glm::vec2 FishermansFire();

// South of the tower a long path runs on through the woods, over a narrow neck of land, out onto a headland above
// the sea, where the Heroes' Guild stands abandoned: its hall faces north, back up the path, across a courtyard.
const glm::vec2 kGuildLandCenter{-348.0f, -156.0f};
constexpr float kGuildLandRadius = 44.0f;
const glm::vec2 kHeroesGuild{-350.0f, -163.0f}; // the middle of the great hall
constexpr float kGuildGrounds = 30.0f;           // the levelled ground about it, out to here
inline constexpr glm::vec2 kGuildPath[] = {{-338.0f, -69.0f}, {-331.0f, -83.0f}, {-337.0f, -97.0f}, {-347.0f, -109.0f},
                                           {-352.0f, -121.0f}, {-350.0f, -133.0f}, {-350.0f, -140.0f}};
float GuildLevel(); // the height of its levelled ground
// Distance (m) to the path from the tower to the guild.
float GuildPathDistance(float x, float z);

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
constexpr float kHillPlateauRadius = 22.5f; // flat out to here
constexpr float kHillRadius = 40.0f;        // the slopes reach out to here
// The path's bends, from just behind the pen to the monastery gate.
inline constexpr glm::vec2 kHillPath[] = {{-121.0f, 14.5f}, {-125.0f, 24.0f}, {-127.5f, 35.0f}, {-124.0f, 45.0f}, {-118.5f, 50.5f}};

// The old mine, south of the village: a tunnel cut into the north face of a rocky ridge, running south (-Z) from
// its mouth into a chamber. Inside, the ground is level at MineFloorHeight().
const glm::vec2 kMineMouth{-110.0f, -150.0f};
constexpr float kMineRidgeHeight = 14.0f;    // above the land around it
constexpr float kMineTunnelHalfWidth = 2.6f; // inside the walls
constexpr float kMineTunnelLength = 24.0f;   // from the mouth to the chamber
constexpr float kMineChamberDepth = 31.0f;   // the chamber's centre, this far in from the mouth
constexpr float kMineChamberRadius = 7.5f;   // inside its walls
float MineFloorHeight();
// Into the mine's local frame: x across (east +), y how far in from the mouth (south +).
inline glm::vec2 MineLocal(float x, float z) { return {x - kMineMouth.x, kMineMouth.y - z}; }
inline glm::vec2 MineWorld(float across, float in) { return {kMineMouth.x + across, kMineMouth.y - in}; }

struct Crater {
    float x, z, radius;
};
extern const Crater kCraters[8];

float TerrainHeight(float x, float z);
// How the land comes down to the sea, on both the island and the mainland. `coast` is the distance (m) to the edge of
// the land proper, negative beyond it: past that edge a grassy bank runs down to a beach about 12 m wide, then shallows,
// then deep water. Here and there, and wherever the land is high, it's a rocky bluff instead. `land` is the land's own height.
// `bluffs`: how far it may break off in bluffs rather than run down in a beach, 0 to 1.
float ShoreHeight(float land, float coast, float x, float z, float bluffs = 1.0f);
// The ground's colour near the shore: sand on the beach, darker where it's wet, stones below the bluffs.
glm::vec3 ShoreColor(const glm::vec3& land, float coast, const glm::vec3& position, float slope);
glm::vec4 TerrainColor(const glm::vec3& position, const glm::vec3& normal);

// Distance (m) to the cliff edge; negative beyond it (over the sea).
float CliffDistance(float x, float z);
// The same for the island as it was before the east woods were added: the scenery laid out then is placed by it,
// so it stays exactly where it was.
float IslandCliffDistance(float x, float z);
// The island with the east woods, before the guild's headland was added (for the same reason).
float EastWoodsCliffDistance(float x, float z);
// Distance (m) to the path through the east woods (and its branch to the lake).
float ForestPathDistance(float x, float z);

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
