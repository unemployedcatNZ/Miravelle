#include "world/mainland/WildsParts.h"

// The Redstone Reach: a dry red country of mesas, pillars and arches.
namespace mv::wilds {

using namespace mainland;

namespace {

constexpr glm::vec2 kBones{1088.0f, -958.0f};
// Two arches the Ember Way passes under, and how each is turned to stand across it.
constexpr struct {
    glm::vec2 at;
    float turn;
} kArches[] = {{{1036.0f, -875.0f}, -1.28f}, {{944.0f, -784.0f}, -0.41f}};

// The rock's colour at a height: band upon band, as on the mesas.
glm::vec4 Banded(PropBuilder& b, int layer)
{
    static const glm::vec3 kBands[] = {{0.36f, 0.14f, 0.07f}, {0.50f, 0.25f, 0.13f}, {0.42f, 0.17f, 0.08f}, {0.58f, 0.35f, 0.20f}};
    return Lit(kBands[layer % 4] * b.R(0.92f, 1.08f));
}

// A pillar the wind has carved: layers of rock, narrow at the waist, a wide cap balanced on top.
void Pillar(PropBuilder& b, glm::vec2 p, float height, float width)
{
    const glm::vec3 g = At(p, -0.6f);
    const int layers = std::max(5, static_cast<int>(height / 1.1f));
    const float step = (height + 0.6f) / static_cast<float>(layers);
    for (int i = 0; i < layers; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(layers - 1);
        const float waist = t > 0.85f ? 1.15f : 1.05f - 0.55f * std::sin(std::min(t / 0.85f, 1.0f) * kPi * 0.62f);
        const float w = width * waist * b.R(0.92f, 1.08f);
        b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, step * (static_cast<float>(i) + 0.5f), 0.0f), {w, step * 1.06f, w * b.R(0.88f, 1.0f)}, b.R(0.0f, kPi)), 9, b.R(0.88f, 1.02f), Banded(b, i));
    }
    b.Collision().AddCylinder(p, width * 0.48f, g.y - 0.5f, g.y + height);
}

// A natural arch, wide enough to walk under.
void Arch(PropBuilder& b, glm::vec2 c, float turn, float half, float height)
{
    const glm::vec2 across(std::cos(turn), -std::sin(turn));
    const float base = At(c).y;
    constexpr int kBlocks = 15;
    for (int i = 0; i <= kBlocks; ++i) {
        const float a = kPi * static_cast<float>(i) / kBlocks, foot = std::abs(std::cos(a));
        const glm::vec2 p = c + across * (-std::cos(a) * half);
        const glm::vec3 at(p.x, base - 0.8f + std::sin(a) * height, p.y);
        const float thick = 2.4f + 2.0f * foot * foot;
        b.Mesh().AddSphere(Transform(at, glm::vec3(thick * 1.25f, thick * 1.15f, thick) * b.R(0.92f, 1.1f), turn, 0.0f, b.R(-0.3f, 0.3f)), 5, 8, Banded(b, i / 2));
        if (at.y < base + 3.0f) b.Collision().AddCylinder(p, thick * 0.5f, base - 1.5f, at.y + thick * 0.5f);
    }
}

void Cactus(PropBuilder& b, glm::vec2 p)
{
    const glm::vec3 g = At(p, -0.1f);
    const glm::vec4 green = Lit(glm::vec3(0.10f, 0.19f, 0.08f) * b.R(0.85f, 1.15f));
    const float h = b.R(1.6f, 3.6f), yaw = b.R(0.0f, kPi);
    const auto stem = [&](const glm::vec3& from, const glm::vec3& to, float r) {
        b.Log(from, to, r, green, 8);
        b.Mesh().AddSmoothSphere(Transform(to, glm::vec3(r * 2.0f)), 5, 8, green);
    };
    stem(g, g + glm::vec3(0.0f, h, 0.0f), 0.24f);
    for (const float s : {-1.0f, 1.0f}) {
        if (h < 2.1f || b.Chance(0.25f)) continue;
        const glm::vec3 elbow = g + glm::vec3(std::cos(yaw) * s * 0.7f, h * b.R(0.35f, 0.55f), std::sin(yaw) * s * 0.7f);
        stem(glm::vec3(g.x, elbow.y, g.z), elbow, 0.16f);
        stem(elbow, elbow + glm::vec3(0.0f, h * b.R(0.25f, 0.4f), 0.0f), 0.16f);
    }
    if (b.Chance(0.5f)) b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, h + 0.24f, 0.0f), {0.26f, 0.16f, 0.26f}), 3, 7, Lit({0.68f, 0.14f, 0.26f})); // in flower
    b.Collision().AddCylinder(p, 0.28f, g.y, g.y + h);
}

// What's left of a dragon: skull, spine and a cage of ribs to walk through.
void DragonBones(PropBuilder& b)
{
    const Frame f(b, At(kBones), 0.5f);
    const auto on = [&](float x, float up, float z) { const glm::vec3 p = f.P(x, 0.0f, z); return At({p.x, p.z}, up); };
    const auto bone = [&] { return Lit(glm::vec3(0.56f, 0.52f, 0.43f) * b.R(0.9f, 1.08f)); };
    constexpr int kRibs = 9;
    const auto spine = [](float z) { return 4.9f - 0.022f * (z - 1.0f) * (z - 1.0f); };
    for (int i = 0; i < kRibs; ++i) {
        const float z = -8.0f + 2.0f * static_cast<float>(i), wide = 3.6f - 0.03f * (z - 1.0f) * (z - 1.0f), top = spine(z);
        for (const float s : {-1.0f, 1.0f}) {
            if (b.Chance(0.14f)) continue; // fallen
            glm::vec3 last = on(0.0f, top, z);
            for (int k = 1; k <= 6; ++k) { // curving out, and in again to the sand
                const float t = static_cast<float>(k) / 6.0f;
                const glm::vec3 next = on(s * wide * std::sin(t * kPi * 0.78f) * 1.15f, top * (1.0f - t * t) - 0.3f * t, z + 0.5f * t);
                b.Beam(last, next, 0.34f - 0.03f * static_cast<float>(k), bone());
                last = next;
            }
            b.Collision().AddCylinder({last.x, last.z}, 0.25f, last.y - 0.5f, last.y + 2.0f);
        }
    }
    for (int i = 0; i < 34; ++i) { // the spine, running down into the tail
        const float z = -25.0f + 1.05f * static_cast<float>(i);
        const float up = z > -9.0f ? spine(z) : std::max(0.15f, spine(-9.0f) * (1.0f - (-9.0f - z) / 8.0f)), size = z > -9.0f ? 1.15f : 1.15f - 0.05f * (-9.0f - z);
        const glm::vec3 at = on(z < -12.0f ? 1.6f * std::sin((z + 12.0f) * 0.22f) : 0.0f, up, z);
        b.Mesh().AddSphere(Transform(at, glm::vec3(size), b.R(0.0f, kPi)), 4, 7, bone());
        b.Mesh().AddCone(Transform(at + glm::vec3(0.0f, size * 0.7f, 0.0f), {size * 0.35f, size * 1.1f, size * 0.6f}, f.yaw), 5, bone());
    }
    // The skull, resting on its jaw: brow, snout, eyes long empty, horns swept back.
    const Frame skull(b, on(1.0f, 0.0f, 15.0f), f.yaw + 0.35f);
    b.Mesh().AddSphere(Transform(skull.P(0.0f, 1.5f, 0.0f), {2.9f, 2.3f, 3.0f}, skull.yaw), 6, 10, bone());
    b.Mesh().AddTaper(Transform(skull.P(0.0f, 1.25f, 2.4f), {2.1f, 3.6f, 1.5f}, skull.yaw, kPi * 0.5f), 8, 0.6f, bone());
    b.Mesh().AddTaper(Transform(skull.P(0.0f, 0.35f, 2.0f), {1.8f, 4.0f, 0.5f}, skull.yaw, kPi * 0.5f), 8, 0.6f, bone());
    for (const float s : {-1.0f, 1.0f}) {
        b.Mesh().AddSphere(Transform(skull.P(s * 0.95f, 1.75f, 0.95f), glm::vec3(0.8f)), 5, 8, Lit({0.03f, 0.02f, 0.02f}));
        b.Mesh().AddTaper(PropBuilder::Between(skull.P(s * 0.8f, 2.2f, -0.6f), skull.P(s * 1.9f, 3.5f, -3.6f), 0.6f, 0.6f), 8, 0.08f, bone());
        for (int i = 0; i < 6; ++i) b.Mesh().AddCone(Transform(skull.P(s * (0.85f - 0.06f * static_cast<float>(i)), 0.72f, 1.3f + 0.5f * static_cast<float>(i)), {0.2f, 0.55f, 0.2f}, 0.0f, kPi), 5, Lit({0.66f, 0.62f, 0.52f}));
    }
    b.Collision().AddBox(skull.P(0.0f, 1.2f, 1.3f), {2.6f, 2.8f, 5.0f}, skull.yaw);
}

} // namespace

void Redstone(PropBuilder& b)
{
    DragonBones(b);
    const auto floor = [](glm::vec2 p) { return WildAt(Wild::Redstone, p.x, p.y) > 0.6f && At(p).y < 7.0f; };
    // Pillars scattered over the floor, no two close together.
    for (const auto& arch : kArches) Arch(b, arch.at, arch.turn, 8.0f, 10.0f);
    std::vector<glm::vec2> pillars;
    for (int i = 0; i < 900 && pillars.size() < 34; ++i) {
        const glm::vec2 p = Around(b, kRedstone, kRedstoneRadius);
        bool clear = floor(p) && Open(p, 8.0f, 12.0f) && glm::distance(p, kBones) > 32.0f;
        for (const auto& arch : kArches) clear = clear && glm::distance(p, arch.at) > 15.0f;
        for (const glm::vec2 q : pillars) clear = clear && glm::distance(p, q) > 11.0f;
        if (!clear) continue;
        pillars.push_back(p);
        Pillar(b, p, b.R(5.0f, 14.0f), b.R(2.6f, 4.6f));
    }
    for (int i = 0; i < 4200; ++i) {
        const glm::vec2 p = Around(b, kRedstone, kRedstoneRadius + 20.0f);
        const float kind = b.R(0.0f, 1.0f);
        if (WildAt(Wild::Redstone, p.x, p.y) < 0.35f || !Open(p, 4.0f) || glm::distance(p, kBones) < 14.0f) continue;
        bool clear = true;
        for (const glm::vec2 q : pillars) clear = clear && glm::distance(p, q) > 3.5f;
        if (!clear) continue;
        if (kind < 0.09f) {
            if (floor(p)) Cactus(b, p);
        } else if (kind < 0.24f) {
            const float size = b.R(0.4f, 2.0f);
            b.Mesh().AddSphere(Transform(At(p, size * 0.15f), size * glm::vec3(1.1f, 0.75f, 1.0f), b.R(0.0f, kPi)), 4, 7, Banded(b, i));
            if (size > 1.2f) b.Collision().AddCylinder(p, size * 0.45f, At(p).y - 0.5f, At(p).y + size * 0.45f);
        } else if (kind < 0.5f) { // thorn and dry grass
            const glm::vec3 g = At(p);
            for (int k = 0; k < 7; ++k) {
                const float a = b.R(0.0f, 2.0f * kPi), h = b.R(0.3f, 0.75f);
                b.Mesh().AddCone(PropBuilder::Between(g, g + glm::vec3(std::cos(a) * h * 0.6f, h, std::sin(a) * h * 0.6f), 0.06f, 0.06f), 3, Lit(glm::vec3(0.36f, 0.28f, 0.12f) * b.R(0.8f, 1.15f)));
            }
        }
    }
}

} // namespace mv::wilds
