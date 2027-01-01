#include "miravelle/shared/world/MainlandWilds.h"

#include "miravelle/shared/world/TutorialTerrain.h"
#include "MainlandNoise.h"

#include <algorithm>
#include <cmath>
#include <iterator>

// The shape of the wild country: its coast and lakes, its hills and mountains, and the roads through it.
namespace mv::mainland {

namespace {

// The coast of the whole land, roughly, all the way round from its north-east corner (anticlockwise on the map).
constexpr glm::vec2 kOutline[] = {{760.0f, 205.0f}, {676.0f, 130.0f}, {648.0f, 20.0f}, {652.0f, -60.0f}, {650.0f, -200.0f}, {668.0f, -330.0f}, {682.0f, -480.0f},
    {716.0f, -640.0f}, {768.0f, -780.0f}, {836.0f, -910.0f}, {930.0f, -1030.0f}, {1060.0f, -1120.0f}, {1220.0f, -1180.0f}, {1440.0f, -1196.0f}, {1640.0f, -1188.0f},
    {1800.0f, -1130.0f}, {1900.0f, -1020.0f}, {1932.0f, -880.0f}, {1896.0f, -790.0f}, {1846.0f, -740.0f}, {1846.0f, -646.0f}, {1912.0f, -590.0f}, {1938.0f, -440.0f},
    {1940.0f, -250.0f}, {1932.0f, -100.0f}, {1916.0f, 20.0f}, {1922.0f, 190.0f}, {1890.0f, 325.0f}, {1780.0f, 352.0f}, {1620.0f, 340.0f}, {1440.0f, 346.0f},
    {1290.0f, 350.0f}, {1150.0f, 348.0f}, {990.0f, 312.0f}, {860.0f, 268.0f}};

// Distance to the outline's nearest edge: positive within it.
float OutlineDistance(glm::vec2 p)
{
    float nearest = 1e9f;
    bool inside = false;
    for (std::size_t i = 0, j = std::size(kOutline) - 1; i < std::size(kOutline); j = i++) {
        const glm::vec2 a = kOutline[i], b = kOutline[j];
        nearest = std::min(nearest, SegmentDistance(p, a, b));
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
    }
    return inside ? nearest : -nearest;
}

// Distance from a lake's shore, near enough: positive on the land round it.
float LakeShore(const Lake& lake, glm::vec2 p)
{
    const glm::vec2 v = (p - lake.center) / lake.radii;
    return (glm::length(v) - 1.0f) * std::min(lake.radii.x, lake.radii.y) + (Fbm(p.x * 0.022f - 5.0f, p.y * 0.022f + 31.0f, 2) - 0.5f) * 22.0f;
}

// How far off the old headlands a point is: 0 on them, 1 from about where their beaches used to be.
float Fresh(float x, float z) { return 1.0f - Smoothstep(-24.0f, 6.0f, HeadlandCoastDistance(x, z)); }

// 1 within `radius` of `center`, falling to 0 over `soft` metres about it, its edge wandering.
float Within(glm::vec2 p, glm::vec2 center, float radius, float soft)
{
    const float d = glm::distance(p, center) + (Fbm(p.x * 0.018f + 7.0f, p.y * 0.018f - 3.0f, 2) - 0.5f) * 50.0f;
    return 1.0f - Smoothstep(radius - soft, radius + soft, d);
}

// The same for a box.
float WithinBox(glm::vec2 p, glm::vec2 center, glm::vec2 half, float soft)
{
    const glm::vec2 d = glm::abs(p - center) - half;
    return 1.0f - Smoothstep(-soft, soft, std::max(d.x, d.y));
}

// The road's own height where it isn't climbing: as the rest of the mainland's roads run.
float RoadLevel(float x, float z) { return 4.5f + (Fbm(x * 0.012f, z * 0.012f, 2) - 0.5f) * 6.0f; }

// The Steaming Steps' hill, before any pools are cut into it.
float SpringsRise(glm::vec2 p)
{
    const float d = glm::distance(p, kSprings) / kSpringsRadius;
    return d < 1.0f ? kSpringsHeight * (1.0f - Smoothstep(0.0f, 1.0f, d)) : 0.0f;
}

constexpr float kSpringsFoot = 4.2f;

// A climbing road: the land evened out to a steady slope either side of it, from the ground at its foot up to `top`.
template <std::size_t N>
float Climb(float h, const glm::vec2 (&road)[N], float x, float z, float top, float from)
{
    float along = 0.0f;
    const float d = RoadDistance(road, {x, z}, &along);
    if (d > 22.0f) return h;
    const float level = glm::mix(RoadLevel(x, z), top, std::clamp((along - from) / (0.985f - from), 0.0f, 1.0f));
    return glm::mix(h, level, 1.0f - Smoothstep(3.0f, 20.0f, d));
}

// The level roads only: those that climb shape the land for themselves.
float LevelRoadDistance(glm::vec2 p)
{
    return std::min({RoadDistance(kLakesideRoad, p, nullptr), RoadDistance(kEmberWay, p, nullptr), RoadDistance(kSteamRoad, p, nullptr),
        RoadDistance(kValeRoad, p, nullptr)});
}

} // namespace

float WildRoadDistance(float x, float z)
{
    const glm::vec2 p(x, z);
    return std::min({LevelRoadDistance(p), RoadDistance(kDownsPath, p, nullptr), RoadDistance(kStormcrownStair, p, nullptr)});
}

float WildsCoast(float x, float z)
{
    const glm::vec2 p(x, z);
    // Bays and headlands, and a ragged edge to them.
    const float bays = (Fbm(x * 0.0085f + 51.0f, z * 0.0085f - 17.0f, 2) - 0.5f) * 105.0f - 4.0f;
    const float ragged = (Fbm(x * 0.03f - 8.0f, z * 0.03f + 3.0f, 2) - 0.5f) * 26.0f;
    const float mainland = OutlineDistance(p) + bays + ragged;
    if (mainland < -80.0f) return mainland; // well out at sea
    const float land = std::min({mainland, LakeShore(kSilvermere, p), LakeShore(kDawnmere, p)});
    return std::max(land, 6.0f - glm::distance(p, kSilvermereIslet));
}

float WildsLakeside(float x, float z)
{
    const glm::vec2 p(x, z);
    return 1.0f - Smoothstep(20.0f, 40.0f, std::min(LakeShore(kSilvermere, p), LakeShore(kDawnmere, p)));
}

float WildAt(Wild wild, float x, float z)
{
    const glm::vec2 p(x, z);
    float at = 0.0f;
    switch (wild) {
    case Wild::Downs: at = Smoothstep(-330.0f, -260.0f, z) * (1.0f - Smoothstep(880.0f, 950.0f, x)); break;
    case Wild::Emberwood: at = Within(p, kEmberwood, kEmberwoodRadius, 22.0f); break;
    case Wild::Redstone: at = Within(p, kRedstone, kRedstoneRadius, 30.0f); break;
    case Wild::Springs: at = 1.0f - Smoothstep(kSpringsRadius - 18.0f, kSpringsRadius + 12.0f, glm::distance(p, kSprings)); break;
    case Wild::Stormcrown:
        for (const Peak& peak : kPeaks) at = std::max(at, 1.0f - Smoothstep(peak.radius * 0.8f, peak.radius * 1.25f, glm::distance(p, peak.center)));
        break;
    case Wild::Lavender: at = WithinBox(p, kLavender, kLavenderHalf, 9.0f); break;
    case Wild::Silvermere: at = Within(p, kSilvermere.center, 205.0f, 30.0f); break;
    }
    return at > 0.0f ? at * Fresh(x, z) : 0.0f;
}

float PoolLevel(const Pool& pool) { return kSpringsFoot + SpringsRise(pool.center) - 0.35f; }

glm::vec2 ValePoint(float along, float across)
{
    const float c = std::cos(kValeTurn), s = std::sin(kValeTurn);
    return {along * c + across * s, across * c - along * s};
}

int ValeFieldAt(float x, float z, glm::vec2* local)
{
    const glm::vec2 p(x, z);
    const glm::vec2 within = glm::abs(p - kLavender) - kLavenderHalf;
    if (std::max(within.x, within.y) > 0.0f || HeadlandCoastDistance(x, z) > -14.0f || WildsCoast(x, z) < 14.0f) return 0;
    if (RoadDistance(kValeRoad, p, nullptr) < 6.5f || glm::distance(p, kLavenderFarm) < kLavenderYard + 3.0f) return 0;
    const float u = x * std::cos(kValeTurn) - z * std::sin(kValeTurn), v = x * std::sin(kValeTurn) + z * std::cos(kValeTurn);
    const float cu = std::floor(u / kValeLong), cv = std::floor(v / kValeWide);
    const glm::vec2 in(u - cu * kValeLong, v - cv * kValeWide);
    if (in.x < 2.4f || in.y < 2.4f) return 0;
    if (local) *local = in;
    const float pick = Hash(static_cast<int>(cu) + 5, static_cast<int>(cv) + 83);
    return pick < 0.68f ? 1 : pick < 0.86f ? 2 : 3;
}

float WildsHeight(float h, float x, float z)
{
    const glm::vec2 p(x, z);
    const float headland = HeadlandCoastDistance(x, z);
    const float road = LevelRoadDistance(p);
    // The level roads run on over the old land to where they meet its own.
    const float town = Smoothstep(kDreadmereRadius - 8.0f, kDreadmereRadius + 26.0f, glm::distance(p, kDreadmere));
    const auto pave = [&](float ground) { return glm::mix(ground, RoadLevel(x, z), (1.0f - Smoothstep(3.0f, 17.0f, road)) * town); };
    if (headland > 6.0f) return road < 17.0f ? pave(h) : h;

    const float fresh = Fresh(x, z);
    const float calm = Smoothstep(5.0f, 30.0f, road); // hills keep back from the roads

    if (const float downs = WildAt(Wild::Downs, x, z); downs > 0.0f) {
        // Long smooth swells, and the one great hill.
        const float smooth = 5.5f + (Fbm(x * 0.01f - 4.0f, z * 0.01f + 12.0f, 2) - 0.5f) * 15.0f;
        h = glm::mix(h, std::max(smooth, 1.5f), downs * 0.85f);
        h += downs * kDownHeight * (1.0f - Smoothstep(8.0f, kDownRadius, glm::distance(p, kDownTop)));
    }
    if (const float ember = WildAt(Wild::Emberwood, x, z); ember > 0.0f) {
        const float ridge = 1.0f - std::abs(2.0f * Fbm(x * 0.016f - 13.0f, z * 0.016f + 2.0f, 3) - 1.0f);
        h += ember * calm * ridge * ridge * 8.0f;
    }
    if (const float red = WildAt(Wild::Redstone, x, z); red > 0.0f) {
        // A dry, level floor, and flat-topped mesas standing up from it in two steps.
        const float floor = 4.6f + (Fbm(x * 0.03f, z * 0.03f + 5.0f, 2) - 0.5f) * 2.2f;
        const float lie = Fbm(x * 0.0125f + 3.0f, z * 0.0125f + 71.0f, 3) + (Fbm(x * 0.07f, z * 0.07f, 2) - 0.5f) * 0.03f;
        const float mesas = Smoothstep(0.525f, 0.56f, lie) * 11.0f + Smoothstep(0.60f, 0.635f, lie) * 13.0f;
        h = glm::mix(h, floor + mesas * Smoothstep(9.0f, 24.0f, road), red);
    }
    if (const float springs = WildAt(Wild::Springs, x, z); springs > 0.0f) {
        h = glm::mix(h, kSpringsFoot + SpringsRise(p) + (Fbm(x * 0.09f, z * 0.09f, 2) - 0.5f) * 0.8f, springs);
        for (const Pool& pool : kPools) {
            // A level basin cut in the slope, a low rim round it.
            const float d = glm::distance(p, pool.center) + (Fbm(x * 0.3f, z * 0.3f, 2) - 0.5f) * 1.2f - pool.radius;
            if (d > 7.0f) continue;
            const float level = PoolLevel(pool);
            h = glm::mix(h, level + 0.28f, 1.0f - Smoothstep(1.6f, 7.0f, d));
            h = glm::mix(h, level - 0.7f, 1.0f - Smoothstep(-2.2f, 0.5f, d));
        }
    }
    for (const Peak& peak : kPeaks) {
        const float d = glm::distance(p, peak.center) / peak.radius + (Fbm(x * 0.022f - 6.0f, z * 0.022f + 15.0f, 2) - 0.5f) * 0.55f;
        if (d >= 1.0f) continue;
        const float ridge = 1.0f - std::abs(2.0f * Fbm(x * 0.028f + 19.0f, z * 0.028f - 8.0f, 4) - 1.0f);
        const float rise = std::pow(1.0f - std::max(d, 0.0f), 1.3f);
        // Ridged and broken on the flanks, each peak as high as the land it grows out of allows.
        h = std::max(h, glm::mix(h, 4.0f + peak.height * rise * (0.72f + 0.42f * ridge), fresh * Smoothstep(0.0f, 0.12f, rise)));
    }
    if (const float vale = WildAt(Wild::Lavender, x, z); vale > 0.0f) {
        h = glm::mix(h, 5.2f + (Fbm(x * 0.014f + 2.0f, z * 0.014f, 2) - 0.5f) * 4.0f, vale * 0.9f);
        h = glm::mix(h, 5.4f, 1.0f - Smoothstep(kLavenderYard - 4.0f, kLavenderYard + 14.0f, glm::distance(p, kLavenderFarm)));
    }
    if (const float d = glm::distance(p, kToadstools); d < kToadstoolRadius + 30.0f) { // a shallow dell
        h = glm::mix(h, 3.4f + (Fbm(x * 0.05f, z * 0.05f, 2) - 0.5f) * 1.2f, 1.0f - Smoothstep(kToadstoolRadius * 0.6f, kToadstoolRadius + 30.0f, d));
    }

    h = pave(h);
    h = Climb(h, kStormcrownStair, x, z, kLookoutLevel, 0.16f);
    const float ledge = glm::distance(p, kLookout);
    return ledge < 20.0f ? glm::mix(h, kLookoutLevel, 1.0f - Smoothstep(8.0f, 19.0f, ledge)) : h;
}

} // namespace mv::mainland
