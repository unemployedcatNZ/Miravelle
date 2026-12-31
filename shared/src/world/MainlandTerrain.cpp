#include "miravelle/shared/world/MainlandTerrain.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace mv::mainland {

namespace {

float Smoothstep(float edge0, float edge1, float x)
{
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float Hash(int x, int z)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u + 977u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h) / 4294967295.0f;
}

float ValueNoise(float x, float z)
{
    const float fx = std::floor(x), fz = std::floor(z);
    const int ix = static_cast<int>(fx), iz = static_cast<int>(fz);
    float tx = x - fx, tz = z - fz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    const float a = Hash(ix, iz) + (Hash(ix + 1, iz) - Hash(ix, iz)) * tx;
    const float b = Hash(ix, iz + 1) + (Hash(ix + 1, iz + 1) - Hash(ix, iz + 1)) * tx;
    return a + (b - a) * tz;
}

float Fbm(float x, float z, int octaves)
{
    float sum = 0.0f, amplitude = 0.5f, total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += ValueNoise(x, z) * amplitude;
        total += amplitude;
        x = x * 2.03f + 17.0f;
        z = z * 2.03f - 9.0f;
        amplitude *= 0.5f;
    }
    return sum / total;
}

float SegmentDistance(glm::vec2 p, glm::vec2 a, glm::vec2 b)
{
    const glm::vec2 ab = b - a;
    const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
    return glm::distance(p, a + ab * t);
}

// Distance to a road through `points`; `along`: how far along it the nearest point is, 0 to 1.
template <std::size_t N>
float RoadDistance(const glm::vec2 (&points)[N], glm::vec2 p, float* along)
{
    float best = 1e9f, total = 0.0f, at = 0.0f;
    for (std::size_t i = 0; i + 1 < N; ++i) {
        const glm::vec2 a = points[i], ab = points[i + 1] - a;
        const float len = glm::length(ab), t = std::clamp(glm::dot(p - a, ab) / (len * len), 0.0f, 1.0f);
        if (const float d = glm::distance(p, a + ab * t); d < best) {
            best = d;
            at = total + t * len;
        }
        total += len;
    }
    if (along) *along = at / total;
    return best;
}

// The Westmoor's coast (see kWesternRoad): land either side of both roads, and round the castle's crag.
float WestmoorCoast(float x, float z)
{
    const float ragged = (Fbm(x * 0.017f - 8.0f, z * 0.017f + 21.0f, 3) - 0.5f) * 44.0f;
    const glm::vec2 v = glm::vec2(x, z) - kVampireCastle;
    const float r = glm::length(v);
    const glm::vec2 dir = r > 0.01f ? v / r : glm::vec2(1.0f, 0.0f);
    const float crag = 88.0f + (Fbm(dir.x * 2.7f + 12.0f, dir.y * 2.7f - 33.0f, 3) - 0.5f) * 30.0f;
    return std::max({52.0f + ragged - WesternRoadDistance(x, z), 48.0f + ragged - VampireRoadDistance(x, z), crag - r});
}

// Greymarsh's: round the hospital, and either side of its lane.
float GreymarshCoast(float x, float z)
{
    const glm::vec2 v = glm::vec2(x, z) - kHospital;
    const float r = glm::length(v);
    if (r > 330.0f) return -1e9f;
    const glm::vec2 dir = r > 0.01f ? v / r : glm::vec2(1.0f, 0.0f);
    const float shore = 95.0f + (Fbm(dir.x * 2.4f - 41.0f, dir.y * 2.4f + 18.0f, 3) - 0.5f) * 20.0f;
    const float ragged = (Fbm(x * 0.02f + 3.0f, z * 0.02f - 14.0f, 3) - 0.5f) * 24.0f;
    return std::max(shore - r, 44.0f + ragged - HospitalLaneDistance(x, z));
}

// The theatre's headland, and the land either side of the Players' Road out to it.
float TheatreCoast(float x, float z)
{
    const glm::vec2 v = glm::vec2(x, z) - (kTheatre - glm::vec2(12.0f, 0.0f));
    const float r = glm::length(v);
    const glm::vec2 dir = r > 0.01f ? v / r : glm::vec2(1.0f, 0.0f);
    const float shore = kTheatreCoast + (Fbm(dir.x * 2.5f + 19.0f, dir.y * 2.5f + 64.0f, 3) - 0.5f) * 20.0f;
    const float ragged = (Fbm(x * 0.02f - 27.0f, z * 0.02f + 9.0f, 3) - 0.5f) * 26.0f;
    return std::max(shore - r, 42.0f + ragged - PlayersRoadDistance(x, z));
}

constexpr float kWestmoorStart = 1330.0f; // it reaches nothing east of here
constexpr float kTheatreStart = 1400.0f;  // nor the theatre's headland east of here
constexpr float kDawnwatchEnd = 960.0f;   // and Dawnwatch and its road nothing west of here

} // namespace

float WesternRoadDistance(float x, float z) { return RoadDistance(kWesternRoad, {x, z}, nullptr); }
float VampireRoadDistance(float x, float z, float* along) { return RoadDistance(kVampireRoad, {x, z}, along); }

float HospitalLaneDistance(float x, float z, float* along) { return RoadDistance(kHospitalLane, {x, z}, along); }

float PilgrimsRoadDistance(float x, float z, float* along) { return RoadDistance(kPilgrimsRoad, {x, z}, along); }

float PlayersRoadDistance(float x, float z, float* along) { return RoadDistance(kPlayersRoad, {x, z}, along); }

float DawnwatchCoast(float x, float z)
{
    const glm::vec2 v = glm::vec2(x, z) - kDawnwatch;
    const float r = glm::length(v);
    const glm::vec2 dir = r > 0.01f ? v / r : glm::vec2(1.0f, 0.0f);
    return kDawnwatchCoast + (Fbm(dir.x * 2.6f + 77.0f, dir.y * 2.6f - 52.0f, 3) - 0.5f) * 18.0f - r;
}

float VampireBlight(float x, float z)
{
    const glm::vec2 p(x, z);
    const float near = 1.0f - Smoothstep(95.0f, 215.0f, glm::distance(p, kVampireCastle));
    return near * Smoothstep(kWestmoorStart + 100.0f, kWestmoorStart + 200.0f, x);
}

float CoastDistance(float x, float z)
{
    const float moor = MoorCoastDistance(x, z);
    if (x < kDawnwatchEnd) return std::max(moor, DawnwatchCoast(x, z));
    if (x > kTheatreStart && z < -480.0f) return std::max(moor, TheatreCoast(x, z));
    return x > kWestmoorStart && z > 0.0f ? std::max(moor, GreymarshCoast(x, z)) : moor;
}

float MoorCoastDistance(float x, float z)
{
    const float old = OldCoastDistance(x, z);
    return x > kWestmoorStart && z > -480.0f ? std::max(old, WestmoorCoast(x, z)) : old;
}

float OldCoastDistance(float x, float z)
{
    const glm::vec2 d = glm::vec2(x, z) - kCenter;
    const float r = glm::length(d);
    const glm::vec2 dir = r > 0.01f ? d / r : glm::vec2(1.0f, 0.0f);
    const float coast = kLandRadius + (Fbm(dir.x * 2.2f + 40.0f, dir.y * 2.2f, 3) - 0.5f) * 60.0f;
    // The Whisperwood's headland, reaching out to the south.
    const glm::vec2 w = glm::vec2(x, z) - kWoods;
    const float rw = glm::length(w);
    const glm::vec2 wdir = rw > 0.01f ? w / rw : glm::vec2(1.0f, 0.0f);
    const float woodsCoast = kWoodsRadius + (Fbm(wdir.x * 2.6f - 17.0f, wdir.y * 2.6f + 5.0f, 3) - 0.5f) * 50.0f;
    // The Gloamhollow's headland, east of the Guild.
    const glm::vec2 hv = glm::vec2(x, z) - kHollow;
    const float rh = glm::length(hv);
    const glm::vec2 hdir = rh > 0.01f ? hv / rh : glm::vec2(1.0f, 0.0f);
    const float hollowCoast = 70.0f + (Fbm(hdir.x * 2.4f + 31.0f, hdir.y * 2.4f - 9.0f, 3) - 0.5f) * 16.0f;
    // Thornfield's headland, west of the Guild, and the land the trail out to it runs along.
    const glm::vec2 fv = glm::vec2(x, z) - kFarm;
    const float rf = glm::length(fv);
    const glm::vec2 fdir = rf > 0.01f ? fv / rf : glm::vec2(1.0f, 0.0f);
    const float farmCoast = 85.0f + (Fbm(fdir.x * 2.3f - 23.0f, fdir.y * 2.3f + 14.0f, 3) - 0.5f) * 22.0f;
    float westTrail = 1e9f;
    for (std::size_t i = 0; i + 1 < std::size(kWestTrail); ++i) westTrail = std::min(westTrail, SegmentDistance({x, z}, kWestTrail[i], kWestTrail[i + 1]));
    // The Dreadwood's great headland south of the farm, and the land along the trail down to it.
    const glm::vec2 dv = glm::vec2(x, z) - kDreadwood;
    const float rd = glm::length(dv);
    const glm::vec2 ddir = rd > 0.01f ? dv / rd : glm::vec2(1.0f, 0.0f);
    const float dreadCoast = kDreadwoodRadius + (Fbm(ddir.x * 2.5f + 61.0f, ddir.y * 2.5f - 27.0f, 3) - 0.5f) * 55.0f;
    float southTrail = 1e9f;
    for (std::size_t i = 0; i + 1 < std::size(kSouthTrail); ++i) southTrail = std::min(southTrail, SegmentDistance({x, z}, kSouthTrail[i], kSouthTrail[i + 1]));
    return std::max({coast - r, woodsCoast - rw, hollowCoast - rh, farmCoast - rf, 30.0f - westTrail, dreadCoast - rd, 35.0f - southTrail});
}

float TrailDistance(float x, float z)
{
    float best = 1e9f;
    for (std::size_t i = 0; i + 1 < std::size(kTrail); ++i) best = std::min(best, SegmentDistance({x, z}, kTrail[i], kTrail[i + 1]));
    for (std::size_t i = 0; i + 1 < std::size(kEastTrail); ++i) best = std::min(best, SegmentDistance({x, z}, kEastTrail[i], kEastTrail[i + 1]));
    for (std::size_t i = 0; i + 1 < std::size(kWestTrail); ++i) best = std::min(best, SegmentDistance({x, z}, kWestTrail[i], kWestTrail[i + 1]));
    for (std::size_t i = 0; i + 1 < std::size(kSouthTrail); ++i) best = std::min(best, SegmentDistance({x, z}, kSouthTrail[i], kSouthTrail[i + 1]));
    return best;
}

float RogueTrackDistance(float x, float z, float* along)
{
    const glm::vec2 p(x, z);
    float best = 1e9f, total = 0.0f, at = 0.0f;
    for (std::size_t i = 0; i + 1 < std::size(kRogueTrack); ++i) {
        const glm::vec2 a = kRogueTrack[i], ab = kRogueTrack[i + 1] - a;
        const float len = glm::length(ab), t = std::clamp(glm::dot(p - a, ab) / (len * len), 0.0f, 1.0f);
        if (const float d = glm::distance(p, a + ab * t); d < best) {
            best = d;
            at = total + t * len;
        }
        total += len;
    }
    if (along) *along = at / total;
    return best;
}

float DreadmereStreetDistance(float x, float z)
{
    const glm::vec2 p(x, z), T = kDreadmere;
    float best = glm::distance(p, T) - kDreadmereSquare;
    constexpr float kOut = 52.0f; // the streets run out to the town's edge
    best = std::min(best, SegmentDistance(p, T - glm::vec2(0.0f, kOut), T + glm::vec2(0.0f, kOut)));
    best = std::min(best, SegmentDistance(p, T - glm::vec2(kOut, 0.0f), T + glm::vec2(kOut, 0.0f)));
    return best;
}

float DreadwoodAt(float x, float z)
{
    const glm::vec2 p(x, z);
    const float inside = 1.0f - Smoothstep(kDreadwoodRadius - 35.0f, kDreadwoodRadius + 25.0f, glm::distance(p, kDreadwood));
    const float town = Smoothstep(kDreadmereRadius + 6.0f, kDreadmereRadius + 30.0f, glm::distance(p, kDreadmere)) * // Dreadmere's clearing,
                       Smoothstep(28.0f, 46.0f, glm::distance(p, kDreadmereHall));                                    // its hall's ground too
    const float farm = Smoothstep(kFarmRadius + 25.0f, kFarmRadius + 55.0f, glm::distance(p, kFarm));
    return inside * town * farm;
}

float WoodsAt(float x, float z)
{
    // From the edge of the fields south of the walls (about 260 m south of the city) and all over the headland.
    const float south = Smoothstep(-255.0f, -290.0f, z);
    const float inside = 1.0f - Smoothstep(kWoodsRadius - 30.0f, kWoodsRadius + 30.0f, glm::distance(glm::vec2(x, z), kWoods));
    const float blight = Smoothstep(kHollowRadius + 8.0f, kHollowRadius + 34.0f, glm::distance(glm::vec2(x, z), kHollow)); // nothing grows in the Gloamhollow
    const float farm = Smoothstep(kFarmRadius + 25.0f, kFarmRadius + 55.0f, glm::distance(glm::vec2(x, z), kFarm)); // Thornfield's cleared land
    return std::max(south * inside * blight * farm, DreadwoodAt(x, z));
}

float PathDistance(float x, float z)
{
    float best = 1e9f;
    for (std::size_t i = 0; i + 1 < std::size(kPath); ++i) best = std::min(best, SegmentDistance({x, z}, kPath[i], kPath[i + 1]));
    return best;
}

float VillageRoadDistance(float x, float z)
{
    const glm::vec2 p(x, z);
    float best = glm::distance(p, kVillage) - 13.0f; // the square
    for (std::size_t i = 0; i + 1 < std::size(kVillageRoad); ++i) best = std::min(best, SegmentDistance(p, kVillageRoad[i], kVillageRoad[i + 1]));
    for (const auto& s : kVillageStreets) best = std::min(best, SegmentDistance(p, kVillage + s[0], kVillage + s[1]));
    return best;
}

float StreetDistance(float x, float z)
{
    const glm::vec2 p(x, z);
    float best = glm::distance(p, kArrival) - kSquareRadius;
    const float r = glm::distance(p, kCity);
    best = std::min({best, std::abs(r - kInnerRing), std::abs(r - kOuterRing)});
    for (const auto& a : kAvenues) best = std::min(best, SegmentDistance(p, a[0], a[1]));
    for (const glm::vec2 plaza : kPlazas) best = std::min(best, glm::distance(p, plaza) - kPlazaRadius);
    return best;
}

float RiverDistance(float x, float z)
{
    float best = 1e9f;
    for (std::size_t i = 0; i + 1 < std::size(kRiver); ++i) best = std::min(best, SegmentDistance({x, z}, kRiver[i], kRiver[i + 1]));
    return std::min(best, glm::distance(glm::vec2(x, z), kRiver[0]) - 3.0f); // the spring pool, a little wider
}

int FieldAt(float x, float z, glm::vec2* local)
{
    const glm::vec2 p(x, z);
    const float r = glm::distance(p, kCity);
    if (r < kWallRadius + 14.0f || OldCoastDistance(x, z) < 18.0f || WoodsAt(x, z) > 0.05f || TrailDistance(x, z) < 5.0f) return 0;
    // North and south of the walls only, clear of the roads and the river's valley.
    const glm::vec2 d = (p - kCity) / r;
    if (std::abs(d.y) < 0.55f) return 0;
    if (std::abs(x - kCity.x) < 7.0f || RiverDistance(x, z) < 22.0f || glm::distance(p, kFarm) < kFarmRadius + 4.0f) return 0;
    if (glm::distance(p, kDreadmere) < kDreadmereRadius + 40.0f) return 0;
    // Fields of about 22 x 34 m on a grid turned a little, each a crop of its own.
    constexpr float kTurn = 0.32f;
    const float u = x * std::cos(kTurn) - z * std::sin(kTurn), v = x * std::sin(kTurn) + z * std::cos(kTurn);
    const float cu = std::floor(u / 22.0f), cv = std::floor(v / 34.0f);
    const float fu = u - cu * 22.0f, fv = v - cv * 34.0f;
    if (fu < 1.2f || fv < 1.2f) return 0; // the hedges and tracks between
    if (local) *local = {fv, fu};
    const float pick = Hash(static_cast<int>(cu) + 31, static_cast<int>(cv) - 7);
    return pick < 0.3f ? 1 : pick < 0.52f ? 2 : pick < 0.78f ? 3 : 4;
}

float Height(float x, float z)
{
    // Rolling meadows.
    float h = 4.0f + (Fbm(x * 0.012f, z * 0.012f, 4) - 0.5f) * 10.0f + (Fbm(x * 0.06f + 3.0f, z * 0.06f, 2) - 0.5f) * 1.2f;
    // The city's ground, levelled within its walls.
    const float city = 1.0f - Smoothstep(kWallRadius + 4.0f, kWallRadius + 30.0f, glm::distance(glm::vec2(x, z), kCity));
    h = glm::mix(h, kCityLevel + (Fbm(x * 0.06f + 3.0f, z * 0.06f, 2) - 0.5f) * 0.4f, city);
    // The castle hill: slopes swelling up to its flat top.
    const float r = glm::distance(glm::vec2(x, z), kCastleHill);
    const float rise = 1.0f - Smoothstep(kPlateauRadius, kHillRadius, r);
    const float lumps = (Fbm(x * 0.04f - 11.0f, z * 0.04f, 3) - 0.5f) * 6.0f * rise * (1.0f - rise) * 4.0f;
    h = glm::mix(h, kHillTop, rise) + lumps;
    // The path, smoothed out (worn level across) where it runs.
    const float path = 1.0f - Smoothstep(1.5f, 4.0f, PathDistance(x, z));
    h -= lumps * path * 0.8f;
    // The village's ground, levelled, and the road to it.
    const float village = 1.0f - Smoothstep(kVillageRadius - 2.0f, kVillageRadius + 22.0f, glm::distance(glm::vec2(x, z), kVillage));
    h = glm::mix(h, kVillageLevel + (Fbm(x * 0.05f + 7.0f, z * 0.05f, 2) - 0.5f) * 0.25f, village);
    h = glm::mix(h, h * 0.7f + kVillageLevel * 0.3f, (1.0f - Smoothstep(2.0f, 5.0f, VillageRoadDistance(x, z))) * (1.0f - village) * 0.5f);
    // The crags past the east gate: broken, rocky hills.
    {
        const float crag = 1.0f - Smoothstep(kCragsRadius * 0.35f, kCragsRadius, glm::distance(glm::vec2(x, z), kCrags));
        const float ridge = 1.0f - std::abs(2.0f * Fbm(x * 0.035f + 5.0f, z * 0.035f - 2.0f, 4) - 1.0f);
        h += crag * (4.0f + 15.0f * ridge * ridge);
    }
    // The rogues' hollow cut into them, and the track worn up to it at an even climb.
    if (glm::distance(glm::vec2(x, z), kRogueCamp) < 105.0f) {
        float along = 0.0f;
        const float track = 1.0f - Smoothstep(2.5f, 9.0f, RogueTrackDistance(x, z, &along));
        h = glm::mix(h, glm::mix(3.2f, kRogueCampLevel, Smoothstep(0.1f, 1.0f, along)), track * Smoothstep(0.0f, 0.12f, along));
        const float floor = 1.0f - Smoothstep(kRogueCampRadius, kRogueCampRadius + 11.0f, glm::distance(glm::vec2(x, z), kRogueCamp));
        h = glm::mix(h, kRogueCampLevel + (Fbm(x * 0.08f + 4.0f, z * 0.08f, 2) - 0.5f) * 0.3f, floor);
    }
    // The Silverrun's valley, its bed below the water, and the spring pool it rises in.
    {
        const float d = RiverDistance(x, z);
        const float valley = 1.0f - Smoothstep(kRiverHalfWidth + 2.0f, kRiverHalfWidth + 26.0f, d);
        h = glm::mix(h, kRiverLevel + 1.3f + (Fbm(x * 0.05f, z * 0.05f, 2) - 0.5f) * 0.6f, valley);
        const float channel = 1.0f - Smoothstep(kRiverHalfWidth - 1.5f, kRiverHalfWidth + 0.6f, d);
        h = glm::mix(h, kRiverLevel - 0.9f, channel);
    }
    // The King's Garden: its lawns a touch lower, and the pond.
    {
        const float pond = 1.0f - Smoothstep(kPondRadius - 2.0f, kPondRadius + 0.8f, glm::distance(glm::vec2(x, z), kPond));
        h = glm::mix(h, kPondLevel - 0.8f, pond);
    }
    // The Whisperwood: old, folded ground, mossy hummocks and hollows; the trail worn level through it, and the
    // Guild's clearing flat.
    {
        const float woods = WoodsAt(x, z);
        if (woods > 0.0f) {
            const float ridge = 1.0f - std::abs(2.0f * Fbm(x * 0.018f + 9.0f, z * 0.018f - 4.0f, 4) - 1.0f);
            const float hummocks = (Fbm(x * 0.09f - 3.0f, z * 0.09f + 8.0f, 2) - 0.5f) * 1.6f;
            const float hills = ridge * ridge * 9.0f + hummocks;
            const float trail = Smoothstep(2.5f, 7.0f, TrailDistance(x, z));
            h += woods * hills * (0.15f + 0.85f * trail);
        }
        const float clearing = 1.0f - Smoothstep(kGuildRadius - 4.0f, kGuildRadius + 16.0f, glm::distance(glm::vec2(x, z), kGuild));
        h = glm::mix(h, kGuildLevel + (Fbm(x * 0.05f + 2.0f, z * 0.05f, 2) - 0.5f) * 0.2f, clearing);
        // The Gloamhollow: a shallow bowl, its floor level, the ground about it heaped and broken.
        const float dh = glm::distance(glm::vec2(x, z), kHollow);
        const float rim = std::exp(-((dh - kHollowRadius - 10.0f) / 7.0f) * ((dh - kHollowRadius - 10.0f) / 7.0f));
        h += rim * 2.2f * Fbm(x * 0.12f + 5.0f, z * 0.12f, 2) * Smoothstep(4.0f, 8.0f, TrailDistance(x, z));
        const float bowl = 1.0f - Smoothstep(kHollowRadius - 2.0f, kHollowRadius + 9.0f, dh);
        h = glm::mix(h, kHollowLevel + (Fbm(x * 0.06f, z * 0.06f - 3.0f, 2) - 0.5f) * 0.3f, bowl);
        // Thornfield's yard, levelled.
        const float yard = 1.0f - Smoothstep(kFarmRadius, kFarmRadius + 22.0f, glm::distance(glm::vec2(x, z), kFarm));
        h = glm::mix(h, kFarmLevel + (Fbm(x * 0.07f + 6.0f, z * 0.07f, 2) - 0.5f) * 0.3f, yard);
        // Dreadmere's ground, levelled.
        const float town = 1.0f - Smoothstep(kDreadmereRadius + 2.0f, kDreadmereRadius + 26.0f, glm::distance(glm::vec2(x, z), kDreadmere));
        const float hall = 1.0f - Smoothstep(26.0f, 42.0f, glm::distance(glm::vec2(x, z), kDreadmereHall));
        h = glm::mix(h, kDreadmereLevel + (Fbm(x * 0.06f - 4.0f, z * 0.06f + 2.0f, 2) - 0.5f) * 0.3f, std::max(town, hall));
    }
    // The Westmoor: the Western Road smoothed out along its rolling heath; the castle's crag heaped up in broken rock
    // about a level top, its road climbing to the gate at an even slope with the land banked up either side.
    if (x > kWestmoorStart && z > -480.0f) {
        const float road = 1.0f - Smoothstep(2.5f, 16.0f, WesternRoadDistance(x, z));
        const float gentle = 4.6f + (Fbm(x * 0.012f, z * 0.012f, 2) - 0.5f) * 7.0f;
        h = glm::mix(h, gentle, road * Smoothstep(1404.0f, 1440.0f, x));
        const float r = glm::distance(glm::vec2(x, z), kVampireCastle);
        if (r < 330.0f) {
            const float crag = 1.0f - Smoothstep(kVampireCragTop, 118.0f, r);
            const float ridge = 1.0f - std::abs(2.0f * Fbm(x * 0.04f + 13.0f, z * 0.04f + 6.0f, 4) - 1.0f);
            h = glm::mix(h, kVampireCastleLevel, crag) + crag * (1.0f - crag) * 4.0f * (ridge * ridge - 0.35f) * 9.0f;
            float along = 0.0f;
            const float d = VampireRoadDistance(x, z, &along);
            const float climb = glm::mix(gentle, kVampireCastleLevel, Smoothstep(0.02f, 0.98f, along) * 0.35f + 0.65f * along);
            h = glm::mix(h, climb, 1.0f - Smoothstep(3.5f, 26.0f, d));
            h = glm::mix(h, kVampireCastleLevel, 1.0f - Smoothstep(kVampireCragTop - 3.0f, kVampireCragTop + 3.0f, r));
        }
    }
    // Greymarsh: sunk low and nearly flat, dead level under the hospital and its grounds, the lane running down to it.
    if (const float r = glm::distance(glm::vec2(x, z), kHospital); r < 240.0f) {
        h = glm::mix(h, kHospitalLevel + (Fbm(x * 0.05f + 9.0f, z * 0.05f, 2) - 0.5f) * 1.6f, (1.0f - Smoothstep(75.0f, 150.0f, r)) * 0.92f);
        float along = 0.0f;
        const float lane = 1.0f - Smoothstep(3.0f, 18.0f, HospitalLaneDistance(x, z, &along));
        const float gentle = 4.6f + (Fbm(x * 0.012f, z * 0.012f, 2) - 0.5f) * 7.0f; // as the Western Road runs
        h = glm::mix(h, glm::mix(gentle, kHospitalLevel, Smoothstep(0.03f, 0.7f, along)), lane);
        h = glm::mix(h, kHospitalLevel, 1.0f - Smoothstep(kHospitalFlat, kHospitalFlat + 22.0f, r));
    }
    // The theatre's headland: the floor level, the bank its seats are cut into rising round it on the landward side and
    // falling away to meadow behind; the ground by the stage low and open to the sea. The road climbs to the bank's top.
    if (x > kTheatreStart && z < -480.0f) {
        const glm::vec2 v = glm::vec2(x, z) - kTheatre;
        const float r = glm::length(v);
        const float gentle = 4.4f + (Fbm(x * 0.012f, z * 0.012f, 2) - 0.5f) * 5.0f;
        if (r < 130.0f) {
            const float seats = Smoothstep(9.0f, 1.5f, v.x); // none on the stage's side
            const float bank = std::clamp((r - 17.5f) / (kTheatreRim - 17.5f), 0.0f, 1.0f) * (1.0f - Smoothstep(41.0f, 66.0f, r));
            const float meadow = glm::mix(kTheatreLevel, gentle + (Fbm(x * 0.05f + 8.0f, z * 0.05f, 2) - 0.5f) * 1.6f, Smoothstep(41.0f, 72.0f, r));
            h = glm::mix(h, meadow + kTheatreRise * bank * seats, 1.0f - Smoothstep(80.0f, 125.0f, r));
        }
        float along = 0.0f;
        const float road = 1.0f - Smoothstep(3.0f, 17.0f, PlayersRoadDistance(x, z, &along));
        const float climb = glm::mix(gentle, kTheatreLevel + kTheatreRise, Smoothstep(0.66f, 0.97f, along));
        h = glm::mix(h, climb, road * Smoothstep(0.0f, 0.06f, along) * Smoothstep(35.0f, 41.0f, r));
    }
    // Dawnwatch's island: level under the abbey, its turf rolling a little beyond the walls.
    float pilgrims = 1e9f;
    if (x < kDawnwatchEnd) {
        const float r = glm::distance(glm::vec2(x, z), kDawnwatch);
        if (r < 160.0f) {
            const float turf = kDawnwatchLevel + (Fbm(x * 0.05f - 6.0f, z * 0.05f + 4.0f, 2) - 0.5f) * 2.4f;
            h = glm::mix(turf, kDawnwatchLevel, 1.0f - Smoothstep(kDawnwatchFlat, kDawnwatchFlat + 10.0f, r));
        }
        pilgrims = PilgrimsRoadDistance(x, z);
        const float gentle = 4.2f + (Fbm(x * 0.012f, z * 0.012f, 2) - 0.5f) * 5.0f;
        h = glm::mix(h, gentle, (1.0f - Smoothstep(3.0f, 15.0f, pilgrims)) * Smoothstep(950.0f, 925.0f, x) * Smoothstep(kDawnwatchFlat, 100.0f, r));
    }
    // Down to the sea.
    const float coast = CoastDistance(x, z);
    h += (1.0f - Smoothstep(0.0f, 10.0f, coast)) * Smoothstep(-2.0f, 0.0f, coast) * (Fbm(x * 0.2f, z * 0.2f, 2) - 0.5f) * 3.0f;
    h = tutorial::ShoreHeight(h, coast, x, z);
    // The Pilgrims' Road coming down to the shore either side, and its causeway across, just clear of the water.
    if (pilgrims < 12.0f && coast < 26.0f) {
        const float rise = Smoothstep(-14.0f, 20.0f, coast);
        const float level = glm::mix(tutorial::kSeaLevel + 1.5f, x < 800.0f ? kDawnwatchLevel : 4.2f + (Fbm(x * 0.012f, z * 0.012f, 2) - 0.5f) * 5.0f, rise);
        const float edge = glm::mix(kCausewayHalf + 2.2f, 11.0f, Smoothstep(-18.0f, 8.0f, coast));
        h = glm::mix(h, level, (1.0f - Smoothstep(kCausewayHalf, edge, pilgrims)) * Smoothstep(26.0f, 20.0f, coast));
    }
    // The Silverrun's bed runs on across the beach.
    if (coast < 6.0f) {
        const float mouth = 1.0f - Smoothstep(kRiverHalfWidth - 1.5f, kRiverHalfWidth + 2.5f, SegmentDistance({x, z}, kRiverMouth[0], kRiverMouth[1]));
        h -= 0.7f * mouth * Smoothstep(6.0f, -2.0f, coast) * Smoothstep(tutorial::kSeaLevel - 0.3f, tutorial::kSeaLevel + 0.8f, h);
    }
    return h;
}

glm::vec4 Color(const glm::vec3& p, const glm::vec3& normal)
{
    const float slope = 1.0f - normal.y;
    const float n1 = Fbm(p.x * 0.04f, p.z * 0.04f, 3);
    const float n2 = Fbm(p.x * 0.35f + 40.0f, p.z * 0.35f, 2);
    // Fresh, bright grass: deeper greens in the hollows, sunlit yellow-green on the rises.
    glm::vec3 c = glm::mix(glm::vec3(0.06f, 0.15f, 0.035f), glm::vec3(0.17f, 0.24f, 0.05f), n1);
    c *= 0.85f + 0.3f * n2;
    // Clover and flowers dotting it.
    if (n2 > 0.72f) c = glm::mix(c, glm::vec3(0.30f, 0.28f, 0.12f), (n2 - 0.72f) * 2.0f);
    const glm::vec2 xz(p.x, p.z);
    const float fromCity = glm::distance(xz, kCity);
    // The fields outside the walls: ripe wheat, green barley, ploughed furrows, fallow grass; hedges between.
    glm::vec2 row;
    switch (FieldAt(p.x, p.z, &row)) {
    case 1: c = glm::vec3(0.42f, 0.33f, 0.11f) * (0.85f + 0.2f * n2) * (0.9f + 0.1f * std::sin(row.y * 4.0f)); break;
    case 2: c = glm::vec3(0.17f, 0.25f, 0.06f) * (0.9f + 0.15f * n2) * (0.88f + 0.12f * std::sin(row.y * 4.0f)); break;
    case 3: c = glm::mix(glm::vec3(0.16f, 0.10f, 0.06f), glm::vec3(0.25f, 0.17f, 0.10f), 0.5f + 0.5f * std::sin(row.y * 3.2f)); break;
    case 4: c = glm::mix(c, glm::vec3(0.20f, 0.22f, 0.08f), 0.5f); break;
    default:
        if (fromCity > kWallRadius + 14.0f && FieldAt(p.x + 2.0f, p.z, nullptr) + FieldAt(p.x, p.z + 2.0f, nullptr) > 0) c *= glm::vec3(0.6f, 0.8f, 0.55f); // hedgerows
        break;
    }
    // Inside the walls, each quarter its own ground: lawns in the noble north, trodden dust in the craftsmen's west.
    if (fromCity < kWallRadius && fromCity > kHillRadius) {
        const glm::vec2 d = (xz - kCity) / fromCity;
        if (d.y > 0.55f) c = glm::mix(c, glm::vec3(0.09f, 0.21f, 0.05f) * (0.85f + 0.3f * n2), 0.5f);
        if (d.x > 0.8f) c = glm::mix(c, glm::vec3(0.24f, 0.19f, 0.13f) * (0.8f + 0.4f * n2), 0.35f + 0.3f * n1);
    }
    // The King's Garden: rich lawn, a gravel walk round the pond.
    {
        const float pond = glm::distance(xz, kPond), park = glm::distance(xz, kPark);
        if (park < kParkRadius) c = glm::mix(c, glm::vec3(0.07f, 0.2f, 0.04f) * (0.9f + 0.2f * n2), 0.7f);
        if (std::abs(pond - kPondRadius - 2.2f) < 0.9f) c = glm::vec3(0.36f, 0.32f, 0.25f) * (0.9f + 0.2f * n2);
    }
    // The city's streets and plazas: worn grey cobbles.
    const float street = 1.0f - Smoothstep(2.6f, 3.6f, StreetDistance(p.x, p.z));
    c = glm::mix(c, glm::vec3(0.25f, 0.24f, 0.22f) * (0.8f + 0.35f * n2), street);
    // The crags: grey rock breaking through thin grass.
    {
        const float crag = 1.0f - glm::clamp((glm::distance(xz, kCrags) - kCragsRadius * 0.3f) / (kCragsRadius * 0.6f), 0.0f, 1.0f);
        c = glm::mix(c, glm::vec3(0.31f, 0.30f, 0.27f) * (0.75f + 0.4f * n1), glm::clamp(crag * (0.4f + slope * 3.0f) * (0.6f + n2), 0.0f, 1.0f));
    }
    // The rogues' camp: bare, trampled earth, and the track up to it.
    if (glm::distance(xz, kRogueCamp) < 105.0f) {
        const float camp = 1.0f - Smoothstep(kRogueCampRadius - 6.0f, kRogueCampRadius + 3.0f, glm::distance(xz, kRogueCamp) + (n1 - 0.5f) * 8.0f);
        const float track = 1.0f - Smoothstep(1.5f, 3.0f, RogueTrackDistance(p.x, p.z) + (n2 - 0.5f));
        c = glm::mix(c, glm::mix(glm::vec3(0.15f, 0.115f, 0.075f), glm::vec3(0.25f, 0.19f, 0.12f), n1) * (0.8f + 0.35f * n2), std::max(camp, track) * 0.9f);
    }
    // The Westmoor: tawny heath, purple where the heather is out, bare black earth and dead grass in the castle's shadow;
    // the Western Road, rutted earth, and the paler, broken paving of the road up to the castle.
    if (p.x > 1404.0f && p.z > -480.0f) {
        const float moor = Smoothstep(1430.0f, 1500.0f, p.x);
        glm::vec3 heath = glm::mix(glm::vec3(0.095f, 0.115f, 0.04f), glm::vec3(0.19f, 0.165f, 0.07f), n1) * (0.8f + 0.4f * n2);
        if (n1 > 0.5f && n2 > 0.45f) heath = glm::mix(heath, glm::vec3(0.17f, 0.075f, 0.17f), Smoothstep(0.5f, 0.62f, n1) * Smoothstep(0.45f, 0.65f, n2) * 0.8f);
        c = glm::mix(c, heath, moor);
        const glm::vec3 dead = glm::mix(glm::vec3(0.035f, 0.033f, 0.036f), glm::vec3(0.095f, 0.085f, 0.065f), n1) * (0.8f + 0.45f * n2);
        c = glm::mix(c, dead, VampireBlight(p.x, p.z) * 0.95f);
        const float road = 1.0f - Smoothstep(2.0f, 3.2f, WesternRoadDistance(p.x, p.z) + (n2 - 0.5f));
        c = glm::mix(c, glm::vec3(0.22f, 0.165f, 0.105f) * (0.8f + 0.35f * n2), road);
        const float paved = 1.0f - Smoothstep(1.8f, 3.0f, VampireRoadDistance(p.x, p.z) + (n2 - 0.5f) * 1.6f);
        c = glm::mix(c, glm::vec3(0.13f, 0.12f, 0.12f) * (0.75f + 0.45f * n2), paved);
    }
    // Greymarsh: sour, sodden turf and black mud; the lane and the hospital's forecourt, weedy gravel.
    if (p.x > 1600.0f && p.z > 40.0f) {
        const float r = glm::distance(xz, kHospital);
        glm::vec3 marsh = glm::mix(glm::vec3(0.05f, 0.062f, 0.036f), glm::vec3(0.115f, 0.118f, 0.062f), n1) * (0.8f + 0.4f * n2);
        marsh = glm::mix(marsh, glm::vec3(0.038f, 0.034f, 0.028f), Smoothstep(0.55f, 0.72f, n2) * 0.7f);
        c = glm::mix(c, marsh, 1.0f - Smoothstep(75.0f, 150.0f, r + (n1 - 0.5f) * 30.0f));
        const float lane = 1.0f - Smoothstep(1.7f, 3.0f, HospitalLaneDistance(p.x, p.z) + (n2 - 0.5f) * 1.4f);
        const glm::vec2 yard = glm::abs(xz - (kHospital + glm::vec2(0.0f, -26.0f))) - glm::vec2(21.0f, 11.0f);
        const float court = (1.0f - Smoothstep(-1.0f, 2.5f, std::max(yard.x, yard.y) + (n2 - 0.5f) * 5.0f)) * Smoothstep(0.32f, 0.5f, n1 * 0.4f + n2 * 0.6f);
        c = glm::mix(c, glm::vec3(0.185f, 0.18f, 0.155f) * (0.75f + 0.45f * n2), std::max(lane, court * 0.85f));
    }
    // The theatre's headland: long grass going to seed, lilac and white where it flowers, the green and the flowers alike
    // fading to grey toward the stage; the Players' Road, pale beaten earth.
    if (p.x > kTheatreStart && p.z < -480.0f) {
        const float r = glm::distance(xz, kTheatre), road = PlayersRoadDistance(p.x, p.z);
        glm::vec3 grass = glm::mix(glm::vec3(0.10f, 0.15f, 0.05f), glm::vec3(0.25f, 0.23f, 0.09f), n1) * (0.85f + 0.3f * n2);
        if (n2 > 0.6f) grass = glm::mix(grass, n1 > 0.5f ? glm::vec3(0.36f, 0.24f, 0.44f) : glm::vec3(0.44f, 0.42f, 0.38f), (n2 - 0.6f) * 1.9f);
        const float grey = glm::dot(grass, glm::vec3(0.3f, 0.6f, 0.1f));
        grass = glm::mix(grass, glm::vec3(0.82f, 0.78f, 0.9f) * grey, 0.72f * (1.0f - Smoothstep(24.0f, 62.0f, r)));
        const float land = std::max(1.0f - Smoothstep(85.0f, 120.0f, r), (1.0f - Smoothstep(22.0f, 48.0f, road)) * Smoothstep(1452.0f, 1500.0f, p.x));
        c = glm::mix(c, grass, land);
        const float earth = (1.0f - Smoothstep(1.9f, 3.1f, road + (n2 - 0.5f) * 1.3f)) * Smoothstep(33.0f, 36.0f, r);
        c = glm::mix(c, glm::vec3(0.31f, 0.255f, 0.18f) * (0.78f + 0.4f * n2), earth * 0.92f);
    }
    // Dawnwatch: bright, wind-cropped turf and sea pinks, and the Pilgrims' Road, pale worn paving.
    if (p.x < kDawnwatchEnd) {
        const float r = glm::distance(xz, kDawnwatch);
        glm::vec3 turf = glm::mix(glm::vec3(0.11f, 0.17f, 0.04f), glm::vec3(0.24f, 0.25f, 0.075f), n1) * (0.85f + 0.3f * n2);
        if (n2 > 0.64f) turf = glm::mix(turf, glm::vec3(0.34f, 0.19f, 0.2f), (n2 - 0.64f) * 1.8f);
        c = glm::mix(c, turf, 1.0f - Smoothstep(95.0f, 115.0f, r));
        const float road = 1.0f - Smoothstep(2.2f, 3.4f, PilgrimsRoadDistance(p.x, p.z) + (n2 - 0.5f) * 1.2f);
        c = glm::mix(c, glm::vec3(0.36f, 0.33f, 0.26f) * (0.78f + 0.4f * n2), road * 0.92f);
    }
    // River and pond beds: dark mud and stones; the banks a little darker and wetter.
    {
        const float river = RiverDistance(p.x, p.z);
        const float wet = 1.0f - glm::clamp((std::min(river - kRiverHalfWidth, glm::distance(xz, kPond) - kPondRadius) - 0.5f) / 3.0f, 0.0f, 1.0f);
        c = glm::mix(c, c * 0.6f + glm::vec3(0.02f, 0.03f, 0.0f), wet);
        if (river < kRiverHalfWidth || glm::distance(xz, kPond) < kPondRadius) c = glm::vec3(0.12f, 0.11f, 0.08f) * (0.8f + 0.4f * n2);
    }
    // The Whisperwood: dark, mossy forest floor, blue-green in the deep shade; the Guild's clearing, soft lawn about
    // pale flagstones; the trail, packed earth.
    {
        const float woods = WoodsAt(p.x, p.z);
        const glm::vec3 moss = glm::mix(glm::vec3(0.035f, 0.09f, 0.06f), glm::vec3(0.09f, 0.14f, 0.05f), n1) * (0.8f + 0.4f * n2);
        c = glm::mix(c, moss, woods * 0.85f);
        if (woods > 0.2f && n2 > 0.68f) c = glm::mix(c, glm::vec3(0.12f, 0.08f, 0.16f), (n2 - 0.68f) * 2.0f * woods); // violet moss
        const float guild = glm::distance(xz, kGuild);
        if (guild < kGuildRadius + 4.0f) c = glm::mix(c, glm::vec3(0.08f, 0.19f, 0.07f) * (0.85f + 0.3f * n2), 0.8f);
        if (guild < 27.0f) {
            const glm::vec2 q = (xz - kGuild) / 1.6f;
            const float joint = std::min(std::abs(q.x - std::round(q.x)), std::abs(q.y - std::round(q.y)));
            c = glm::vec3(0.27f, 0.27f, 0.31f) * (0.85f + 0.25f * n2) * (joint < 0.05f ? 0.6f : 1.0f);
        }
        const float trail = 1.0f - Smoothstep(1.8f, 3.0f, TrailDistance(p.x, p.z));
        c = glm::mix(c, glm::vec3(0.22f, 0.17f, 0.11f) * (0.8f + 0.3f * n2), trail * (guild < 27.0f ? 0.0f : 1.0f));
        // The Gloamhollow: ash and cinders, bruise-purple where the rites have soaked into the ground.
        const float hollow = 1.0f - Smoothstep(kHollowRadius, kHollowRadius + 26.0f, glm::distance(xz, kHollow));
        const glm::vec3 ash = glm::mix(glm::vec3(0.07f, 0.065f, 0.07f), glm::vec3(0.13f, 0.11f, 0.12f), n1) * (0.8f + 0.4f * n2);
        c = glm::mix(c, ash, hollow);
        if (hollow > 0.5f && n2 > 0.6f) c = glm::mix(c, glm::vec3(0.16f, 0.05f, 0.18f), (n2 - 0.6f) * 2.5f * hollow);
        // Thornfield's yard: trodden mud, scorched black in patches where the fire has spread.
        const float farm = glm::distance(xz, kFarm);
        if (farm < kFarmRadius + 6.0f) {
            const float yard = 1.0f - Smoothstep(kFarmRadius - 2.0f, kFarmRadius + 6.0f, farm);
            c = glm::mix(c, glm::vec3(0.2f, 0.15f, 0.1f) * (0.8f + 0.3f * n2), yard * 0.85f);
            if (n1 > 0.55f) c = glm::mix(c, glm::vec3(0.05f, 0.04f, 0.035f), Smoothstep(0.55f, 0.65f, n1) * yard);
        }
        // The Dreadwood: black loam and grey, dead moss, the green drained out of it; bruised violet in the deep.
        const float dread = DreadwoodAt(p.x, p.z);
        const glm::vec3 loam = glm::mix(glm::vec3(0.035f, 0.035f, 0.04f), glm::vec3(0.075f, 0.08f, 0.06f), n1) * (0.8f + 0.4f * n2);
        c = glm::mix(c, loam, dread * 0.9f * (1.0f - trail));
        if (dread > 0.3f && n2 > 0.66f) c = glm::mix(c, glm::vec3(0.09f, 0.06f, 0.11f), (n2 - 0.66f) * 2.0f * dread);
        // Dreadmere: sour, trodden grass between the houses; dark, wet cobbles in the streets and the square.
        const float town = glm::distance(xz, kDreadmere);
        if (town < kDreadmereRadius + 26.0f) {
            const float ground = 1.0f - Smoothstep(kDreadmereRadius, kDreadmereRadius + 26.0f, town);
            c = glm::mix(c, glm::vec3(0.075f, 0.07f, 0.055f) * (0.8f + 0.4f * n2), ground * 0.92f);
            const float street = 1.0f - Smoothstep(2.4f, 3.4f, DreadmereStreetDistance(p.x, p.z));
            const glm::vec2 q = (xz - kDreadmere) / 1.3f;
            const float joint = std::min(std::abs(q.x - std::round(q.x)), std::abs(q.y - std::round(q.y)));
            c = glm::mix(c, glm::vec3(0.15f, 0.15f, 0.16f) * (0.75f + 0.35f * n2) * (joint < 0.06f ? 0.55f : 1.0f), street);
        }
    }
    // The path: packed earth and pale gravel.
    const float path = 1.0f - Smoothstep(1.6f, 2.8f, std::min(PathDistance(p.x, p.z), VillageRoadDistance(p.x, p.z) - 0.6f));
    c = glm::mix(c, glm::vec3(0.28f, 0.22f, 0.14f) * (0.85f + 0.3f * n2), path);
    // Bare rock where it's steep: the bluffs and crags.
    const glm::vec3 rock = glm::mix(glm::vec3(0.30f, 0.28f, 0.25f), glm::vec3(0.115f, 0.108f, 0.12f), p.x > kWestmoorStart ? VampireBlight(p.x, p.z) : 0.0f);
    c = glm::mix(c, rock * (0.8f + 0.3f * n1), Smoothstep(0.35f, 0.6f, slope));
    if (p.y < tutorial::kSeaLevel + 4.5f) {
        const glm::vec3 shore = tutorial::ShoreColor(c, CoastDistance(p.x, p.z), p, slope);
        // The road stays a road across the sand.
        c = glm::mix(shore, c, p.x < kDawnwatchEnd ? 1.0f - Smoothstep(2.2f, 3.6f, PilgrimsRoadDistance(p.x, p.z)) : 0.0f);
    }
    return glm::vec4(c, 1.0f);
}

} // namespace mv::mainland
