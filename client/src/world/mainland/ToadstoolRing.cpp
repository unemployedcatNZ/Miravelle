#include "world/mainland/WildsParts.h"

// The Toadstool Ring: a dell of toadstools as big as houses.
namespace mv::wilds {

using namespace mainland;

namespace {

// A toadstool: a stout stem, a spotted cap, and gills glowing softly beneath it.
void Toadstool(PropBuilder& b, glm::vec2 p, float height, const glm::vec3& cap, const glm::vec3& glow, bool light)
{
    const glm::vec3 g = At(p, -0.2f);
    const float wide = height * b.R(0.85f, 1.1f), stem = height * 0.15f;
    const glm::vec3 top = g + glm::vec3(b.R(-0.06f, 0.06f) * height, height * 0.8f, b.R(-0.06f, 0.06f) * height);
    b.Mesh().AddTaper(PropBuilder::Between(g, top, stem * 2.0f, stem * 2.0f), 12, 0.62f, Lit({0.50f, 0.46f, 0.38f}));
    b.Mesh().AddTaper(Transform(glm::mix(g, top, 0.7f), {stem * 3.0f, height * 0.05f, stem * 3.0f}), 12, 0.5f, Lit({0.56f, 0.52f, 0.43f})); // the ring round it
    b.Mesh().AddTaper(Transform(top + glm::vec3(0.0f, height * 0.01f, 0.0f), {wide * 0.35f, height * 0.09f, wide * 0.35f}), 16, 2.4f, Glow(glow * 0.35f));
    b.Mesh().AddSmoothSphere(Transform(top + glm::vec3(0.0f, height * 0.08f, 0.0f), {wide, height * 0.42f, wide}), 9, 18, Lit(cap));
    b.Mesh().AddDisc(top + glm::vec3(0.0f, height * 0.06f, 0.0f), wide * 0.49f, 18, Lit(cap * 0.5f));
    for (int i = 0; i < 9; ++i) { // spots, sitting on the cap's curve
        const float a = b.R(0.0f, 2.0f * kPi), out = b.R(0.05f, 0.85f), r = wide * 0.5f;
        const glm::vec3 at = top + glm::vec3(std::cos(a) * r * out, height * (0.08f + 0.21f * std::sqrt(1.0f - out * out)), std::sin(a) * r * out);
        const float size = wide * b.R(0.07f, 0.13f);
        b.Mesh().AddSmoothSphere(Transform(at, {size, size * 0.45f, size}), 4, 8, Lit({0.62f, 0.58f, 0.49f}));
    }
    b.Collision().AddCylinder(p, stem + 0.1f, g.y - 0.3f, g.y + height * 0.8f);
    if (light) b.ColorLight(top - glm::vec3(0.0f, height * 0.15f, 0.0f), glow * 0.8f, 13.0f);
}

} // namespace

void Toadstools(PropBuilder& b)
{
    static const glm::vec3 kCaps[] = {{0.46f, 0.06f, 0.045f}, {0.30f, 0.10f, 0.36f}, {0.07f, 0.27f, 0.30f}, {0.52f, 0.23f, 0.05f}};
    static const glm::vec3 kGlows[] = {{1.4f, 0.8f, 0.5f}, {1.1f, 0.5f, 1.7f}, {0.4f, 1.5f, 1.5f}, {1.5f, 1.0f, 0.4f}};
    // The ring itself, and a wilder scatter outside it.
    for (int i = 0; i < 11; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 11.0f;
        Toadstool(b, kToadstools + glm::vec2(std::cos(a), std::sin(a)) * 17.0f, b.R(4.5f, 8.5f), kCaps[i % 4], kGlows[i % 4], i % 3 == 0);
    }
    Toadstool(b, kToadstools, 11.0f, kCaps[0], kGlows[0], true);
    for (int i = 0; i < 260; ++i) {
        const glm::vec2 p = Around(b, kToadstools, kToadstoolRadius + 12.0f);
        const float from = glm::distance(p, kToadstools);
        if (!Open(p, 5.0f) || from < 4.0f || std::abs(from - 17.0f) < 4.0f) continue;
        const int kind = static_cast<int>(b.R(0.0f, 3.99f));
        const bool big = from > 23.0f && i % 9 == 0;
        Toadstool(b, p, big ? b.R(2.5f, 5.0f) : b.R(0.25f, 0.9f), kCaps[kind], kGlows[kind], false);
    }
    for (int i = 0; i < 260; ++i) {
        const glm::vec2 p = Around(b, kToadstools, kToadstoolRadius + 10.0f);
        if (!Open(p, 3.0f)) continue;
        if (i % 3 == 0) b.Bush(At(p), b.R(0.4f, 0.9f));
        else b.GrassTuft(At(p));
    }
}

} // namespace mv::wilds
