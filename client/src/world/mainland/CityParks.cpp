#include "world/mainland/CityBuildings.h"

#include "world/mainland/CityMaterials.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

// Parks and water: fountains, benches, the bandstand, ponds, rivers and bridges.
namespace mv::city {

namespace {

constexpr float kPi = glm::pi<float>();

float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }

using parts::Frame;

} // namespace

void Fountain(PropBuilder& b, const glm::vec3& g, float radius)
{
    const glm::vec4 stone = Lit(kLimestone * 1.15f);
    const glm::vec4 water = StillWater(kWater * 1.4f);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.35f, 0.0f), {radius * 2.0f, 0.7f, radius * 2.0f}), 24, stone);
    b.Collision().AddCylinder({g.x, g.z}, radius, g.y - 0.5f, g.y + 0.8f);
    b.Mesh().AddDisc(g + glm::vec3(0.0f, 0.64f, 0.0f), radius - 0.3f, 24, water);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 1.5f, 0.0f), {0.8f, 2.4f, 0.8f}), 10, stone);
    for (const auto& [y, r] : {std::pair{1.6f, radius * 0.5f}, std::pair{2.7f, radius * 0.28f}}) {
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, y, 0.0f), {r * 2.0f, 0.25f, r * 2.0f}), 16, stone);
        b.Mesh().AddDisc(g + glm::vec3(0.0f, y + 0.14f, 0.0f), r - 0.1f, 16, water);
        // Water spilling over the rim: thin pale sheets.
        for (int i = 0; i < 6; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
            const glm::vec3 at = g + glm::vec3(std::cos(a) * r, y - 0.45f, std::sin(a) * r);
            b.Mesh().AddBox(Transform(at, {0.5f, 0.8f, 0.03f}, std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f), Glow(glm::vec3(0.35f, 0.5f, 0.6f)));
        }
    }
    b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, 3.3f, 0.0f), glm::vec3(0.55f)), 4, 8, Lit(kGold));
}

void StoneBridge(PropBuilder& b, const glm::vec3& a, const glm::vec3& c, float width, float waterLevel)
{
    const glm::vec2 dir2 = glm::normalize(glm::vec2(c.x - a.x, c.z - a.z));
    const float len = glm::distance(glm::vec2(a.x, a.z), glm::vec2(c.x, c.z));
    const float yaw = std::atan2(dir2.x, dir2.y);
    const glm::vec3 mid = (a + c) * 0.5f;
    Frame f(b, glm::vec3(mid.x, 0.0f, mid.z), yaw); // local Z along the bridge, X across
    const float deck = std::max(a.y, c.y) + 0.05f;
    const glm::vec4 stone = Lit(kLimestone * 0.92f);
    const glm::vec4 dark = Lit(kLimestone * 0.75f);
    // The deck: a slab you walk over, its top level with the road at the higher end.
    f.Solid(0.0f, deck - 0.4f, 0.0f, {width, 0.8f, len}, stone);
    // Parapets either side, with a capping.
    for (const float side : {-1.0f, 1.0f}) {
        f.Solid(side * (width * 0.5f + 0.25f), deck + 0.5f, 0.0f, {0.5f, 1.0f, len}, stone);
        f.Box(side * (width * 0.5f + 0.25f), deck + 1.05f, 0.0f, {0.7f, 0.12f, len + 0.2f}, dark);
    }
    // Under it, down to the riverbed: piers between three arches.
    const float bed = waterLevel - 1.2f;
    for (const float z : {-len * 0.18f, len * 0.18f}) {
        f.Solid(0.0f, (deck - 0.8f + bed) * 0.5f, z, {width + 1.0f, deck - 0.8f - bed, 1.6f}, dark);
        for (const float side : {-1.0f, 1.0f}) b.Mesh().AddCone(Transform(f.P(side * (width * 0.5f + 0.9f), waterLevel + 0.5f, z), {1.8f, 2.0f, 1.6f}, yaw + kPi * 0.25f), 4, dark);
    }
    for (const float side : {-1.0f, 1.0f}) {
        for (const float z : {-len * 0.36f, 0.0f, len * 0.36f}) {
            f.Box(side * (width * 0.5f + 0.02f), deck - 1.1f, z, {0.08f, 0.6f, len * 0.3f}, dark); // the arches' faces
        }
    }
    // A lamp at each end.
    for (const float z : {-len * 0.5f + 0.4f, len * 0.5f - 0.4f}) {
        b.Lantern(f.P(width * 0.5f + 0.25f, deck + 1.1f, z), 1.6f, true);
    }
}

void Bench(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.32f, 0.21f, 0.11f));
    const glm::vec4 iron = Lit(glm::vec3(0.08f, 0.08f, 0.09f));
    f.Box(0.0f, 0.45f, 0.0f, {1.8f, 0.08f, 0.5f}, wood);
    f.Box(0.0f, 0.85f, -0.24f, {1.8f, 0.5f, 0.06f}, wood);
    for (const float x : {-0.75f, 0.75f}) f.Box(x, 0.4f, 0.0f, {0.08f, 0.8f, 0.5f}, iron);
}

void Bandstand(PropBuilder& b, const glm::vec3& g)
{
    const glm::vec4 stone = Lit(kLimestone * 1.1f);
    const glm::vec4 white = Lit(glm::vec3(0.62f, 0.6f, 0.55f));
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.15f, 0.0f), {7.0f, 0.3f, 7.0f}), 8, stone);
    for (int i = 0; i < 8; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f;
        const glm::vec3 p = g + glm::vec3(std::cos(a) * 3.1f, 0.0f, std::sin(a) * 3.1f);
        b.Mesh().AddCylinder(Transform(p + glm::vec3(0.0f, 1.75f, 0.0f), {0.22f, 3.2f, 0.22f}), 6, white);
        b.Collision().AddCylinder({p.x, p.z}, 0.15f, g.y, g.y + 3.3f);
    }
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 3.45f, 0.0f), {7.4f, 0.25f, 7.4f}), 8, white);
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 4.6f, 0.0f), {7.6f, 2.2f, 7.6f}), 8, Lit(glm::vec3(0.12f, 0.3f, 0.2f)));
    b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, 5.8f, 0.0f), glm::vec3(0.35f)), 3, 6, Lit(kGold));
}

void Pond(PropBuilder& b, glm::vec2 c, float radius, float level)
{
    b.Mesh().AddDisc({c.x, level, c.y}, radius + 0.4f, 40, OpenWater(kWater));
    b.Mesh().AddDisc({c.x, level + 0.004f, c.y}, radius * 0.6f, 28, OpenWater(kWater * 0.7f));
    for (int i = 0; i < 14; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(radius * 0.4f, radius * 0.9f);
        b.Mesh().AddDisc({c.x + std::cos(a) * d, level + 0.01f, c.y + std::sin(a) * d}, b.R(0.25f, 0.5f), 7, Lit(glm::vec3(0.07f, 0.16f, 0.05f)));
        if (b.Chance(0.3f)) b.Mesh().AddSphere(Transform({c.x + std::cos(a) * d + 0.1f, level + 0.06f, c.y + std::sin(a) * d}, glm::vec3(0.16f, 0.1f, 0.16f)), 3, 5, Lit(glm::vec3(0.7f, 0.5f, 0.6f)));
    }
    for (int i = 0; i < 60; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = radius + b.R(-0.4f, 0.8f);
        const glm::vec3 base(c.x + std::cos(a) * d, level - 0.3f, c.y + std::sin(a) * d);
        b.Beam(base, base + glm::vec3(b.R(-0.15f, 0.15f), b.R(0.9f, 1.6f), b.R(-0.15f, 0.15f)), 0.04f, Lit(glm::vec3(0.18f, 0.22f, 0.08f)));
    }
}

void River(PropBuilder& b, const glm::vec2* points, int count, float halfWidth, float level)
{
    const glm::vec4 water = OpenWater(kWater);
    const glm::vec4 foam = Glow(glm::vec3(0.45f, 0.55f, 0.6f));
    // The water in strips, each a little wider than the channel so the banks hide its edges. It stops where the land does.
    float fall = -1.0f;
    glm::vec2 fallAt{0.0f}, fallDir{0.0f};
    for (int i = 0; i + 1 < count; ++i) {
        const glm::vec2 a = points[i], c = points[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 dir = (c - a) / len, side(-dir.y, dir.x);
        for (float t = 0.0f; t < len; t += 2.0f) {
            const glm::vec2 p = a + dir * (t + 1.0f);
            if (mainland::HeadlandCoastDistance(p.x, p.y) < 4.0f) {
                if (fall < 0.0f) {
                    fall = 1.0f;
                    fallAt = p;
                    fallDir = dir;
                }
                break;
            }
            b.Mesh().AddBox(Transform({p.x, level - 0.02f, p.y}, {(halfWidth + 1.0f) * 2.0f, 0.04f, 2.3f}, std::atan2(dir.x, dir.y)), water);
            if (b.Chance(0.25f)) {
                const glm::vec2 q = p + side * b.R(-halfWidth * 0.7f, halfWidth * 0.7f);
                b.Mesh().AddBox(Transform({q.x, level + 0.01f, q.y}, {0.06f, 0.01f, b.R(0.6f, 1.6f)}, std::atan2(dir.x, dir.y)), foam);
            }
            // Reeds along both banks, now and then.
            for (const float s : {-1.0f, 1.0f}) {
                if (!b.Chance(0.5f)) continue;
                const glm::vec2 r = p + side * s * (halfWidth + b.R(-0.5f, 1.2f));
                const glm::vec3 base(r.x, Ground(r.x, r.y) - 0.2f, r.y);
                for (int k = 0; k < 3; ++k) b.Beam(base, base + glm::vec3(b.R(-0.2f, 0.2f), b.R(0.8f, 1.7f), b.R(-0.2f, 0.2f)), 0.04f, Lit(glm::vec3(0.18f, 0.22f, 0.08f) * b.R(0.8f, 1.3f)));
            }
        }
        if (fall > 0.0f) break;
    }
    // The spring pool at the source.
    b.Mesh().AddDisc({points[0].x, level - 0.02f, points[0].y}, halfWidth + 3.5f, 28, water);
    // Where the land ends it runs on down across the beach, spreading and breaking up as it goes, into the sea.
    if (fall > 0.0f) {
        const float yaw = std::atan2(fallDir.x, fallDir.y);
        const float sea = tutorial::kSeaLevel;
        const auto surface = [&](float t) {
            const glm::vec2 p = fallAt + fallDir * t;
            return std::min(level - 0.02f, std::max(Ground(p.x, p.y) + 0.45f, sea - 0.05f));
        };
        float along = -1.2f, from = level - 0.02f;
        while (along < 70.0f && from > sea) {
            const float to = std::min(from, surface(along + 1.5f));
            const glm::vec2 p = fallAt + fallDir * (along + 0.75f);
            const float drop = from - to;
            const float width = (halfWidth + 1.0f) * 2.0f + std::max(along, 0.0f) * 0.12f;
            b.Mesh().AddBox(Transform({p.x, (from + to) * 0.5f - 0.02f, p.y}, {width, 0.04f, std::sqrt(1.5f * 1.5f + drop * drop) + 0.15f}, yaw, std::atan2(drop, 1.5f)), water);
            // White where it tumbles, by its own numbers: nothing else moves.
            if (drop > 0.25f) {
                for (int k = 0; k < 4; ++k) {
                    const float side = std::sin(along * 7.3f + static_cast<float>(k) * 2.1f) * halfWidth * 0.75f;
                    const glm::vec2 q = p + glm::vec2(-fallDir.y, fallDir.x) * side;
                    b.Mesh().AddBox(Transform({q.x, (from + to) * 0.5f + 0.02f, q.y}, {0.12f + 0.06f * static_cast<float>(k), 0.02f, 1.1f}, yaw, std::atan2(drop, 1.5f)), foam);
                }
            }
            from = to;
            along += 1.5f;
        }
        for (int k = 0; k < 50; ++k) b.R(0.0f, 1.0f); // as many random numbers as the waterfall here once took, so all built after stays put
    }
}

} // namespace mv::city
