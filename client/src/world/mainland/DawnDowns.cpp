#include "world/mainland/WildsParts.h"

// The Dawn Downs: smooth chalk hills above the east coast.
namespace mv::wilds {

using namespace mainland;

namespace {

const glm::vec3 kChalkStone{0.56f, 0.55f, 0.50f};
constexpr glm::vec2 kFold{716.0f, -40.0f}; // the sheepfold
constexpr glm::vec2 kHut{704.0f, -24.0f};  // and the shepherd's hut above it

// The beacon at the top: a fire basket on a stepped plinth of chalk, the beeches round it and a bench to see it all from.
void Hilltop(PropBuilder& b)
{
    const glm::vec3 g = At(kDownTop);
    for (int i = 0; i < 3; ++i) {
        const float half = 2.3f - 0.65f * static_cast<float>(i), up = 0.42f * static_cast<float>(i);
        b.SolidBox(g + glm::vec3(0.0f, up, 0.0f), {half * 2.0f, 0.9f, half * 2.0f}, Lit(kChalkStone * (0.85f + 0.07f * static_cast<float>(i))), 0.3f);
    }
    const glm::vec3 top = g + glm::vec3(0.0f, 1.25f, 0.0f);
    const glm::vec4 iron = Lit({0.055f, 0.05f, 0.05f});
    b.Beam(top, top + glm::vec3(0.0f, 2.0f, 0.0f), 0.2f, iron);
    for (int i = 0; i < 8; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f;
        const glm::vec3 out(std::cos(a), 0.0f, std::sin(a));
        b.Beam(top + glm::vec3(0.0f, 1.9f, 0.0f) + out * 0.1f, top + glm::vec3(0.0f, 2.8f, 0.0f) + out * 0.62f, 0.07f, iron);
    }
    b.Fire(top + glm::vec3(0.0f, 2.1f, 0.0f), 0.9f, 22.0f);
    for (int i = 0; i < 11; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 11.0f + 0.4f;
        const glm::vec2 p = kDownTop + glm::vec2(std::cos(a), std::sin(a)) * b.R(15.0f, 17.5f);
        if (WildRoadDistance(p.x, p.y) > 4.0f) b.BroadleafTree(At(p, -0.1f), b.R(8.5f, 11.0f));
    }
    Bench(b, kDownTop + glm::vec2(-6.5f, -2.0f), -kPi * 0.5f); // out to sea
    Bench(b, kDownTop + glm::vec2(2.0f, -7.0f), kPi);          // and down the hill to the abbey
}

// The sun cut into the hillside: a disc within a ring, and twelve rays, laid close over the turf.
void ChalkSun(PropBuilder& b)
{
    // A point on it, `out` of the way from its middle to its edge.
    const auto on = [](float turn, float out) { return At(kChalkSun + glm::vec2(std::cos(turn), std::sin(turn)) * (out * kChalkSunRadius), 0.12f); };
    const glm::vec4 chalk = Lit({0.66f, 0.65f, 0.59f});
    const auto patch = [&](const glm::vec3& a, const glm::vec3& c, const glm::vec3& d, const glm::vec3& e) {
        b.Mesh().AddTriangle(a, d, c, chalk);
        b.Mesh().AddTriangle(a, e, d, chalk);
    };
    constexpr int kSegments = 48, kRays = 12;
    constexpr float kStep = 2.0f * kPi / kSegments;
    for (int i = 0; i < kSegments; ++i) {
        const float a = kStep * static_cast<float>(i), c = a + kStep;
        for (const glm::vec2 band : {glm::vec2(0.0f, 0.11f), {0.11f, 0.22f}, {0.22f, 0.33f}, {0.43f, 0.52f}}) {
            patch(on(a, band.x), on(c, band.x), on(c, band.y), on(a, band.y));
        }
    }
    for (int i = 0; i < kRays; ++i) { // each tapering to a point, every other one shorter
        const float a = 2.0f * kPi * static_cast<float>(i) / kRays, tip = i % 2 == 0 ? 1.0f : 0.84f;
        constexpr int kPieces = 4;
        const auto edge = [&](float t, float side) { return on(a + side * 0.11f * (1.0f - t) * 0.6f / glm::mix(0.6f, tip, t), glm::mix(0.6f, tip, t)); };
        for (int k = 0; k < kPieces; ++k) {
            const float t0 = static_cast<float>(k) / kPieces, t1 = static_cast<float>(k + 1) / kPieces;
            patch(edge(t0, -1.0f), edge(t0, 1.0f), edge(t1, 1.0f), edge(t1, -1.0f));
        }
    }
}

void Shepherd(PropBuilder& b)
{
    b.House(At(kHut), 2.6f, 5.0f, 4.2f, PropBuilder::HouseState::Intact);
    b.Woodpile(At(kHut + glm::vec2(-4.6f, 1.5f)), 1.1f);
    // The fold: a ring of dry-laid chalk, a hurdle across its gap.
    constexpr float kRing = 9.0f;
    for (int i = 0; i < 44; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 44.0f;
        if (i < 3) continue;
        const glm::vec2 p = kFold + glm::vec2(std::cos(a), std::sin(a)) * kRing;
        const float h = b.R(0.85f, 1.1f);
        b.SolidBox(At(p, h * 0.5f - 0.15f), {1.42f, h + 0.3f, 0.6f}, Lit(kChalkStone * b.R(0.72f, 0.95f)), std::atan2(std::cos(a), std::sin(a)));
    }
    b.Haystack(At(kFold + glm::vec2(-4.0f, -3.5f)));
}

} // namespace

void Downs(PropBuilder& b)
{
    Hilltop(b);
    ChalkSun(b);
    Shepherd(b);
    for (int i = 0; i < 9000; ++i) {
        const glm::vec2 p(b.R(640.0f, 945.0f), b.R(-320.0f, 270.0f));
        const float kind = b.R(0.0f, 1.0f);
        if (!Open(p, 3.0f) || WildAt(Wild::Downs, p.x, p.y) < 0.4f) continue;
        if (glm::distance(p, kChalkSun) < kChalkSunRadius + 1.5f || glm::distance(p, kFold) < 11.0f || glm::distance(p, kHut) < 7.0f || glm::distance(p, kDownTop) < 9.0f) continue;
        if (kind < 0.55f) { // poppies, cowslips and harebells in drifts
            static const glm::vec3 kDrifts[] = {{0.66f, 0.09f, 0.05f}, {0.74f, 0.62f, 0.16f}, {0.30f, 0.36f, 0.70f}};
            const float drift = 0.5f + 0.5f * std::sin(p.x * 0.05f) * std::cos(p.y * 0.043f + 1.0f);
            const glm::vec3 color = kDrifts[drift > 0.62f ? 0 : drift > 0.4f ? 1 : 2];
            for (int k = 0; k < 5; ++k) Bloom(b, p + glm::vec2(b.R(-0.9f, 0.9f), b.R(-0.9f, 0.9f)), color);
        } else if (kind < 0.565f) {
            if (Open(p, 7.0f)) b.BroadleafTree(At(p, -0.1f), b.R(3.6f, 5.2f)); // hawthorn
        } else if (kind < 0.60f) {
            const float size = b.R(0.5f, 1.6f);
            b.Mesh().AddSphere(Transform(At(p, size * 0.12f), size * glm::vec3(1.2f, 0.7f, 1.0f), b.R(0.0f, kPi)), 4, 7, Lit(kChalkStone * b.R(0.9f, 1.1f)));
            if (size > 1.2f) b.Collision().AddCylinder(p, size * 0.45f, At(p).y - 0.5f, At(p).y + size * 0.4f);
        } else {
            b.GrassTuft(At(p));
        }
    }
}

} // namespace mv::wilds
