#include "miravelle/shared/world/MainlandWilds.h"

#include "miravelle/shared/world/TutorialTerrain.h"
#include "MainlandNoise.h"

#include <algorithm>
#include <cmath>

// The colours of the wild country's ground.
namespace mv::mainland {

namespace {

// Two noises every country's ground is shaded from: one broad, one fine.
struct Shade {
    float broad, fine;
    explicit Shade(const glm::vec3& p) : broad(Fbm(p.x * 0.04f, p.z * 0.04f, 3)), fine(Fbm(p.x * 0.35f + 40.0f, p.z * 0.35f, 2)) {}
    glm::vec3 Blend(const glm::vec3& dark, const glm::vec3& light) const { return glm::mix(dark, light, broad) * (0.8f + 0.4f * fine); }
};

const glm::vec3 kChalk{0.62f, 0.61f, 0.55f};

glm::vec3 Downs(const Shade& s, float slope)
{
    glm::vec3 turf = s.Blend({0.10f, 0.17f, 0.04f}, {0.25f, 0.27f, 0.08f});
    if (s.fine > 0.66f) turf = glm::mix(turf, s.broad > 0.5f ? glm::vec3(0.42f, 0.09f, 0.05f) : glm::vec3(0.40f, 0.36f, 0.14f), (s.fine - 0.66f) * 2.2f); // poppies, cowslips
    return glm::mix(turf, kChalk, Smoothstep(0.13f, 0.26f, slope + (s.fine - 0.5f) * 0.1f) * 0.85f); // chalk where it's steep
}

glm::vec3 Redstone(const Shade& s, const glm::vec3& p)
{
    // Red sand on the floor; the mesas' tops paler, with a little dry scrub.
    glm::vec3 sand = s.Blend({0.34f, 0.15f, 0.07f}, {0.48f, 0.25f, 0.12f});
    if (p.y > 11.0f) sand = glm::mix(sand, glm::vec3(0.27f, 0.22f, 0.10f), 0.45f * s.broad + 0.2f);
    return sand;
}

glm::vec3 Springs(const Shade& s, glm::vec2 p)
{
    glm::vec3 stone = s.Blend({0.46f, 0.42f, 0.34f}, {0.62f, 0.57f, 0.47f});
    float off = 1e9f;
    for (const Pool& pool : kPools) off = std::min(off, glm::distance(p, pool.center) - pool.radius);
    off += (s.fine - 0.5f) * 1.5f;
    // Rings of colour about each pool: rust, amber, then bare pale stone; turquoise under the water.
    const float rust = Smoothstep(4.6f, 2.6f, off), amber = Smoothstep(2.4f, 1.0f, off);
    stone = glm::mix(stone, glm::vec3(0.44f, 0.20f, 0.08f), rust * 0.75f);
    stone = glm::mix(stone, glm::vec3(0.55f, 0.40f, 0.12f), amber * 0.85f);
    return glm::mix(stone, glm::vec3(0.16f, 0.50f, 0.50f), Smoothstep(0.1f, -1.0f, off));
}

glm::vec3 Stormcrown(const glm::vec3& grass, const Shade& s, const glm::vec3& p, float slope)
{
    const glm::vec3 scree = s.Blend({0.17f, 0.17f, 0.17f}, {0.30f, 0.29f, 0.28f});
    const glm::vec3 c = glm::mix(grass * 0.85f, scree, Smoothstep(9.0f, 26.0f, p.y + slope * 14.0f + (s.broad - 0.5f) * 16.0f));
    return glm::mix(c, glm::vec3(0.72f, 0.76f, 0.82f) * (0.94f + 0.1f * s.fine), Smoothstep(47.0f, 56.0f, p.y - slope * 16.0f + (s.broad - 0.5f) * 22.0f));
}

glm::vec3 Vale(const glm::vec3& grass, const Shade& s, glm::vec2 p)
{
    glm::vec2 row(0.0f);
    const int field = ValeFieldAt(p.x, p.y, &row);
    const float ridge = 0.5f + 0.5f * std::cos((row.y - kValeFirstRow) * 6.2831853f / kValeRow);
    switch (field) {
    case 1: return glm::mix(glm::vec3(0.16f, 0.13f, 0.08f), glm::vec3(0.22f, 0.13f, 0.34f), ridge) * (0.85f + 0.3f * s.fine);
    case 2: return glm::mix(glm::vec3(0.15f, 0.11f, 0.06f), glm::vec3(0.16f, 0.20f, 0.05f), ridge) * (0.85f + 0.3f * s.fine);
    default: break;
    }
    const float yard = glm::distance(p, kLavenderFarm);
    return glm::mix(grass, glm::vec3(0.30f, 0.25f, 0.17f) * (0.8f + 0.35f * s.fine), 1.0f - Smoothstep(kLavenderYard - 7.0f, kLavenderYard - 1.0f, yard + (s.broad - 0.5f) * 8.0f));
}

} // namespace

glm::vec3 WildsColor(glm::vec3 c, const glm::vec3& p, float slope)
{
    const glm::vec2 xz(p.x, p.z);
    const Shade s(p);
    if (HeadlandCoastDistance(p.x, p.z) < 6.0f) {
        const auto lay = [&](Wild wild, auto&& ground) {
            if (const float at = WildAt(wild, p.x, p.z); at > 0.0f) c = glm::mix(c, ground(), at);
        };
        lay(Wild::Silvermere, [&] { // rich water meadow, buttercups in drifts
            glm::vec3 meadow = s.Blend({0.05f, 0.16f, 0.035f}, {0.15f, 0.26f, 0.055f});
            return s.broad > 0.48f && s.fine > 0.58f ? glm::mix(meadow, glm::vec3(0.48f, 0.40f, 0.06f), (s.fine - 0.58f) * 2.0f) : meadow;
        });
        lay(Wild::Downs, [&] { return Downs(s, slope); });
        lay(Wild::Emberwood, [&] { // fallen leaves
            const glm::vec3 leaves = s.Blend({0.17f, 0.085f, 0.03f}, {0.30f, 0.15f, 0.04f});
            return s.fine > 0.55f ? glm::mix(leaves, glm::vec3(0.40f, 0.10f, 0.03f), (s.fine - 0.55f) * 2.0f) : leaves;
        });
        lay(Wild::Redstone, [&] { return Redstone(s, p); });
        lay(Wild::Lavender, [&] { return Vale(c, s, xz); });
        lay(Wild::Stormcrown, [&] { return Stormcrown(c, s, p, slope); });
        lay(Wild::Springs, [&] { return Springs(s, xz); });
        // The Toadstool Ring: violet and teal moss.
        const float dell = 1.0f - Smoothstep(kToadstoolRadius * 0.7f, kToadstoolRadius + 16.0f, glm::distance(xz, kToadstools) + (s.broad - 0.5f) * 20.0f);
        if (dell > 0.0f) c = glm::mix(c, glm::mix(s.Blend({0.05f, 0.11f, 0.08f}, {0.11f, 0.20f, 0.11f}), glm::vec3(0.20f, 0.09f, 0.24f), Smoothstep(0.52f, 0.7f, s.fine)), dell);
        // The basalt's ground, cinder-dark.
        const float organ = 1.0f - Smoothstep(24.0f, 60.0f, glm::length((xz - kOrgan) * glm::vec2(1.4f, 0.6f)) + (s.broad - 0.5f) * 20.0f);
        if (organ > 0.0f) c = glm::mix(c, s.Blend({0.06f, 0.065f, 0.07f}, {0.12f, 0.13f, 0.11f}), organ * 0.85f);
    }
    // The roads: beaten earth, taking a little of their colour from the country they cross.
    const float road = (1.0f - Smoothstep(1.8f, 3.1f, WildRoadDistance(p.x, p.z) + (s.fine - 0.5f) * 1.3f)) *
                       Smoothstep(kDreadmereRadius - 14.0f, kDreadmereRadius - 8.0f, glm::distance(xz, kDreadmere));
    return glm::mix(c, glm::mix(glm::vec3(0.30f, 0.235f, 0.155f) * (0.78f + 0.4f * s.fine), c, 0.18f), road * 0.92f);
}

glm::vec3 WildsRock(const glm::vec3& rock, const glm::vec3& p)
{
    glm::vec3 c = rock;
    if (const float red = WildAt(Wild::Redstone, p.x, p.z); red > 0.0f) {
        // Banded, layer on layer.
        const float band = 0.5f + 0.5f * std::sin(p.y * 2.3f + Fbm(p.x * 0.03f, p.z * 0.03f, 2) * 5.0f);
        c = glm::mix(c, glm::mix(glm::vec3(0.30f, 0.11f, 0.055f), glm::vec3(0.54f, 0.29f, 0.15f), band), red);
    }
    if (const float downs = WildAt(Wild::Downs, p.x, p.z); downs > 0.0f) c = glm::mix(c, kChalk, downs);
    if (const float springs = WildAt(Wild::Springs, p.x, p.z); springs > 0.0f) c = glm::mix(c, glm::vec3(0.55f, 0.50f, 0.41f), springs);
    if (const float storm = WildAt(Wild::Stormcrown, p.x, p.z); storm > 0.0f) {
        const float snow = Smoothstep(58.0f, 74.0f, p.y);
        c = glm::mix(c, glm::mix(glm::vec3(0.20f, 0.20f, 0.215f), glm::vec3(0.66f, 0.70f, 0.77f), snow), storm);
    }
    return c;
}

} // namespace mv::mainland
