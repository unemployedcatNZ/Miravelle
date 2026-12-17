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

} // namespace

float CoastDistance(float x, float z)
{
    const glm::vec2 d = glm::vec2(x, z) - kCenter;
    const float r = glm::length(d);
    const glm::vec2 dir = r > 0.01f ? d / r : glm::vec2(1.0f, 0.0f);
    const float coast = kLandRadius + (Fbm(dir.x * 2.2f + 40.0f, dir.y * 2.2f, 3) - 0.5f) * 60.0f;
    return coast - r;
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
    return best;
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
    // Cliffs down to the sea.
    const float coast = CoastDistance(x, z);
    h = glm::mix(h, tutorial::kSeaLevel - 10.0f, Smoothstep(-2.0f, 12.0f, -coast));
    h += (1.0f - Smoothstep(0.0f, 10.0f, coast)) * Smoothstep(-2.0f, 0.0f, coast) * (Fbm(x * 0.2f, z * 0.2f, 2) - 0.5f) * 3.0f;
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
    // The city's streets: worn grey cobbles.
    const float street = 1.0f - Smoothstep(2.6f, 3.6f, StreetDistance(p.x, p.z));
    if (glm::distance(glm::vec2(p.x, p.z), kCity) < kWallRadius + 30.0f) c = glm::mix(c, glm::vec3(0.25f, 0.24f, 0.22f) * (0.8f + 0.35f * n2), street);
    // The path: packed earth and pale gravel.
    const float path = 1.0f - Smoothstep(1.6f, 2.8f, std::min(PathDistance(p.x, p.z), VillageRoadDistance(p.x, p.z) - 0.6f));
    c = glm::mix(c, glm::vec3(0.28f, 0.22f, 0.14f) * (0.85f + 0.3f * n2), path);
    // Bare rock where it's steep: the sea cliffs.
    c = glm::mix(c, glm::vec3(0.30f, 0.28f, 0.25f) * (0.8f + 0.3f * n1), Smoothstep(0.35f, 0.6f, slope));
    // Sand and shingle at the foot of the cliffs.
    if (p.y < tutorial::kSeaLevel + 4.0f) c = glm::vec3(0.32f, 0.29f, 0.22f);
    return glm::vec4(c, 1.0f);
}

} // namespace mv::mainland
