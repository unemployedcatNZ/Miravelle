#pragma once

#include <glm/glm.hpp>

#include <cmath>

// Miravelle, the mainland, where Joshua sends you once Velthymyr has burned. It shares one world with the island
// (one set of collision shapes, one server), far enough out to sea that neither can be seen from the other, and
// there's no way back across.
//
// Its heart is Kingsreach, King Vedrick's walled city: the castle on its hill in the middle, the old stones you arrive
// through in a great square at the hill's foot, streets running out to four gates in a ring of high walls, and the
// village of Brightwater, now a district of the city, in its eastern quarter. The places outside it stand on headlands of
// their own, and the wild country between (MainlandWilds.h) joins them all into one land.
namespace mv::mainland {

const glm::vec2 kCenter{1150.0f, 0.0f};
constexpr float kHalfSize = 350.0f;   // the square of the mainland's first terrain, about kCenter
constexpr float kLandRadius = 300.0f; // how far that first land ran, roughly
// The square the map covers: the whole mainland and its shallows.
const glm::vec2 kMapCenter{1190.0f, -440.0f};
constexpr float kMapHalfSize = 860.0f;
// Anything east of this is the mainland's (the island's terrain stops well short of it).
constexpr float kBorderX = 540.0f;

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
inline constexpr glm::vec2 kAvenues[][2] = {{{1150.0f, -72.0f}, {1150.0f, -178.0f}}, {{1262.0f, 40.0f}, {1404.0f, 40.0f}},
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

// Plazas where the avenues cross the outer ring (south, west and north), cobbled, each with a fountain in the middle.
inline constexpr glm::vec2 kPlazas[] = {{1150.0f, -112.0f}, {1302.0f, 40.0f}, {1150.0f, 192.0f}};
constexpr float kPlazaRadius = 11.0f;

// The King's Garden: a park between the ring streets in the north-east of the city, with a pond.
const glm::vec2 kPark{1022.5f, 74.0f};
constexpr float kParkRadius = 17.0f;
const glm::vec2 kPond{1018.0f, 78.0f};
constexpr float kPondRadius = 7.5f;
constexpr float kPondLevel = 4.05f; // its surface

// Kingsreach Cathedral, between the ring streets in the north of the city, its length along the ring.
const glm::vec2 kCathedral{1109.8f, 163.6f}; // kCity + 130 m at 108 degrees
constexpr float kCathedralAngle = 1.885f;    // radians about kCity

// Kingsreach Graveyard, on the foot of the castle hill across the inner ring from the cathedral, facing it: a walled
// yard 34 m along the ring by 18 m up the hill.
const glm::vec2 kGraveyard = kCity + glm::vec2(std::cos(kCathedralAngle), std::sin(kCathedralAngle)) * 98.0f;

// The Silverrun: a river in the meadows west of the walls (+X), from a spring pool in the north to the
// sea in the south. The West Avenue crosses it on a stone bridge.
inline constexpr glm::vec2 kRiver[] = {{1372.0f, 150.0f}, {1380.0f, 110.0f}, {1374.0f, 70.0f}, {1384.0f, 40.0f}, {1378.0f, 0.0f},
    {1388.0f, -45.0f}, {1380.0f, -95.0f}, {1372.0f, -145.0f}, {1368.0f, -200.0f}, {1362.0f, -240.0f}};
constexpr float kRiverHalfWidth = 5.0f;
// Its mouth: on from there, across the beach and into the sea.
inline constexpr glm::vec2 kRiverMouth[] = {{1368.0f, -200.0f}, {1353.5f, -297.0f}};
constexpr float kRiverLevel = 3.0f; // its surface: knee deep, you can wade it
// Distance (m) to the middle of the river.
float RiverDistance(float x, float z);

// The crags: rocky hills out past the east gate, beyond Brightwater.
const glm::vec2 kCrags{905.0f, 55.0f};
constexpr float kCragsRadius = 70.0f;
// The rogues' camp: a hollow in the crags due east of the castle, walled in by rock on every side but the south, where
// a rough track climbs to it from the end of the East Avenue.
const glm::vec2 kRogueCamp{902.0f, 36.0f};
constexpr float kRogueCampRadius = 25.0f; // its floor, levelled
constexpr float kRogueCampLevel = 9.0f;
inline constexpr glm::vec2 kRogueTrack[] = {{950.0f, -40.0f}, {937.0f, -25.0f}, {919.0f, -12.0f}, {906.0f, 0.0f}, {902.0f, 14.0f}};
// Distance (m) to the middle of the track; `along`: how far up it the nearest point is (0 at the road, 1 at the camp).
float RogueTrackDistance(float x, float z, float* along = nullptr);

// The Westmoor: a long headland reaching out to sea past the West Gate and the Silverrun, bare heath and wind-bent pine.
// The Western Road runs the length of it from the end of the West Avenue to an old beacon tower at Land's End. A little
// over half way, at Widow's Fork, a second road turns off south and climbs to the vampires' castle.
inline constexpr glm::vec2 kWesternRoad[] = {{1404.0f, 40.0f}, {1440.0f, 46.0f}, {1482.0f, 30.0f}, {1526.0f, 53.0f}, {1572.0f, 36.0f},
    {1616.0f, 46.0f}, {1660.0f, 28.0f}, {1706.0f, 47.0f}, {1752.0f, 34.0f}, {1798.0f, 58.0f}, {1844.0f, 50.0f}, {1892.0f, 66.0f}};
const glm::vec2 kWidowsFork = kWesternRoad[6];
const glm::vec2 kLandsEnd{1904.0f, 70.0f};
// Castle Vesperrath: black towers on a crag of its own, sheer to the sea behind, its gate facing north (+Z) down the road.
const glm::vec2 kVampireCastle{1758.0f, -262.0f};
constexpr float kVampireCastleLevel = 31.0f; // the crag's flat top
constexpr float kVampireCastleHalf = 30.0f;  // from its middle to its curtain walls
constexpr float kVampireCragTop = 47.0f;     // flat out to here
inline constexpr glm::vec2 kVampireRoad[] = {{1660.0f, 28.0f}, {1688.0f, -14.0f}, {1664.0f, -58.0f}, {1690.0f, -102.0f}, {1738.0f, -122.0f},
    {1746.0f, -162.0f}, {1758.0f, -196.0f}, {1758.0f, -230.0f}};
// Distance (m) to the middle of the Western Road, and to the road up to the castle; `along`: how far up that one the
// nearest point is (0 at the fork, 1 at the gate).
float WesternRoadDistance(float x, float z);
float VampireRoadDistance(float x, float z, float* along = nullptr);
// How far the castle's shadow has soured the land: 0 out on the moor, 1 round the crag.
float VampireBlight(float x, float z);

// Greymarsh Hospital, long abandoned, on a low, wet flat reaching out north of the Western Road. Its lane turns off at
// Physician's Turn, past Widow's Fork, and stays on the level all the way to the hospital's doors, which face south
// (-Z) down it.
const glm::vec2 kPhysiciansTurn = kWesternRoad[9];
const glm::vec2 kHospital{1806.0f, 226.0f};
constexpr float kHospitalLevel = 4.0f;
constexpr float kHospitalFlat = 64.0f; // level out to here
constexpr glm::vec2 kHospitalWard{22.0f, 10.0f}; // half the size of the open ward inside, about kHospital
inline constexpr glm::vec2 kHospitalLane[] = {{1798.0f, 58.0f}, {1822.0f, 88.0f}, {1786.0f, 122.0f}, {1812.0f, 152.0f}, {1806.0f, 178.0f}, {1806.0f, 209.0f}};
// Distance (m) to the middle of the lane; `along`: how far down it the nearest point is (0 at the turn, 1 at the doors).
float HospitalLaneDistance(float x, float z, float* along = nullptr);

// Dawnwatch Abbey: the fallen seat of an order of paladins, on the east coast, first in all the land to see the sun,
// with a lake, the Dawnmere, before it. The Pilgrims' Road leaves the end of the East Avenue, comes down to the shore and
// crosses to it on a stone causeway just clear of the water. The abbey's gate faces west (+X) down the road.
const glm::vec2 kDawnwatch{690.0f, -128.0f};
constexpr float kDawnwatchLevel = 5.0f;
constexpr float kDawnwatchFlat = 53.0f;  // level out to here
constexpr float kDawnwatchCoast = 71.0f; // its coast, roughly
constexpr float kDawnwatchGate = 34.0f;  // from its middle to its gate
constexpr glm::vec2 kDawnwatchNave{14.0f, 6.5f}; // half the size of the church's clear floor, about kDawnwatchFloor
const glm::vec2 kDawnwatchFloor{686.0f, -128.0f};
constexpr float kCausewayHalf = 3.4f; // half its width
inline constexpr glm::vec2 kPilgrimsRoad[] = {{950.0f, -40.0f}, {927.0f, -62.0f}, {900.0f, -76.0f}, {876.0f, -102.0f}, {848.0f, -116.0f},
    {800.0f, -121.0f}, {762.0f, -128.0f}, {724.0f, -128.0f}};
// Distance (m) to the middle of the road; `along`: how far down it the nearest point is (0 at the avenue, 1 at the gate).
float PilgrimsRoadDistance(float x, float z, float* along = nullptr);
// Distance (m) to the edge of the abbey's own headland; negative beyond it.
float DawnwatchCoast(float x, float z);

// The Whisperwood: an old, deep forest on a broad headland south of the city, where the light goes strange. A trail
// winds through it from the end of the South Avenue to a clearing at its far end, where the Heroes' Guild still keeps
// its hall, hidden and quiet.
const glm::vec2 kWoods{1150.0f, -490.0f};
constexpr float kWoodsRadius = 200.0f; // its coast, roughly
inline constexpr glm::vec2 kTrail[] = {{1150.0f, -178.0f}, {1150.0f, -215.0f}, {1140.0f, -262.0f}, {1162.0f, -310.0f},
    {1182.0f, -360.0f}, {1160.0f, -410.0f}, {1124.0f, -450.0f}, {1116.0f, -500.0f}, {1138.0f, -546.0f}, {1150.0f, -572.0f}, {1150.0f, -592.0f}};
// Distance (m) to the middle of the Whisperwood's trail.
float TrailDistance(float x, float z);
// The Heroes' Guild's clearing, on level ground; the trail comes into it from the north (+Z).
const glm::vec2 kGuild{1150.0f, -615.0f};
constexpr float kGuildRadius = 44.0f;
constexpr float kGuildLevel = 6.0f;
// How deep in the woods a point is (the Whisperwood or the Dreadwood): 0 outside them, 1 well within.
float WoodsAt(float x, float z);
// The Gloamhollow: a blighted hollow out on its own headland east of the Guild, where dark wizards keep their rites.
// A second trail leaves the Guild's clearing on its east side and runs out to it (TrailDistance counts it too).
const glm::vec2 kHollow{975.0f, -605.0f};
constexpr float kHollowRadius = 34.0f; // its flat, ashen floor
constexpr float kHollowLevel = 4.5f;
inline constexpr glm::vec2 kEastTrail[] = {{1107.0f, -616.0f}, {1078.0f, -606.0f}, {1046.0f, -618.0f}, {1008.0f, -606.0f}};
// Thornfield Farm: a farmstead on its own headland west (+X) of the Guild, burning, overrun by the dead. A long trail
// leaves the Guild's ring of stones on its west side and winds out to it through the wood (TrailDistance counts it).
const glm::vec2 kFarm{1440.0f, -614.0f};
constexpr float kFarmRadius = 30.0f; // its yard, levelled
constexpr float kFarmLevel = 5.5f;
inline constexpr glm::vec2 kWestTrail[] = {{1192.0f, -621.5f}, {1220.0f, -632.0f}, {1252.0f, -618.0f}, {1286.0f, -634.0f},
    {1320.0f, -614.0f}, {1352.0f, -628.0f}, {1384.0f, -612.0f}, {1410.0f, -614.0f}};
// The Dreadwood: a vast, dark forest on a great headland south of Thornfield, where the trees grow black and twisted
// and the fog never lifts. A trail leaves the farm's yard through a gate in its south fence and winds down to the
// town at the wood's heart (TrailDistance counts it).
const glm::vec2 kDreadwood{1440.0f, -965.0f};
constexpr float kDreadwoodRadius = 235.0f; // its coast, roughly
inline constexpr glm::vec2 kSouthTrail[] = {{1442.0f, -640.0f}, {1447.0f, -672.0f}, {1430.0f, -708.0f}, {1453.0f, -748.0f},
    {1433.0f, -790.0f}, {1456.0f, -832.0f}, {1438.0f, -872.0f}, {1440.0f, -905.0f}};
// The Lastsong Theatre: an open-air theatre on a headland of its own out west (+X) of Thornfield, its stage to the sea.
// The Players' Road turns off the trail south of the farm and climbs to an arch at the top of the seats, where stairs go
// down between the tiers to the round paved floor before the stage. The seats face west, toward the stage.
const glm::vec2 kTheatre{1810.0f, -690.0f}; // the middle of its floor
constexpr float kTheatreLevel = 4.2f;       // the floor's height
constexpr float kTheatreFloor = 15.0f;      // its radius
constexpr float kTheatreRim = 34.0f;        // the bank under the seats is at its top from here
constexpr float kTheatreRise = 5.4f;        // how far that is above the floor
constexpr float kTheatreCoast = 77.0f;      // its headland's coast, roughly
inline constexpr glm::vec2 kPlayersRoad[] = {{1447.0f, -672.0f}, {1482.0f, -686.0f}, {1520.0f, -670.0f}, {1560.0f, -692.0f}, {1602.0f, -676.0f},
    {1644.0f, -700.0f}, {1688.0f, -684.0f}, {1730.0f, -694.0f}, {1772.0f, -690.0f}};
// Distance (m) to the middle of the road; `along`: how far down it the nearest point is (0 at the trail, 1 at the arch).
float PlayersRoadDistance(float x, float z, float* along = nullptr);
// How deep in the Dreadwood a point is: 0 outside it (or in Dreadmere's clearing), 1 well within.
float DreadwoodAt(float x, float z);
// Dreadmere: a gloomy town in a clearing at the Dreadwood's heart, on levelled ground: a cobbled square in the middle
// with streets out to the four points, timber houses crowding them, a chapel and its graveyard in the east.
const glm::vec2 kDreadmere = kDreadwood;
constexpr float kDreadmereRadius = 60.0f; // its houses reach out to about here
constexpr float kDreadmereLevel = 5.0f;
constexpr float kDreadmereSquare = 14.0f; // the square's radius
// Dreadmere's town hall, huge and crumbling, at the far (south) end of its main street, its doors facing up it.
const glm::vec2 kDreadmereHall{kDreadmere.x, kDreadmere.y - 60.0f};
constexpr float kHallHalfWidth = 14.0f, kHallHalfDepth = 10.0f;
// Distance (m) to the middle of Dreadmere's nearest street, or to the edge of its square.
float DreadmereStreetDistance(float x, float z);

// Farmland outside the north and south gates: a patchwork of fields. Returns the kind of field (0: not a field;
// 1 wheat, 2 barley, 3 ploughed, 4 fallow) and, in `local`, where in it (along its rows, across them).
int FieldAt(float x, float z, glm::vec2* local = nullptr);

inline bool Contains(float x, float /*z*/) { return x > kBorderX; }
float Height(float x, float z);
glm::vec4 Color(const glm::vec3& position, const glm::vec3& normal);
// Distance (m) to the path.
float PathDistance(float x, float z);
// Distance (m) to the coast; negative out at sea, and out on a lake.
float CoastDistance(float x, float z);
// The same without the wild country that joins the headlands up (MainlandWilds.h): the coast as it ran when they stood
// apart. What was planted on them then goes by this, so that all of it stays where it was.
float HeadlandCoastDistance(float x, float z);
// The same without the Westmoor: the coast as it ran before that was raised. What grows on the main land is placed by
// it, so that all of it stays where it was.
float OldCoastDistance(float x, float z);
// The same with the Westmoor but without what was raised later still (Greymarsh, Dawnwatch, the Lastsong Theatre's
// headland): what grows on the moor, at the farm and in the Dreadwood goes by this.
float MoorCoastDistance(float x, float z);

} // namespace mv::mainland
