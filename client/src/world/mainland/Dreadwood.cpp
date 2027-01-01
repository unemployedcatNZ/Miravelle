#include "world/mainland/Whisperwood.h"

#include "world/mainland/Wilds.h"
#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kFogGlow{0.55f, 0.6f, 0.7f};

// One of the Dreadwood's trees: a black, crooked trunk that bends as it climbs, gnarled boughs, and thin, ragged
// crowns of dark leaves the colour of a bruise.
void GnarledTree(PropBuilder& b, glm::vec2 p)
{
    const glm::vec3 g = At(p, -0.3f);
    const float h = b.R(8.0f, 14.0f), r = b.R(0.35f, 0.6f);
    const glm::vec4 bark = Lit(glm::vec3(0.055f, 0.045f, 0.045f) * b.R(0.8f, 1.3f));
    glm::vec3 a = g, lean(b.R(-1.0f, 1.0f), 0.0f, b.R(-1.0f, 1.0f));
    for (int i = 0; i < 3; ++i) { // the trunk, in crooked lengths
        const glm::vec3 c = a + glm::vec3(0.0f, h / 3.0f, 0.0f) + lean * b.R(0.3f, 0.8f);
        b.Log(a, c, r * (1.0f - 0.22f * static_cast<float>(i)), bark, 6);
        lean = glm::vec3(-lean.z, 0.0f, lean.x) * 0.8f + glm::vec3(b.R(-0.4f, 0.4f), 0.0f, b.R(-0.4f, 0.4f));
        a = c;
    }
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 0.6f, 0.0f), {r * 4.0f, 1.2f, r * 4.0f}), 7, bark); // roots
    b.Collision().AddCylinder(p, r + 0.15f, g.y - 0.5f, g.y + h);
    const glm::vec4 leaf = Lit(glm::mix(glm::vec3(0.05f, 0.04f, 0.06f), glm::vec3(0.06f, 0.07f, 0.05f), b.R(0.0f, 1.0f)));
    const int boughs = 3 + static_cast<int>(b.R(0.0f, 2.99f));
    for (int i = 0; i < boughs; ++i) {
        const glm::vec3 from = glm::mix(g, a, b.R(0.5f, 0.95f));
        const float ba = b.R(0.0f, 2.0f * kPi), bl = b.R(2.0f, 4.0f);
        const glm::vec3 end = from + glm::vec3(std::cos(ba) * bl, b.R(0.5f, 2.0f), std::sin(ba) * bl);
        b.Log(from, end, r * 0.35f, bark, 5);
        // A ragged clump of leaves at its end: two or three lumps, not one.
        for (int k = 0; k < 2 + static_cast<int>(b.R(0.0f, 1.99f)); ++k) {
            const float s = b.R(1.4f, 2.4f);
            const glm::vec3 c = end + glm::vec3(b.R(-1.0f, 1.0f), b.R(-0.3f, 0.8f), b.R(-1.0f, 1.0f));
            Crown(b, Transform(c, glm::vec3(s, s * b.R(0.7f, 0.9f), s), b.R(0.0f, kPi)), leaf);
        }
        if (b.Chance(0.35f)) { // grey moss trailing from it
            b.Mesh().AddBox(Transform(end - glm::vec3(0.0f, 1.0f, 0.0f), {0.05f, b.R(0.8f, 1.8f), 0.05f}), Lit(glm::vec3(0.16f, 0.17f, 0.15f)));
        }
    }
    for (int k = 0; k < 3; ++k) {
        const float s = b.R(2.0f, 3.0f);
        const glm::vec3 c = a + glm::vec3(b.R(-1.5f, 1.5f), b.R(0.3f, 1.6f), b.R(-1.5f, 1.5f));
        Crown(b, Transform(c, glm::vec3(s, s * 0.8f, s), b.R(0.0f, kPi)), leaf);
    }
}

} // namespace

void Dreadwood(PropBuilder& b)
{
    const auto clearOfTown = [](glm::vec2 p, float margin) {
        return glm::distance(p, kDreadmere) > kDreadmereRadius + margin && glm::distance(p, kDreadmereHall) > 26.0f + margin;
    };
    const float reach = kDreadwoodRadius + 40.0f;

    // The trees, close-set: black twisted trees, tall dark pines, and dead ones standing bare among them.
    for (int i = 0; i < 16000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * reach;
        const glm::vec2 p = kDreadwood + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float dread = DreadwoodAt(p.x, p.y);
        if (dread < 0.25f || !b.Chance(0.3f * dread) || MoorCoastDistance(p.x, p.y) < 7.0f) continue;
        if (TrailDistance(p.x, p.y) < 5.0f || !clearOfTown(p, 4.0f)) continue;
        const auto grow = [&] {
            const float kind = b.R(0.0f, 1.0f);
            if (kind < 0.35f) {
                GnarledTree(b, p);
            } else if (kind < 0.75f) {
                b.PineTree(At(p), b.R(12.0f, 22.0f));
            } else {
                b.DeadTree(At(p));
            }
        };
        if (wilds::Clears(p, 2.0f)) b.Hidden(grow); // cleared for the roads laid since, everything else left where it was
        else grow();
    }
    // The floor: thorny undergrowth, grey stones, fallen trunks, pale toadstools, fog lying in the hollows, lone graves
    // with no names, and now and then a pair of eyes glinting red in the dark.
    for (int i = 0; i < 7000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * reach;
        const glm::vec2 p = kDreadwood + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float dread = DreadwoodAt(p.x, p.y);
        if (dread < 0.3f || MoorCoastDistance(p.x, p.y) < 5.0f) continue;
        const float trail = TrailDistance(p.x, p.y);
        const auto litter = [&] {
            const float roll = b.R(0.0f, 1.0f);
            if (roll < 0.4f) {
                if (trail > 3.0f) b.Bush(At(p), b.R(0.5f, 1.3f));
            } else if (roll < 0.52f) {
                if (trail > 4.0f) b.Rock(At(p, 0.2f), b.R(0.5f, 1.8f), 0.3f, true);
            } else if (roll < 0.56f) {
                if (trail > 6.0f) {
                    const float yaw = b.R(0.0f, kPi);
                    const glm::vec2 e = p + glm::vec2(std::cos(yaw), std::sin(yaw)) * b.R(4.0f, 9.0f);
                    if (TrailDistance(e.x, e.y) > 4.0f) b.Log(At(p, 0.35f), At(e, 0.35f), b.R(0.3f, 0.5f), Lit(glm::vec3(0.07f, 0.06f, 0.055f)), 7);
                }
            } else if (roll < 0.68f) {
                if (trail > 2.5f) { // pale toadstools
                    for (int k = 0; k < 3; ++k) {
                        const glm::vec3 g = At(p + glm::vec2(b.R(-0.5f, 0.5f), b.R(-0.5f, 0.5f)));
                        const float h = b.R(0.1f, 0.35f);
                        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, h * 0.5f, 0.0f), {0.06f, h, 0.06f}), 5, Lit(glm::vec3(0.5f, 0.48f, 0.42f)));
                        b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, h, 0.0f), {0.3f, 0.12f, 0.3f}), 3, 6, Glow(glm::vec3(0.45f, 0.55f, 0.35f) * 0.5f));
                    }
                }
            } else if (roll < 0.8f) {
                // Fog: low, faint banks of grey drifting between the trunks.
                b.Mesh().AddSphere(Transform(At(p, b.R(0.2f, 0.8f)), glm::vec3(b.R(2.0f, 4.0f), b.R(0.25f, 0.5f), b.R(2.0f, 4.0f)), b.R(0.0f, kPi)), 3, 7,
                    Glow(kFogGlow * 0.09f));
            } else if (roll < 0.82f) {
                if (trail > 8.0f) { // eyes in the dark
                    const float yaw = b.R(0.0f, 2.0f * kPi);
                    const glm::vec2 side(std::cos(yaw) * 0.14f, std::sin(yaw) * 0.14f);
                    const float y = b.R(0.5f, 1.4f);
                    for (const float s : {-1.0f, 1.0f}) b.Mesh().AddSphere(Transform(At(p + side * s, y), glm::vec3(0.06f)), 3, 5, Glow(glm::vec3(2.4f, 0.2f, 0.1f)));
                }
            } else if (roll < 0.835f) {
                if (trail > 5.0f) b.Gravestone(At(p, -0.1f), b.R(0.0f, 2.0f * kPi));
            } else {
                b.GrassTuft(At(p));
            }
        };
        if (wilds::Clears(p, 1.0f)) b.Hidden(litter);
        else litter();
    }
    // Along the trail down from the farm: old lamp posts, few of them still lit, and dead stumps by the way.
    float along = 0.0f;
    int lamp = 0;
    for (std::size_t i = 0; i + 1 < std::size(kSouthTrail); ++i) {
        const glm::vec2 a = kSouthTrail[i], c = kSouthTrail[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 dir = (c - a) / len, across(dir.y, -dir.x);
        for (float t = 0.0f; t < len; t += 1.0f) {
            const float d = along + t;
            if (d < 30.0f || std::fmod(d, 26.0f) >= 1.0f) continue;
            const glm::vec2 p = a + dir * t;
            if (!clearOfTown(p, 2.0f)) continue;
            const float side = lamp % 2 == 0 ? 1.0f : -1.0f;
            if (lamp++ % 3 != 2) {
                GloomLamp(b, p + across * (3.4f * side), lamp % 3 == 1);
            } else {
                b.Log(At(p + across * (3.8f * side), -0.2f), At(p + across * (3.8f * side), b.R(0.8f, 1.8f)), b.R(0.25f, 0.4f), Lit(glm::vec3(0.06f)), 6);
            }
        }
        along += len;
    }
}

} // namespace mv::wood
