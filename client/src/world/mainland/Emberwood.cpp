#include "world/mainland/WildsParts.h"
#include "world/mainland/WoodParts.h"

// The Emberwood: a forest where it's always autumn.
namespace mv::wilds {

using namespace mainland;

namespace {

constexpr glm::vec2 kOak{796.0f, -470.0f};
constexpr float kGlade = 17.0f;

const glm::vec3 kLeaves[] = {{0.42f, 0.075f, 0.025f}, {0.50f, 0.17f, 0.03f}, {0.56f, 0.31f, 0.045f}, {0.30f, 0.10f, 0.035f}};

// A tree in its autumn leaves: a maple or oak, or (pale-trunked, slender and always gold) a birch.
void AutumnTree(PropBuilder& b, glm::vec2 p, float height, bool birch)
{
    const glm::vec3 g = At(p, -0.2f);
    const float trunk = birch ? 0.11f + height * 0.008f : 0.16f + height * 0.018f;
    const glm::vec3 leaf = (birch ? glm::vec3(0.58f, 0.40f, 0.06f) : kLeaves[static_cast<int>(b.R(0.0f, 3.99f))]) * b.R(0.85f, 1.15f);
    const glm::vec4 bark = Lit(birch ? glm::vec3(0.50f, 0.48f, 0.43f) : glm::vec3(0.10f, 0.07f, 0.05f));
    const glm::vec3 top = g + glm::vec3(b.R(-0.5f, 0.5f), height * 0.62f, b.R(-0.5f, 0.5f));
    b.Log(g, top, trunk, bark, 7);
    if (birch) {
        for (float t = 0.12f; t < 0.85f; t += b.R(0.1f, 0.2f)) {
            b.Mesh().AddCylinder(Transform(glm::mix(g, top, t), {trunk * 2.08f, 0.07f, trunk * 2.08f}), 7, Lit({0.07f, 0.06f, 0.055f}));
        }
    }
    const int crowns = birch ? 3 : 5;
    for (int i = 0; i < crowns; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), out = height * (birch ? 0.06f : b.R(0.1f, 0.2f)), size = height * b.R(0.27f, 0.38f) * (birch ? 0.8f : 1.0f);
        const glm::vec3 c = top + glm::vec3(std::cos(a) * out, height * (birch ? 0.15f * static_cast<float>(i) : -0.05f + 0.075f * static_cast<float>(i)), std::sin(a) * out);
        if (!birch) b.Log(glm::mix(g, top, 0.7f), c, trunk * 0.4f, bark, 5);
        wood::Crown(b, Transform(c, {size, size * (birch ? 1.15f : 0.8f), size}, a), Lit(leaf * b.R(0.88f, 1.12f)));
    }
    b.Collision().AddCylinder(p, trunk + 0.1f, g.y - 0.3f, g.y + height * 0.8f);
}

// The Ember Oak: older than the kingdom, its lowest boughs hung with lanterns by whoever passes.
void EmberOak(PropBuilder& b)
{
    const glm::vec3 g = At(kOak, -0.4f);
    const glm::vec4 bark = Lit({0.085f, 0.055f, 0.04f});
    b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, 5.5f, 0.0f), {4.4f, 11.0f, 4.4f}), 14, 0.62f, bark);
    b.Collision().AddCylinder(kOak, 2.1f, g.y - 1.0f, g.y + 12.0f);
    for (int i = 0; i < 9; ++i) { // roots, heaved out of the ground
        const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f + b.R(-0.2f, 0.2f), reach = b.R(4.0f, 6.2f);
        const glm::vec3 out(std::cos(a), 0.0f, std::sin(a));
        const glm::vec3 foot = At(kOak + glm::vec2(out.x, out.z) * reach, -0.25f);
        b.Mesh().AddTaper(PropBuilder::Between(g + out * 1.5f + glm::vec3(0.0f, 1.7f, 0.0f), foot, 1.25f, 1.25f), 8, 0.3f, bark);
    }
    for (int i = 0; i < 8; ++i) { // boughs, each with its crown
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f, reach = b.R(7.0f, 9.5f), up = b.R(11.0f, 15.5f);
        const glm::vec3 end = g + glm::vec3(std::cos(a) * reach, up, std::sin(a) * reach);
        b.Mesh().AddTaper(PropBuilder::Between(g + glm::vec3(0.0f, 8.0f + 0.3f * static_cast<float>(i % 3), 0.0f), end, 1.3f, 1.3f), 8, 0.4f, bark);
        wood::Crown(b, Transform(end + glm::vec3(0.0f, 1.0f, 0.0f), {9.5f, 6.5f, 9.5f}, a), Lit(kLeaves[i % 3] * b.R(0.95f, 1.15f)));
        // Its lantern, on a long cord.
        const glm::vec3 from = g + glm::vec3(std::cos(a) * reach * 0.72f, up * 0.8f, std::sin(a) * reach * 0.72f);
        const glm::vec3 lamp(from.x, g.y + b.R(3.6f, 5.2f), from.z);
        b.Beam(from, lamp, 0.03f, Lit({0.05f, 0.04f, 0.03f}));
        b.Mesh().AddCylinder(Transform(lamp, {0.42f, 0.55f, 0.42f}), 8, Glow({1.5f, 0.75f, 0.2f}));
        for (const float y : {-0.3f, 0.3f}) b.Mesh().AddCylinder(Transform(lamp + glm::vec3(0.0f, y, 0.0f), {0.5f, 0.07f, 0.5f}), 8, Lit({0.06f, 0.05f, 0.045f}));
        if (i % 2 == 0) b.ColorLight(lamp, {1.5f, 0.75f, 0.25f}, 15.0f);
    }
    wood::Crown(b, Transform(g + glm::vec3(0.0f, 18.0f, 0.0f), {13.0f, 8.5f, 13.0f}), Lit(kLeaves[1] * 1.1f));
    Bench(b, kOak + glm::vec2(9.0f, 3.0f), kPi * 0.5f + 0.3f);
    Bench(b, kOak + glm::vec2(4.0f, -9.5f), kPi - 0.4f);
}

} // namespace

void Emberwood(PropBuilder& b)
{
    EmberOak(b);
    for (int i = 0; i < 2300; ++i) {
        const glm::vec2 p = Around(b, kEmberwood, kEmberwoodRadius + 25.0f);
        const float ember = WildAt(Wild::Emberwood, p.x, p.y);
        if (!b.Chance(ember * 0.5f) || !Open(p, 5.0f) || glm::distance(p, kOak) < kGlade) continue;
        const bool birch = b.Chance(0.3f);
        AutumnTree(b, p, birch ? b.R(8.0f, 12.0f) : b.R(7.5f, 13.5f), birch);
    }
    for (int i = 0; i < 5200; ++i) {
        const glm::vec2 p = Around(b, kEmberwood, kEmberwoodRadius + 20.0f);
        const float kind = b.R(0.0f, 1.0f);
        if (WildAt(Wild::Emberwood, p.x, p.y) < 0.4f || !Open(p, 3.0f) || glm::distance(p, kOak) < 6.5f) continue;
        const glm::vec3 leaf = kLeaves[static_cast<int>(b.R(0.0f, 3.99f))] * b.R(0.8f, 1.15f);
        if (kind < 0.5f) { // leaves lying where they fell
            for (int k = 0; k < 6; ++k) b.Mesh().AddDisc(At(p + glm::vec2(b.R(-1.2f, 1.2f), b.R(-1.2f, 1.2f)), 0.05f), b.R(0.09f, 0.2f), 5, Lit(leaf * b.R(0.8f, 1.2f)));
        } else if (kind < 0.62f) { // and in heaps
            b.Mesh().AddSmoothSphere(Transform(At(p), {b.R(1.0f, 2.4f), b.R(0.35f, 0.7f), b.R(1.0f, 2.2f)}, b.R(0.0f, kPi)), 4, 9, Lit(leaf * 0.9f));
        } else if (kind < 0.68f) {
            b.Rock(At(p, 0.1f), b.R(0.5f, 1.5f), 0.0f, true);
        } else if (kind < 0.70f) {
            const float yaw = b.R(0.0f, kPi);
            const glm::vec2 end = p + glm::vec2(std::cos(yaw), std::sin(yaw)) * b.R(4.0f, 7.5f);
            if (Open(end, 4.5f)) b.Log(At(p, 0.25f), At(end, 0.25f), b.R(0.25f, 0.4f), Lit({0.12f, 0.085f, 0.055f}), 7);
        } else {
            b.GrassTuft(At(p));
        }
    }
}

} // namespace mv::wilds
