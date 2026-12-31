#pragma once

// The parts of the mainland, each built by its own file and put together in Mainland.cpp.

#include "world/props/BuildingParts.h"

#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/shared/world/TutorialTerrain.h"

namespace mv::miravelle {

// Palette: pale limestone, blue slate, gold and the royal blue of Vedrick's house.
inline glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }

inline glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
inline const glm::vec3 kLimestone{0.50f, 0.47f, 0.41f};
inline const glm::vec3 kRoof{0.07f, 0.12f, 0.30f};
inline const glm::vec3 kGold{0.55f, 0.40f, 0.10f};
inline const glm::vec3 kRoyalBlue{0.05f, 0.09f, 0.34f};
inline const glm::vec3 kWindow{2.4f, 1.6f, 0.7f};
inline float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }

// The Bank of Brightwater: a great hall of pale stone you can walk into, its front (facing -X, across the square)
// a pediment on the wall over tall doors, level with the street (no columns, so it's easy to walk in and out). Inside: a marble floor, the tellers' long counter,
// the vault door in the back wall, chandeliers and benches. Centred on `c`; kBankHalf is its half size (x, z).
inline const glm::vec2 kBankHalf{12.0f, 9.0f};

inline const glm::vec2 kBankAt{40.0f, 4.0f}; // from the middle of Brightwater's square

// Outside the walls: the Silverrun with its bridge and watermill, the farms and windmills in the patchwork of fields
// north and south of the city, orchards, and the boulders of the crags.
inline const glm::vec2 kWindmills[] = {{1104.0f, 262.0f}, {1196.0f, -186.0f}};

inline const glm::vec2 kMill{1366.0f, 76.0f};

// The Gilded Flagon: a great two-storey tavern, stone below and timber-framed above under a steep tiled roof, with
// dormers, two chimneys, lit windows all along, a porch over its double doors and a sign hanging from a bracket.
// Centred on `c`, its front facing south (-Z).
void Tavern(PropBuilder& b, glm::vec2 c, float g);

void Bank(PropBuilder& b, glm::vec2 c, float g);

// Kingsreach's graveyard: on the foot of the castle hill across the inner ring from the cathedral. A low stone wall,
// a lychgate facing the street, a gravel path up to a family tomb, rows of headstones, crosses, tomb chests and obelisks
// following the slope, yews in the corners.
void Graveyard(PropBuilder& b);

// Brightwater: the square and its market, the tavern, houses down the streets, the forge, the chapel and the fields.
void BuildVillage(PropBuilder& b);

// The city wall: a ring of high stone with a walk and battlements, round towers along it, and a gatehouse with its
// portcullis raised and the royal banners at each of the four gates.
void CityWall(PropBuilder& b);

// Kingsreach inside its walls: the great square about the stones, the avenues and ring streets lined with houses, and
// the city's wells, lamps, gardens, the armourer's forge and the pie stall.
void BuildCity(PropBuilder& b);

void BuildCountryside(PropBuilder& b);

} // namespace mv::miravelle
