#include "world/mainland/WildsParts.h"

// The Giant's Organ: pipes of black basalt, hundreds of them, stepping down to the west coast.
namespace mv::wilds {

using namespace mainland;

void GiantsOrgan(PropBuilder& b)
{
    // Six-sided pipes packed edge to edge, tallest along the middle of the outcrop.
    constexpr float kWide = 1.7f;                             // across a pipe, corner to corner
    constexpr float kAcross = kWide * 0.75f, kDown = kWide * 0.866f; // from one to the next
    constexpr glm::vec2 kHalf{20.0f, 46.0f};
    for (int row = -60; row <= 60; ++row) {
        for (int column = -20; column <= 20; ++column) {
            const glm::vec2 v(static_cast<float>(column) * kAcross, (static_cast<float>(row) + (column % 2 != 0 ? 0.5f : 0.0f)) * kDown);
            const glm::vec2 p = kOrgan + v;
            const float d = glm::length(v / kHalf) + (tutorial::Fbm(p.x * 0.09f, p.y * 0.09f, 2) - 0.5f) * 0.5f;
            if (d > 1.0f) continue;
            // Heights go in steps, so that you can climb it like a stair.
            const float crest = 15.0f * std::pow(1.0f - d, 1.3f) + b.R(-0.5f, 0.5f);
            const float height = std::round(crest / 0.5f) * 0.5f + 0.25f;
            if (height < 0.4f) continue;
            const glm::vec3 g = At(p);
            const float shade = b.R(0.8f, 1.2f);
            b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, height * 0.5f - 0.5f, 0.0f), {kWide * 0.985f, height + 1.0f, kWide * 0.985f}, 0.0f), 6, Lit(glm::vec3(0.105f, 0.11f, 0.125f) * shade));
            if (b.Chance(0.3f)) b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, height + 0.01f, 0.0f), {kWide * 0.9f, 0.05f, kWide * 0.9f}), 6, Lit(glm::vec3(0.17f, 0.20f, 0.07f) * shade)); // lichen
            b.Collision().AddCylinder(p, kWide * 0.47f, g.y - 1.0f, g.y + height);
        }
    }
    // Broken lengths of them lying about its foot.
    for (int i = 0; i < 60; ++i) {
        const glm::vec2 p = Around(b, kOrgan, 52.0f);
        if (glm::length((p - kOrgan) / kHalf) < 1.25f || !Open(p, 4.0f)) continue;
        const float len = b.R(0.8f, 2.6f);
        b.Mesh().AddCylinder(Transform(At(p, 0.35f), {1.3f, len, 1.3f}, b.R(0.0f, kPi), kPi * 0.5f), 6, Lit(glm::vec3(0.12f, 0.125f, 0.14f) * b.R(0.8f, 1.15f)));
        b.Collision().AddCylinder(p, 0.7f, At(p).y - 0.3f, At(p).y + 0.95f);
    }
}

} // namespace mv::wilds
