#include "miravelle/shared/world/TutorialTerrain.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace mv::tutorial {

const Crater kCraters[8] = {
    {-20.0f, -60.0f, 5.0f}, {25.0f, -55.0f, 4.0f}, {-48.0f, -22.0f, 6.0f}, {52.0f, -12.0f, 4.5f},
    {12.0f, -96.0f, 5.0f},  {-62.0f, -72.0f, 4.0f}, {40.0f, -80.0f, 3.5f},  {-38.0f, 12.0f, 3.0f},
};

namespace {

float Smoothstep(float edge0, float edge1, float x)
{
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float Hash(int x, int z)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h) / 4294967295.0f;
}

float ValueNoise(float x, float z)
{
    const float fx = std::floor(x);
    const float fz = std::floor(z);
    const int ix = static_cast<int>(fx);
    const int iz = static_cast<int>(fz);
    float tx = x - fx;
    float tz = z - fz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    const float a = Hash(ix, iz);
    const float b = Hash(ix + 1, iz);
    const float c = Hash(ix, iz + 1);
    const float d = Hash(ix + 1, iz + 1);
    return glm::mix(glm::mix(a, b, tx), glm::mix(c, d, tx), tz);
}

// Village lanes, as connected points. The first one leaves the main road west of the gate.
const glm::vec2 kLaneMain[] = {{-3.0f, -58.0f}, {-55.0f, -50.0f}, {-95.0f, -44.0f}, {-118.0f, -42.0f}, {-155.0f, -33.0f}, {-215.0f, -18.0f}};
const glm::vec2 kLaneNorth[] = {{-118.0f, -42.0f}, {-121.0f, -18.0f}, {-128.0f, 0.0f}};
const glm::vec2 kLaneSouth[] = {{-118.0f, -42.0f}, {-113.0f, -66.0f}, {-108.0f, -92.0f}};
// On from the end of the south lane, past the fields, to the mouth of the mine.
const glm::vec2 kLaneMine[] = {{-108.0f, -92.0f}, {-109.0f, -116.0f}, {-111.5f, -134.0f}, {-110.0f, -148.0f}};

float SegmentDistance(glm::vec2 p, glm::vec2 a, glm::vec2 b)
{
    const glm::vec2 ab = b - a;
    const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
    return glm::length(p - (a + ab * t));
}

template <std::size_t N>
float PolylineDistance(glm::vec2 p, const glm::vec2 (&points)[N])
{
    float best = 1e9f;
    for (std::size_t i = 0; i + 1 < N; ++i) {
        best = std::min(best, SegmentDistance(p, points[i], points[i + 1]));
    }
    return best;
}

// How far along the hill path (0 at the pen, 1 at the gate) the nearest point to p is, and how far p is from it.
void HillPathNearest(glm::vec2 p, float& along, float& distance)
{
    constexpr std::size_t n = std::size(kHillPath);
    float total = 0.0f;
    for (std::size_t i = 0; i + 1 < n; ++i) total += glm::distance(kHillPath[i], kHillPath[i + 1]);
    distance = 1e9f;
    float walked = 0.0f;
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const glm::vec2 a = kHillPath[i], b = kHillPath[i + 1], ab = b - a;
        const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        const float d = glm::length(p - (a + ab * t));
        if (d < distance) {
            distance = d;
            along = (walked + t * glm::length(ab)) / total;
        }
        walked += glm::length(ab);
    }
}

float LaneDistance(float x, float z)
{
    const glm::vec2 p(x, z);
    // Small wobble so lanes don't look ruler-straight.
    const float wobble = (Fbm(x * 0.05f, z * 0.05f, 2) - 0.5f) * 3.0f;
    return std::min({PolylineDistance(p, kLaneMain), PolylineDistance(p, kLaneNorth), PolylineDistance(p, kLaneSouth), PolylineDistance(p, kHillPath),
               PolylineDistance(p, kLaneMine)}) +
           wobble;
}

float MainRoadDistance(float x, float z)
{
    if (z > -32.0f) {
        return 1e9f;
    }
    return std::abs(x - RoadCenterX(z));
}

} // namespace

float Fbm(float x, float z, int octaves)
{
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += ValueNoise(x, z) * amp;
        norm += amp;
        x = x * 2.03f + 17.1f;
        z = z * 2.03f - 9.7f;
        amp *= 0.5f;
    }
    return sum / norm;
}

float RoadCenterX(float z) { return std::sin(z * 0.021f) * 7.0f; }

float RoadDistance(float x, float z) { return std::min(MainRoadDistance(x, z), LaneDistance(x, z)); }

bool InCourtyard(float x, float z) { return std::abs(x) < 29.0f && std::abs(z) < 29.0f; }

glm::vec3 SpawnPoint()
{
    const float z = -80.0f;
    return {RoadCenterX(z), TerrainHeight(RoadCenterX(z), z), z};
}

float ShoreHeight(float land, float coast, float x, float z, float bluffs)
{
    if (coast >= 2.0f) return land;
    constexpr float kDeep = kSeaLevel - 10.0f;
    if (coast < -75.0f) return kDeep;
    // The waterline wanders in and out rather than following the edge of the land.
    const float e = coast + (Fbm(x * 0.045f + 11.0f, z * 0.045f - 6.0f, 2) - 0.5f) * 9.0f * Smoothstep(1.0f, -8.0f, coast);
    // The beach: meeting the sea about 20 m out, and on under it, shelving away past the shallows.
    const float beach = std::max(kSeaLevel + (e + 20.0f) * 0.11f - std::max(-30.0f - e, 0.0f) * 0.3f, kDeep);
    const float gentle = glm::mix(land, beach, Smoothstep(2.0f, -11.0f, coast));
    // Bluffs: broken rock straight down into deep water.
    const float bluff = bluffs * std::max(Smoothstep(0.62f, 0.70f, Fbm(x * 0.011f - 31.0f, z * 0.011f + 23.0f, 2)), Smoothstep(13.0f, 19.0f, land));
    if (bluff <= 0.0f) return gentle;
    const float broken = (Fbm(x * 0.16f, z * 0.16f, 3) - 0.5f) * 5.0f;
    const float steep = glm::mix(land, kSeaLevel - 5.0f, Smoothstep(1.0f, -10.0f, coast + broken * Smoothstep(1.5f, -2.0f, coast)));
    return glm::mix(gentle, std::max(steep, kDeep), bluff);
}

glm::vec3 ShoreColor(const glm::vec3& land, float coast, const glm::vec3& p, float slope)
{
    if (coast > 1.0f) return land;
    const float n = Fbm(p.x * 0.3f + 40.0f, p.z * 0.3f, 2);
    const float ripple = Fbm(p.x * 0.09f, p.z * 0.09f + 3.0f, 2);
    glm::vec3 sand = glm::mix(glm::vec3(0.50f, 0.41f, 0.27f), glm::vec3(0.60f, 0.51f, 0.35f), ripple) * (0.92f + 0.16f * n);
    sand = glm::mix(sand * 0.52f, sand, Smoothstep(kSeaLevel + 0.1f, kSeaLevel + 0.75f, p.y + (n - 0.5f) * 0.4f)); // wet
    // Grass gives way to it raggedly, partway down the bank; where it's steep, bare rock stays.
    const float reach = Smoothstep(kSeaLevel + 2.3f, kSeaLevel + 1.3f, p.y + (n - 0.5f) * 1.6f + (ripple - 0.5f) * 1.2f);
    return glm::mix(land, sand, reach * (1.0f - Smoothstep(0.22f, 0.4f, slope)));
}

float IslandCliffDistance(float x, float z)
{
    // A circle, with a little roughness so the coastline looks natural rather than drawn.
    float e = kIslandRadius - glm::length(glm::vec2(x, z) - kIslandCenter);
    e += (Fbm(x * 0.025f + 5.0f, z * 0.025f, 3) - 0.5f) * 14.0f;
    return e;
}

float EastWoodsCliffDistance(float x, float z)
{
    const float island = IslandCliffDistance(x, z);
    // The east woods: a second, smaller round of land, blended into the first so they meet in a broad neck.
    float woods = kEastWoodsRadius - glm::length(glm::vec2(x, z) - kEastWoodsCenter);
    woods += (Fbm(x * 0.025f - 21.0f, z * 0.025f + 7.0f, 3) - 0.5f) * 14.0f;
    constexpr float k = 30.0f;
    const float blend = std::max(k - std::abs(island - woods), 0.0f) / k;
    return std::max(island, woods) + blend * blend * k * 0.25f;
}

float CliffDistance(float x, float z)
{
    const float before = EastWoodsCliffDistance(x, z);
    // The guild's headland, joined to the south of the woods by a narrow neck.
    float head = kGuildLandRadius - glm::length(glm::vec2(x, z) - kGuildLandCenter);
    head += (Fbm(x * 0.03f + 41.0f, z * 0.03f - 13.0f, 3) - 0.5f) * 10.0f;
    constexpr float k = 22.0f;
    const float blend = std::max(k - std::abs(before - head), 0.0f) / k;
    return std::max(before, head) + blend * blend * k * 0.25f;
}

float GuildPathDistance(float x, float z)
{
    const float wobble = (Fbm(x * 0.05f - 19.0f, z * 0.05f + 4.0f, 2) - 0.5f) * 3.0f;
    return PolylineDistance(glm::vec2(x, z), kGuildPath) + wobble;
}

float ForestPathDistance(float x, float z)
{
    const float wobble = (Fbm(x * 0.05f + 9.0f, z * 0.05f, 2) - 0.5f) * 3.0f;
    return std::min(PolylineDistance(glm::vec2(x, z), kForestPath), PolylineDistance(glm::vec2(x, z), kLakePath)) + wobble;
}

namespace {

// How much of the mine's level floor applies at a spot in its local frame (1 inside the tunnel, the chamber and the
// yard in front of the mouth; 0 away from them).
float MineFloorMask(glm::vec2 m)
{
    const float across = std::abs(m.x);
    const float tunnel = (1.0f - Smoothstep(kMineTunnelHalfWidth + 0.2f, kMineTunnelHalfWidth + 1.2f, across)) *
                         Smoothstep(-1.0f, 0.0f, m.y) * (1.0f - Smoothstep(kMineChamberDepth - 2.0f, kMineChamberDepth, m.y));
    const float chamber = 1.0f - Smoothstep(kMineChamberRadius + 0.2f, kMineChamberRadius + 1.2f, glm::length(m - glm::vec2(0.0f, kMineChamberDepth)));
    // The yard outside: level near the mouth, fading into the land.
    const float yard = (1.0f - Smoothstep(8.0f, 16.0f, glm::length(m - glm::vec2(0.0f, -6.0f)))) * (1.0f - Smoothstep(-0.5f, 1.0f, m.y));
    return std::max({tunnel, chamber, yard});
}

} // namespace

namespace {

// The lie of the land before anything is cut into it (the mine) or worn into it (roads, craters, the coast).
float NaturalHeight(float x, float z)
{
    const float r = std::max(std::abs(x), std::abs(z));
    float h = (Fbm(x * 0.012f, z * 0.012f, 4) - 0.5f) * 7.0f + (Fbm(x * 0.06f, z * 0.06f, 2) - 0.5f) * 1.2f;

    // Gentle hills rising toward the far side of the island.
    const float far = Smoothstep(120.0f, 260.0f, std::sqrt(x * x + z * z));
    h += far * Fbm(x * 0.006f + 17.0f, z * 0.006f - 3.0f, 4) * 22.0f;

    // The castle sits on levelled ground.
    h *= Smoothstep(40.0f, 85.0f, r);

    // The village was built on gentler ground.
    const float village = glm::length(glm::vec2(x, z) - kVillageCenter);
    h *= glm::mix(0.3f, 1.0f, Smoothstep(25.0f, 65.0f, village));

    // The monastery hill: steep, lumpy slopes up to a flat top, with the path cut into its side as an even climb.
    {
        const float hd = glm::length(glm::vec2(x, z) - kHillCenter);
        const float rise = Smoothstep(kHillRadius, kHillPlateauRadius, hd);
        const float below = h;
        const float lumps = (Fbm(x * 0.07f + 31.0f, z * 0.07f, 3) - 0.5f) * 6.0f * rise * (1.0f - rise) * 4.0f;
        h = glm::mix(h, kHillTop, rise) + lumps;
        float along = 0.0f, fromPath = 0.0f;
        HillPathNearest({x, z}, along, fromPath);
        const float pathHeight = glm::mix(below, kHillTop, along);
        h = glm::mix(h, pathHeight, 1.0f - Smoothstep(2.2f, 5.0f, fromPath));
    }
    return h;
}

float LandHeight(float x, float z)
{
    float h = NaturalHeight(x, z);
    // The Wizard's Tower stands on a low, round rise in its clearing.
    {
        const float d = glm::length(glm::vec2(x, z) - kWizardTower);
        if (d < kWizardTowerClearing + 20.0f) {
            static const float level = NaturalHeight(kWizardTower.x, kWizardTower.y) + 1.5f;
            h = glm::mix(h, level, 1.0f - Smoothstep(kWizardTowerClearing - 4.0f, kWizardTowerClearing + 14.0f, d));
            h += 1.2f * (1.0f - Smoothstep(6.0f, 13.0f, d));
        }
    }
    // The Heroes' Guild stands on a broad terrace, levelled long ago and still flat.
    {
        const float d = glm::length(glm::vec2(x, z) - kHeroesGuild);
        if (d < kGuildGrounds + 16.0f) h = glm::mix(h, GuildLevel(), 1.0f - Smoothstep(kGuildGrounds - 4.0f, kGuildGrounds + 14.0f, d));
    }
    // The lake: a bowl, shallow at the edges and deepening toward the middle, inside a low bank that keeps the
    // water in, easing back into the woods around it.
    {
        const float d = glm::length(glm::vec2(x, z) - kLakeCenter);
        if (d < kLakeRadius + 18.0f) {
            const float level = LakeWaterLevel();
            const float t = d / kLakeRadius;
            const float bank = d < kLakeRadius ? level - 0.05f - 3.5f * (1.0f - t * t) : level + 0.45f * Smoothstep(kLakeRadius, kLakeRadius + 3.0f, d);
            const float around = std::max(glm::mix(level + 0.45f, h, Smoothstep(kLakeRadius + 3.0f, kLakeRadius + 18.0f, d)), level + 0.3f);
            h = d < kLakeRadius + 3.0f ? bank : around;
        }
    }
    return h;
}

} // namespace

glm::vec2 FishermansHut()
{
    const float angle = std::atan2(kJettyStart.y - kLakeCenter.y, kJettyStart.x - kLakeCenter.x) - 0.75f;
    return kLakeCenter + glm::vec2(std::cos(angle), std::sin(angle)) * (kLakeRadius + 10.5f);
}

glm::vec2 FishermansFire()
{
    const glm::vec2 hut = FishermansHut();
    const glm::vec2 toLake = glm::normalize(kLakeCenter - hut);
    return hut + toLake * 4.6f + glm::vec2(toLake.y, -toLake.x) * 1.5f;
}

float GuildLevel()
{
    static const float level = NaturalHeight(kHeroesGuild.x, kHeroesGuild.y) + 0.4f;
    return level;
}

float LakeWaterLevel()
{
    static const float level = NaturalHeight(kLakeCenter.x, kLakeCenter.y) - 0.6f;
    return level;
}

namespace {

} // namespace

float MineFloorHeight()
{
    static const float floor = LandHeight(kMineMouth.x, kMineMouth.y - 4.0f);
    return floor;
}

float TerrainHeight(float x, float z)
{
    if (mainland::Contains(x, z)) return mainland::Height(x, z);
    const float r = std::max(std::abs(x), std::abs(z));
    float h = LandHeight(x, z);

    // The mine: a rocky ridge rising steeply behind its mouth, with the tunnel and chamber cut through it at floor level.
    {
        const glm::vec2 m = MineLocal(x, z);
        if (std::abs(m.x) < 40.0f && m.y > -30.0f && m.y < 60.0f) {
            const float lumps = (Fbm(x * 0.08f + 61.0f, z * 0.08f, 3) - 0.5f) * 5.0f;
            const float ridge = Smoothstep(-1.0f, 6.0f, m.y) * (1.0f - Smoothstep(36.0f, 48.0f, m.y)) * (1.0f - Smoothstep(16.0f, 30.0f, std::abs(m.x)));
            h += (kMineRidgeHeight + lumps * Smoothstep(2.0f, 10.0f, m.y)) * ridge;
            h = glm::mix(h, MineFloorHeight(), MineFloorMask(m));
        }
    }

    // Roads are worn slightly into the ground.
    const float road = std::min({RoadDistance(x, z), ForestPathDistance(x, z), GuildPathDistance(x, z)});
    h -= 0.3f * (1.0f - Smoothstep(2.0f, 4.5f, road)) * Smoothstep(36.0f, 42.0f, r);

    // Siege craters.
    for (const Crater& c : kCraters) {
        const float d = std::sqrt((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z)) / c.radius;
        if (d < 1.3f) {
            h -= 1.4f * std::max(0.0f, 1.0f - d * d);                   // bowl
            h += 0.35f * std::exp(-((d - 1.0f) * (d - 1.0f)) * 25.0f); // rim
        }
    }

    return ShoreHeight(h, CliffDistance(x, z), x, z);
}

glm::vec4 TerrainColor(const glm::vec3& p, const glm::vec3& normal)
{
    if (mainland::Contains(p.x, p.z)) return mainland::Color(p, normal);
    const float x = p.x, y = p.y, z = p.z;
    const float slope = 1.0f - normal.y;

    const float n1 = Fbm(x * 0.05f, z * 0.05f, 3);
    const float n2 = Fbm(x * 0.3f + 40.0f, z * 0.3f, 2);

    const glm::vec3 deadGrass{0.15f, 0.14f, 0.075f};
    const glm::vec3 grass{0.075f, 0.11f, 0.04f};
    const glm::vec3 lushGrass{0.06f, 0.10f, 0.035f};
    const glm::vec3 dirt{0.19f, 0.15f, 0.10f};
    const glm::vec3 mud{0.11f, 0.09f, 0.07f};
    const glm::vec3 ash{0.055f, 0.05f, 0.045f};
    const glm::vec3 rock{0.23f, 0.22f, 0.21f};

    // The battle scorched the land near the castle; further out, life goes on.
    const float dist = std::sqrt(x * x + z * z);
    const float life = Smoothstep(70.0f, 170.0f, dist);
    glm::vec3 c = glm::mix(deadGrass, dirt, Smoothstep(0.35f, 0.7f, n1));
    c = glm::mix(c, glm::mix(grass, lushGrass, n2), life * (0.7f + 0.3f * n1));
    c = glm::mix(c, dirt * 0.9f, Smoothstep(0.62f, 0.8f, n1) * 0.6f); // bare patches

    if (InCourtyard(x, z)) {
        c = glm::mix(glm::vec3(0.16f, 0.145f, 0.125f), mud, n2 * 0.7f); // trampled flagstones and mud
    }

    // Village ground: trodden earth around the houses.
    const float village = glm::length(glm::vec2(x, z) - kVillageCenter);
    c = glm::mix(c, glm::mix(dirt, grass, n2 * 0.8f), (1.0f - Smoothstep(10.0f, 28.0f, village)) * 0.6f);

    const float road = RoadDistance(x, z);
    c = glm::mix(c, glm::mix(dirt * 1.1f, mud, n2 * 0.6f), 1.0f - Smoothstep(2.5f, 4.0f, road));
    // The forest path: narrower, leaf-strewn earth; and soft moss in the tower's clearing.
    const float forestPath = std::min(ForestPathDistance(x, z), GuildPathDistance(x, z));
    c = glm::mix(c, glm::mix(dirt, mud * 1.2f, n2 * 0.7f), (1.0f - Smoothstep(1.6f, 3.0f, forestPath)) * 0.85f);
    const float clearing = glm::length(glm::vec2(x, z) - kWizardTower);
    c = glm::mix(c, glm::mix(lushGrass, glm::vec3(0.05f, 0.09f, 0.06f), n2), (1.0f - Smoothstep(8.0f, kWizardTowerClearing, clearing)) * 0.7f);

    // Burnt ground, heavier near the castle (and a few raided spots in the village).
    const float burnNoise = Smoothstep(0.55f, 0.75f, Fbm(x * 0.04f + 3.0f, z * 0.04f + 8.0f, 3));
    const float burn = burnNoise * std::max(1.0f - Smoothstep(60.0f, 140.0f, dist), 0.5f * (1.0f - Smoothstep(15.0f, 40.0f, village)));
    c = glm::mix(c, ash, burn * 0.85f);

    for (const Crater& cr : kCraters) {
        const float d = std::sqrt((x - cr.x) * (x - cr.x) + (z - cr.z) * (z - cr.z)) / cr.radius;
        c = glm::mix(c, ash * 0.8f, (1.0f - Smoothstep(0.6f, 1.4f, d)) * 0.9f);
    }

    // Steep ground is bare rock; banded layers in the cliff face.
    const float band = 0.85f + 0.3f * Fbm(y * 0.35f, x * 0.02f + z * 0.02f, 2);
    c = glm::mix(c, rock * band, Smoothstep(0.25f, 0.5f, slope));

    // Wet, dark rock near the waterline.
    c *= glm::mix(0.45f, 1.0f, Smoothstep(kSeaLevel - 0.5f, kSeaLevel + 1.2f, y + slope));

    c *= 0.88f + 0.24f * n2;
    if (y < kSeaLevel + 4.5f) c = ShoreColor(c, CliffDistance(x, z), p, slope);
    return glm::vec4(c, 1.0f);
}

} // namespace mv::tutorial
