#pragma once

#include <glm/glm.hpp>

// Miravelle, the mainland, where Joshua sends you once Velthymyr has burned. It shares one world with the island
// (one set of collision shapes, one server), far enough out to sea that neither can be seen from the other, and
// there's no way back across.
//
// Its heart is Kingsreach, King Vedrick's walled city: the castle on its hill in the middle, the old stones you arrive
// through in a great square at the hill's foot, streets running out to four gates in a ring of high walls, and the
// village of Brightwater, now a district of the city, in its eastern quarter.
namespace mv::mainland {

const glm::vec2 kCenter{1150.0f, 0.0f};
constexpr float kHalfSize = 350.0f;   // the square the mainland's terrain and map cover, about kCenter
constexpr float kLandRadius = 300.0f; // its coast, roughly
// Anything east of this is the mainland's (the island's terrain stops well short of it).
constexpr float kBorderX = 610.0f;

// Where you arrive: a ring of old standing stones in the middle of the city's great square, at the hill's foot.
const glm::vec2 kArrival{1150.0f, -72.0f};
constexpr float kSquareRadius = 21.0f;
// The castle hill, its flat top, and the castle on it (its gate in the south wall, facing down the path).
const glm::vec2 kCastleHill{1150.0f, 40.0f};
constexpr float kHillTop = 26.0f;       // height of the flat top
constexpr float kPlateauRadius = 40.0f; // flat out to here
constexpr float kHillRadius = 100.0f;   // the slopes reach out to here
constexpr float kCastleHalfSize = 24.0f;
// The path's bends, from the stone circle up to the castle gate.
inline constexpr glm::vec2 kPath[] = {{1150.0f, -58.0f}, {1158.0f, -48.0f}, {1168.0f, -32.0f}, {1165.0f, -14.0f}, {1155.0f, 2.0f}, {1150.0f, 15.0f}};

// Kingsreach: its walls in a ring about the castle hill, a gate at each end of the four avenues, two ring streets.
const glm::vec2 kCity = kCastleHill;
constexpr float kWallRadius = 190.0f;
constexpr float kCityLevel = 4.5f; // its ground, levelled
constexpr float kInnerRing = 112.0f, kOuterRing = 152.0f;
// The gates: south, west (+X), north and east (-X, past Brightwater).
inline constexpr glm::vec2 kGates[] = {{1150.0f, -150.0f}, {1340.0f, 40.0f}, {1150.0f, 230.0f}, {977.7f, -40.0f}};
// The avenues, each from the inner ring (or Brightwater's east street) out through its gate and a little beyond.
inline constexpr glm::vec2 kAvenues[][2] = {{{1150.0f, -72.0f}, {1150.0f, -178.0f}}, {{1262.0f, 40.0f}, {1368.0f, 40.0f}},
                                            {{1150.0f, 152.0f}, {1150.0f, 258.0f}}, {{992.0f, -40.0f}, {950.0f, -40.0f}}};
// Distance (m) to the middle of the nearest city street (avenues and rings), or to the edge of the great square.
float StreetDistance(float x, float z);

// The village of Brightwater, east of the castle hill (east is -X), on levelled ground: a market square with the
// Gilded Flagon, a great tavern, on its north side, streets running south and east, and a road from the castle path.
const glm::vec2 kVillage{1060.0f, -40.0f};
constexpr float kVillageRadius = 62.0f; // houses and fields reach out to about here
constexpr float kVillageLevel = 5.0f;   // the height of its levelled ground
inline constexpr glm::vec2 kVillageRoad[] = {{1133.0f, -70.0f}, {1112.0f, -64.0f}, {1090.0f, -57.0f}, {1076.0f, -51.0f}, {1066.0f, -45.0f}};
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
