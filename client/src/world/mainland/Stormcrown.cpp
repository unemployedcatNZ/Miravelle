#include "world/mainland/WildsParts.h"

// The Stormcrown: snow-capped mountains, and the stair up to the lookout between the two highest.
namespace mv::wilds {

using namespace mainland;

namespace {

const glm::vec3 kGranite{0.27f, 0.27f, 0.285f};

// A cairn: flat stones piled up by everyone who's passed.
void Cairn(PropBuilder& b, glm::vec2 p, float height)
{
    const glm::vec3 g = At(p, -0.1f);
    const int stones = static_cast<int>(height / 0.24f);
    for (int i = 0; i < stones; ++i) {
        const float w = (1.15f - 0.8f * static_cast<float>(i) / static_cast<float>(stones)) * height * 0.62f;
        b.Mesh().AddSphere(Transform(g + glm::vec3(b.R(-0.05f, 0.05f), 0.24f * (static_cast<float>(i) + 0.5f), b.R(-0.05f, 0.05f)), {w, 0.36f, w * b.R(0.8f, 1.0f)}, b.R(0.0f, kPi)), 3, 7, Lit(kGranite * b.R(0.85f, 1.2f)));
    }
    b.Collision().AddCylinder(p, height * 0.3f, g.y - 0.3f, g.y + height);
}

// The lookout: benches either way, and lines of bright flags snapping between two poles.
void Lookout(PropBuilder& b)
{
    Cairn(b, kLookout + glm::vec2(0.0f, 5.5f), 2.2f);
    Bench(b, kLookout + glm::vec2(4.5f, -4.0f), kPi); // south, over the theatre
    Bench(b, kLookout + glm::vec2(-4.5f, 6.5f), 0.0f); // north, to the castle
    const glm::vec3 from = At(kLookout + glm::vec2(-7.5f, 1.0f)), to = At(kLookout + glm::vec2(7.5f, 1.5f));
    for (const glm::vec3& g : {from, to}) {
        b.Beam(g - glm::vec3(0.0f, 0.5f, 0.0f), g + glm::vec3(0.0f, 5.0f, 0.0f), 0.16f, b.WoodColor(0.1f));
        b.Collision().AddCylinder({g.x, g.z}, 0.14f, g.y - 0.5f, g.y + 5.0f);
    }
    static const glm::vec3 kFlags[] = {{0.10f, 0.20f, 0.52f}, {0.60f, 0.56f, 0.48f}, {0.52f, 0.07f, 0.06f}, {0.10f, 0.30f, 0.13f}, {0.60f, 0.42f, 0.07f}};
    constexpr int kCount = 15;
    const auto cord = [&](float t) { return glm::mix(from, to, t) + glm::vec3(0.0f, 4.85f - 1.1f * std::sin(t * kPi), 0.0f); };
    for (int i = 0; i < kCount; ++i) {
        const float t0 = static_cast<float>(i) / kCount, t1 = static_cast<float>(i + 1) / kCount;
        b.Beam(cord(t0), cord(t1), 0.03f, Lit({0.12f, 0.10f, 0.07f}));
        const glm::vec3 a = cord(t0 + 0.012f), c = cord(t1 - 0.012f), blow(0.0f, 0.0f, b.R(0.12f, 0.35f));
        const glm::vec4 color = Lit(kFlags[i % 5]);
        b.Mesh().AddCloth(4, 4, [&](float u, float v) { return glm::mix(a, c, u) + v * (blow + glm::vec3(0.0f, -0.62f, 0.0f)) + glm::vec3(0.0f, 0.0f, 0.06f * v * std::sin(u * 6.0f)); }, color, Lit(glm::vec3(color) * 0.75f));
    }
}

} // namespace

void Stormcrown(PropBuilder& b)
{
    Lookout(b);
    AlongRoad(kStormcrownStair, 30.0f, 38.0f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        const glm::vec2 side = glm::vec2(-dir.y, dir.x) * (i % 2 == 0 ? 3.8f : -3.8f);
        if (glm::distance(p, kLookout) > 14.0f) Cairn(b, p + side, b.R(1.1f, 1.7f));
    });
    for (int i = 0; i < 5200; ++i) {
        const glm::vec2 p(b.R(1535.0f, 1945.0f), b.R(-650.0f, -330.0f));
        const float kind = b.R(0.0f, 1.0f);
        if (WildAt(Wild::Stormcrown, p.x, p.y) < 0.3f || !Open(p, 6.0f, 9.0f) || glm::distance(p, kLookout) < 13.0f) continue;
        const float y = At(p).y, steep = std::abs(At(p + glm::vec2(1.5f, 0.0f)).y - y) + std::abs(At(p + glm::vec2(0.0f, 1.5f)).y - y);
        if (kind < 0.5f) { // firs, smaller and fewer with height
            const float line = glm::smoothstep(40.0f, 12.0f, y);
            if (steep < 2.6f && b.Chance(line * 0.9f)) b.PineTree(At(p, -0.2f), b.R(6.0f, 9.0f) + 5.0f * line);
        } else if (kind < 0.72f) {
            const float size = b.R(0.7f, 3.0f);
            if (steep > 2.8f) continue;
            const float sunk = size * (0.1f - 0.2f * steep); // deeper on a slope, so none hangs out of it
            b.Mesh().AddSphere(Transform(At(p, sunk), size * glm::vec3(1.1f, 0.8f, 1.0f), b.R(0.0f, kPi), b.R(-0.3f, 0.3f)), 4, 7, Lit(kGranite * b.R(0.8f, 1.15f)));
            if (size > 1.2f) b.Collision().AddCylinder(p, size * 0.46f, y - 0.6f, y + sunk + size * 0.35f);
        } else if (y < 20.0f) {
            b.GrassTuft(At(p));
        }
    }
}

} // namespace mv::wilds
