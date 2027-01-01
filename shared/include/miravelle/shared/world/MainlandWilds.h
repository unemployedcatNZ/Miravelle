#pragma once

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/glm.hpp>

// The wild country: everything that lies between the mainland's old headlands and makes one broad land of them. Each
// stretch is a country of its own, two lakes lie in the middle of it, and roads run through it from place to place, so
// that nowhere is a dead end. It only ever adds to the headlands: what stood on them stands where it did.
//
// Going round from the north-east: the Dawn Downs, the Emberwood, the Redstone Reach, the Toadstool Ring, the Steaming
// Steps, the Stormcrown, Silvermere, and the Lavender Vale.
namespace mv::mainland {

// --- Water ------------------------------------------------------------------------------------------------------------

// A lake, its surface level with the sea: an ellipse out to where the land round it starts to fall away.
struct Lake {
    glm::vec2 center;
    glm::vec2 radii;
};
// Silvermere, which the Silverrun runs down to, west (+X) of the Whisperwood.
constexpr Lake kSilvermere{{1432.0f, -345.0f}, {118.0f, 102.0f}};
// An islet in the middle of it, with one old willow.
constexpr glm::vec2 kSilvermereIslet{1452.0f, -322.0f};
// The Dawnmere, round the landward side of Dawnwatch Abbey: the Pilgrims' Road crosses it on the causeway.
constexpr Lake kDawnmere{{800.0f, -135.0f}, {70.0f, 104.0f}};

// --- The countries ----------------------------------------------------------------------------------------------------

// The Dawn Downs: smooth chalk hills above the east coast, a great sun cut into the highest of them, facing the road.
constexpr glm::vec2 kDownTop{762.0f, 62.0f};
constexpr float kDownHeight = 21.0f; // above the land round it
constexpr float kDownRadius = 92.0f;
constexpr glm::vec2 kChalkSun{774.0f, 16.0f}; // its middle, on the slope
constexpr float kChalkSunRadius = 15.0f;
// The Emberwood: a forest where it's always autumn, between the Downs and the Gloamhollow.
constexpr glm::vec2 kEmberwood{815.0f, -430.0f};
constexpr float kEmberwoodRadius = 170.0f;
// The Redstone Reach: dry red mesas and standing stones of rock, south of the Gloamhollow.
constexpr glm::vec2 kRedstone{1005.0f, -880.0f};
constexpr float kRedstoneRadius = 200.0f;
// The Toadstool Ring: toadstools as big as houses, in a dell between the Dreadwood and the Players' Road.
constexpr glm::vec2 kToadstools{1632.0f, -790.0f};
constexpr float kToadstoolRadius = 42.0f;
// The Steaming Steps: a pale hill of hot springs, pool above pool, in the south-west.
constexpr glm::vec2 kSprings{1832.0f, -940.0f};
constexpr float kSpringsRadius = 95.0f;
constexpr float kSpringsHeight = 17.0f;
struct Pool {
    glm::vec2 center;
    float radius;
};
inline constexpr Pool kPools[] = {{{1830.0f, -938.0f}, 8.5f}, {{1810.0f, -928.0f}, 6.0f}, {{1842.0f, -915.0f}, 6.5f}, {{1852.0f, -950.0f}, 5.5f},
    {{1815.0f, -957.0f}, 6.5f}, {{1789.0f, -935.0f}, 7.5f}, {{1813.0f, -899.0f}, 7.0f}, {{1868.0f, -922.0f}, 6.0f}, {{1793.0f, -968.0f}, 5.5f},
    {{1772.0f, -916.0f}, 8.0f}, {{1836.0f, -981.0f}, 7.0f}, {{1779.0f, -955.0f}, 5.0f}};
// The height of a pool's water.
float PoolLevel(const Pool& pool);
// The Stormcrown: snow-capped mountains between Castle Vesperrath and the Lastsong Theatre.
struct Peak {
    glm::vec2 center;
    float height;
    float radius;
};
inline constexpr Peak kPeaks[] = {{{1690.0f, -508.0f}, 74.0f, 96.0f}, {{1812.0f, -490.0f}, 92.0f, 108.0f}, {{1882.0f, -566.0f}, 48.0f, 70.0f},
    {{1612.0f, -472.0f}, 36.0f, 62.0f}, {{1882.0f, -410.0f}, 44.0f, 68.0f}};
// A ledge in the saddle between the two highest, where the Stormcrown Stair comes out.
constexpr glm::vec2 kLookout{1750.0f, -505.0f};
constexpr float kLookoutLevel = 46.0f;
// The Lavender Vale: rows of lavender and sunflowers over low ground north of the Western Road.
constexpr glm::vec2 kLavender{1560.0f, 222.0f};
constexpr glm::vec2 kLavenderHalf{170.0f, 78.0f};
constexpr glm::vec2 kLavenderFarm{1594.0f, 200.0f}; // its farmstead's yard
constexpr float kLavenderYard = 19.0f;
// The Giant's Organ: pipes of black basalt along the west coast, above Castle Vesperrath.
constexpr glm::vec2 kOrgan{1908.0f, -150.0f};

enum class Wild { Downs, Emberwood, Redstone, Springs, Stormcrown, Lavender, Silvermere };
// How far into a country a point is, 0 to 1. Always 0 on the old headlands.
float WildAt(Wild wild, float x, float z);

// What grows in the Lavender Vale: 0 nothing (a path, or not in a field), 1 lavender, 2 sunflowers, 3 left to grass.
// `local`: where in the field (along its rows, across them).
int ValeFieldAt(float x, float z, glm::vec2* local = nullptr);
// The fields are long strips this size, grass between them, on a grid turned a little; `ValePoint` is where (along the
// strips, across them) lies. Their rows are `kValeRow` apart, the first `kValeFirstRow` in from a strip's edge.
constexpr float kValeLong = 46.0f, kValeWide = 24.0f, kValeTurn = -0.16f;
constexpr float kValeRow = 1.8f, kValeFirstRow = 0.45f;
glm::vec2 ValePoint(float along, float across);

// --- Roads ------------------------------------------------------------------------------------------------------------

// The Lakeside Road: from the Western Road past Silvermere to the Players' Road.
inline constexpr glm::vec2 kLakesideRoad[] = {{1440.0f, 46.0f}, {1452.0f, 4.0f}, {1438.0f, -58.0f}, {1456.0f, -120.0f}, {1496.0f, -180.0f}, {1552.0f, -232.0f},
    {1580.0f, -300.0f}, {1570.0f, -366.0f}, {1560.0f, -424.0f}, {1532.0f, -486.0f}, {1506.0f, -548.0f}, {1500.0f, -616.0f}, {1482.0f, -686.0f}};
// The Ember Way: from the Pilgrims' Road through the Emberwood and the Redstone Reach to the east end of Dreadmere.
inline constexpr glm::vec2 kEmberWay[] = {{876.0f, -102.0f}, {886.0f, -160.0f}, {876.0f, -232.0f}, {850.0f, -296.0f}, {858.0f, -366.0f}, {826.0f, -432.0f},
    {842.0f, -502.0f}, {826.0f, -570.0f}, {852.0f, -640.0f}, {886.0f, -700.0f}, {930.0f, -752.0f}, {958.0f, -816.0f}, {1006.0f, -866.0f}, {1066.0f, -884.0f},
    {1120.0f, -922.0f}, {1180.0f, -938.0f}, {1240.0f, -962.0f}, {1310.0f, -956.0f}, {1386.0f, -965.0f}};
// The Steam Road: from the Players' Road past the Toadstool Ring and the Steaming Steps to the west end of Dreadmere.
inline constexpr glm::vec2 kSteamRoad[] = {{1688.0f, -684.0f}, {1690.0f, -740.0f}, {1722.0f, -792.0f}, {1748.0f, -850.0f}, {1736.0f, -908.0f}, {1694.0f, -950.0f},
    {1630.0f, -972.0f}, {1560.0f, -958.0f}, {1494.0f, -965.0f}};
// The Vale Road: from the North Gate round above the Silverrun's spring and through the Lavender Vale to Greymarsh.
inline constexpr glm::vec2 kValeRoad[] = {{1150.0f, 258.0f}, {1154.0f, 294.0f}, {1206.0f, 302.0f}, {1268.0f, 292.0f}, {1326.0f, 270.0f}, {1384.0f, 216.0f},
    {1446.0f, 200.0f}, {1510.0f, 214.0f}, {1572.0f, 180.0f}, {1640.0f, 192.0f}, {1716.0f, 160.0f}, {1786.0f, 122.0f}};
// The Downs Path: from the Pilgrims' Road up to the top of the highest down.
inline constexpr glm::vec2 kDownsPath[] = {{876.0f, -102.0f}, {876.0f, -66.0f}, {856.0f, -20.0f}, {832.0f, 22.0f}, {806.0f, 52.0f}, {762.0f, 62.0f}};
// The Stormcrown Stair: from the Players' Road up to the lookout.
inline constexpr glm::vec2 kStormcrownStair[] = {{1602.0f, -676.0f}, {1598.0f, -638.0f}, {1636.0f, -612.0f}, {1688.0f, -612.0f}, {1738.0f, -598.0f}, {1772.0f, -572.0f},
    {1752.0f, -542.0f}, {1750.0f, -512.0f}};
// Distance (m) to the middle of the nearest of these roads.
float WildRoadDistance(float x, float z);

// --- Shaping the land (used by MainlandTerrain.cpp) ---------------------------------------------------------------------

// Distance (m) to the coast of the whole broad land, its lakes' shores included; negative out on the water.
float WildsCoast(float x, float z);
// 1 on and about the lakes, falling to 0 away from them: their banks are gentle all the way round.
float WildsLakeside(float x, float z);
// The land's height `h`, and its colour `c`, with the wild country's own laid over them.
float WildsHeight(float h, float x, float z);
glm::vec3 WildsColor(glm::vec3 c, const glm::vec3& position, float slope);
// The rock that shows where the ground is steep: `rock` elsewhere, red in the Redstone Reach, and so on.
glm::vec3 WildsRock(const glm::vec3& rock, const glm::vec3& position);

} // namespace mv::mainland
