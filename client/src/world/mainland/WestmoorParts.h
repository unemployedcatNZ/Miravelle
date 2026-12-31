#pragma once

// Pieces and colours the moor and its castle share.

#include "world/props/BuildingParts.h"

#include <array>

namespace mv::westmoor {

using parts::Frame;
using parts::Glow;
using parts::Lit;
inline const glm::vec3 kStone{0.105f, 0.10f, 0.12f};  // the castle's black stone,
inline const glm::vec3 kTrim{0.155f, 0.148f, 0.17f};  // and the paler sort round its edges
inline const glm::vec3 kIron{0.035f, 0.034f, 0.04f};
inline const glm::vec3 kBlood{0.16f, 0.012f, 0.018f};
inline const glm::vec3 kGold{0.55f, 0.36f, 0.10f};
inline const glm::vec3 kRedGlass{2.3f, 0.16f, 0.09f};
inline const glm::vec3 kRedLight{3.0f, 0.42f, 0.24f};

// A bat, wings spread, flat against whatever is behind it (seen from both sides). `f` stands at its middle, facing +Z.
inline void BatCrest(const Frame& f, float w, const glm::vec4& color)
{
    MeshBuilder& m = f.b.Mesh();
    const auto tri = [&](glm::vec2 a, glm::vec2 c, glm::vec2 d) {
        const glm::vec3 p = f.P(a.x * w, a.y * w, 0.0f), q = f.P(c.x * w, c.y * w, 0.0f), r = f.P(d.x * w, d.y * w, 0.0f);
        m.AddTriangle(p, q, r, color);
        m.AddTriangle(p, r, q, color);
    };
    for (const float s : {-1.0f, 1.0f}) {
        const auto v = [s](float x, float y) { return glm::vec2(s * x, y); };
        tri(v(0.0f, 0.13f), v(0.07f, 0.1f), v(0.0f, -0.2f)); // the body
        tri(v(0.02f, 0.12f), v(0.075f, 0.23f), v(0.085f, 0.08f)); // an ear
        // The wing: from the shoulder up to the wrist, out to the tip, back along three scallops.
        tri(v(0.05f, 0.09f), v(0.26f, 0.21f), v(0.04f, -0.1f));
        tri(v(0.26f, 0.21f), v(0.17f, -0.015f), v(0.04f, -0.1f));
        tri(v(0.26f, 0.21f), v(0.31f, -0.05f), v(0.17f, -0.015f));
        tri(v(0.26f, 0.21f), v(0.38f, 0.045f), v(0.31f, -0.05f));
        tri(v(0.26f, 0.21f), v(0.5f, 0.02f), v(0.38f, 0.045f));
    }
}

// A gargoyle hunched on whatever is under it: folded wings, horns, eyes alight. Faces local +Z.
inline void Gargoyle(PropBuilder& b, const glm::vec3& g, float yaw, float s)
{
    const Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(kTrim * 0.9f), dark = Lit(kStone * 0.8f);
    const auto lump = [&](glm::vec3 at, glm::vec3 size, const glm::vec4& c, float pitch = 0.0f) {
        b.Mesh().AddSmoothSphere(Transform(f.P(at.x * s, at.y * s, at.z * s), size * s, yaw, pitch), 8, 12, c);
    };
    lump({0.0f, 0.55f, -0.05f}, {0.62f, 0.95f, 0.6f}, stone, 0.35f);
    lump({0.0f, 1.08f, 0.32f}, {0.42f, 0.42f, 0.5f}, stone);
    lump({0.0f, 0.99f, 0.56f}, {0.26f, 0.2f, 0.26f}, dark);
    for (const float side : {-1.0f, 1.0f}) {
        lump({side * 0.3f, 0.26f, 0.2f}, {0.3f, 0.5f, 0.56f}, stone);
        lump({side * 0.24f, 0.08f, 0.46f}, {0.2f, 0.16f, 0.36f}, dark);
        b.Beam(f.P(side * 0.13f * s, 1.2f * s, 0.24f * s), f.P(side * 0.26f * s, 1.52f * s, 0.12f * s), 0.09f * s, dark); // horns
        f.Box(side * 0.1f * s, 1.12f * s, 0.55f * s, glm::vec3(0.07f * s), Glow(kRedGlass));
        // Wings drawn up behind.
        const glm::vec3 root = f.P(side * 0.2f * s, 0.7f * s, -0.25f * s), wrist = f.P(side * 0.75f * s, 1.65f * s, -0.45f * s);
        const glm::vec3 tip = f.P(side * 1.0f * s, 0.55f * s, -0.6f * s), foot = f.P(side * 0.4f * s, 0.15f * s, -0.45f * s);
        for (const auto& [p, q, r] : {std::array{root, wrist, foot}, std::array{wrist, tip, foot}}) {
            b.Mesh().AddTriangle(p, q, r, dark);
            b.Mesh().AddTriangle(p, r, q, dark);
        }
        b.Beam(root, wrist, 0.1f * s, stone);
        b.Beam(wrist, tip, 0.07f * s, stone);
    }
}

} // namespace mv::westmoor
