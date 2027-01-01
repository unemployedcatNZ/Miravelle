#pragma once

// Helpers shared by the builders of the wild country.

#include "world/mainland/Wilds.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandWilds.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/glm.hpp>

#include <cmath>

namespace mv::wilds {

using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;

inline glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }

// Somewhere new to grow things: off the old headlands (which have their own), on dry land, and clear of the roads.
inline bool Open(glm::vec2 p, float road, float shore = 7.0f)
{
    using namespace mainland;
    return HeadlandCoastDistance(p.x, p.y) < 6.0f && CoastDistance(p.x, p.y) > shore && WildRoadDistance(p.x, p.y) > road;
}

// A random point within `radius` of `center`, spread evenly.
inline glm::vec2 Around(PropBuilder& b, glm::vec2 center, float radius)
{
    const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * radius;
    return center + glm::vec2(std::cos(a), std::sin(a)) * d;
}

// A flower: a stalk and a head of this colour.
inline void Bloom(PropBuilder& b, glm::vec2 p, const glm::vec3& color)
{
    const float h = b.R(0.2f, 0.42f);
    const glm::vec3 foot = At(p);
    b.Mesh().AddBox(foot + glm::vec3(0.0f, h * 0.5f, 0.0f), {0.03f, h, 0.03f}, Lit({0.07f, 0.14f, 0.03f}));
    b.Mesh().AddCone(Transform(foot + glm::vec3(0.0f, h, 0.0f), {0.17f, 0.12f, 0.17f}, 0.0f, kPi), 6, Lit(color * b.R(0.85f, 1.15f)));
}

// A bench: a plank on two stones, its back to -Z.
inline void Bench(PropBuilder& b, glm::vec2 p, float yaw)
{
    const Frame f(b, At(p), yaw);
    f.Solid(0.0f, 0.45f, 0.0f, {2.2f, 0.13f, 0.55f}, b.WoodColor(0.05f));
    for (const float s : {-1.0f, 1.0f}) f.Box(s * 0.8f, 0.18f, 0.0f, {0.32f, 0.5f, 0.45f}, b.StoneColor(0.0f));
}

// Calls place(where, unit vector along the road, which one) every `step` metres along a road.
template <std::size_t N, typename F>
void AlongRoad(const glm::vec2 (&points)[N], float first, float step, const F& place)
{
    float next = first;
    int index = 0;
    for (std::size_t i = 0; i + 1 < N; ++i) {
        const float len = glm::distance(points[i], points[i + 1]);
        const glm::vec2 dir = (points[i + 1] - points[i]) / len;
        for (; next < len; next += step) place(points[i] + dir * next, dir, index++);
        next -= len;
    }
}

} // namespace mv::wilds
