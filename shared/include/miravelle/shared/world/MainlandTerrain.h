#pragma once

#include <glm/glm.hpp>

// Miravelle, the mainland, where Joshua sends you once Velthymyr has burned. It shares one world with the island
// (one set of collision shapes, one server), far enough out to sea that neither can be seen from the other, and
// there's no way back across.
//
// You wake in a meadow on its southern side; a path winds north up a hill to King Vedrick's castle on the top.
namespace mv::mainland {

const glm::vec2 kCenter{1150.0f, 0.0f};
constexpr float kHalfSize = 350.0f;   // the square the mainland's terrain and map cover, about kCenter
constexpr float kLandRadius = 225.0f; // its coast, roughly
// Anything east of this is the mainland's (the island's terrain stops well short of it).
constexpr float kBorderX = 610.0f;

// Where you wake: a ring of old standing stones in the meadow.
const glm::vec2 kArrival{1150.0f, -150.0f};
// The castle hill, its flat top, and the castle on it (its gate in the south wall, facing down the path).
const glm::vec2 kCastleHill{1150.0f, 40.0f};
constexpr float kHillTop = 26.0f;       // height of the flat top
constexpr float kPlateauRadius = 40.0f; // flat out to here
constexpr float kHillRadius = 115.0f;   // the slopes reach out to here
constexpr float kCastleHalfSize = 24.0f;
// The path's bends, from the stone circle up to the castle gate.
inline constexpr glm::vec2 kPath[] = {{1150.0f, -142.0f}, {1139.0f, -120.0f}, {1133.0f, -94.0f}, {1145.0f, -70.0f}, {1164.0f, -52.0f},
                                      {1170.0f, -31.0f}, {1162.0f, -11.0f}, {1153.0f, 4.0f}, {1150.0f, 15.0f}};

// The village of Brightwater, east of the castle hill (east is -X), on levelled ground: a market square with the
// Gilded Flagon, a great tavern, on its north side, streets running south and east, and a road from the castle path.
const glm::vec2 kVillage{1060.0f, -40.0f};
constexpr float kVillageRadius = 62.0f; // houses and fields reach out to about here
constexpr float kVillageLevel = 5.0f;   // the height of its levelled ground
inline constexpr glm::vec2 kVillageRoad[] = {{1133.0f, -94.0f}, {1112.0f, -80.0f}, {1090.0f, -64.0f}, {1076.0f, -52.0f}, {1066.0f, -45.0f}};
// Its streets, in the village's own frame (offsets from kVillage): south, and east (-X).
inline constexpr glm::vec2 kVillageStreets[][2] = {{{0.0f, -12.0f}, {0.0f, -66.0f}}, {{-12.0f, 0.0f}, {-68.0f, 0.0f}}};
// Distance (m) to the road to the village, its streets, or the square.
float VillageRoadDistance(float x, float z);

inline bool Contains(float x, float /*z*/) { return x > kBorderX; }
float Height(float x, float z);
glm::vec4 Color(const glm::vec3& position, const glm::vec3& normal);
// Distance (m) to the path.
float PathDistance(float x, float z);
// Distance (m) to the coast; negative out at sea.
float CoastDistance(float x, float z);

} // namespace mv::mainland
