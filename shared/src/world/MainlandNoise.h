#pragma once

// Noise and distances that the mainland's ground is shaped from.

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace mv::mainland {

inline float Smoothstep(float edge0, float edge1, float x)
{
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float Hash(int x, int z)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u + 977u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h) / 4294967295.0f;
}

inline float ValueNoise(float x, float z)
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

inline float Fbm(float x, float z, int octaves)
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

inline float SegmentDistance(glm::vec2 p, glm::vec2 a, glm::vec2 b)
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

} // namespace mv::mainland
