#pragma once

// Pieces and colours the theatre's seats, stage and road share.

#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <array>
#include <cmath>

namespace mv::lastsong {

using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;
inline const glm::vec3 kStone{0.37f, 0.34f, 0.335f}; // pale stone with a little rose in it,
inline const glm::vec3 kTrim{0.47f, 0.43f, 0.41f};   // the smoother stone of cornices and columns,
inline const glm::vec3 kBrass{0.50f, 0.29f, 0.075f};
inline const glm::vec3 kWine{0.17f, 0.022f, 0.05f};  // velvet,
inline const glm::vec3 kTeal{0.03f, 0.15f, 0.165f};  // and the paint of the players' wagons
inline const glm::vec3 kPlum{0.12f, 0.045f, 0.17f};
inline const glm::vec3 kOchre{0.38f, 0.24f, 0.06f};
inline const glm::vec3 kIron{0.05f, 0.048f, 0.05f};
inline const glm::vec3 kDark{0.018f, 0.015f, 0.02f};
inline const glm::vec3 kRose{1.9f, 0.5f, 1.5f};      // the light of the song, in its three colours
inline const glm::vec3 kBlue{0.35f, 1.15f, 1.9f};
inline const glm::vec3 kGold{2.1f, 1.3f, 0.45f};

// The theatre's own measurements, in its frame: the middle of the floor at the origin, +z up the stairs to the arch.
inline constexpr float kStageFront = -11.0f, kStageBack = -23.0f, kStageHalf = 15.0f, kStageHigh = 1.11f;
inline constexpr float kSeatsFrom = 16.0f, kTierDeep = 1.35f, kTierHigh = 0.415f;
inline constexpr int kTiers = 13;

inline glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }

// Tumbled blocks of the theatre's own stone.
inline void Rubble(PropBuilder& b, const glm::vec3& g, float radius, int count, bool solid = false)
{
    for (int i = 0; i < count; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = std::sqrt(b.R(0.0f, 1.0f)), size = b.R(0.28f, 0.8f) * (1.15f - 0.5f * r);
        const glm::vec3 at = g + glm::vec3(std::cos(a) * r * radius, size * 0.25f + (1.0f - r) * radius * 0.34f, std::sin(a) * r * radius);
        b.Mesh().AddBox(Transform(at, {size * b.R(0.9f, 1.6f), size * b.R(0.6f, 0.9f), size}, b.R(0.0f, kPi), b.R(-0.4f, 0.4f), b.R(-0.4f, 0.4f)), Lit(kStone * b.R(0.7f, 1.08f)));
    }
    if (solid) b.Collision().AddCylinder({g.x, g.z}, radius * 0.75f, g.y - 0.3f, g.y + 1.1f);
}

// A note of the song, hanging in the air where it stopped. `tails`: 1 or 2 heads joined by a beam.
inline void Note(PropBuilder& b, const glm::vec3& at, float yaw, float size, int heads, const glm::vec3& light)
{
    const glm::mat4 L = Transform(at, glm::vec3(size), yaw, 0.0f, b.R(-0.2f, 0.2f));
    const glm::vec4 c = Glow(light);
    for (int i = 0; i < heads; ++i) {
        const float x = 0.62f * static_cast<float>(i);
        b.Mesh().AddSmoothSphere(L * Transform({x, 0.0f, 0.0f}, {0.36f, 0.25f, 0.12f}, 0.0f, 0.0f, 0.4f), 6, 12, c);
        b.Mesh().AddBox(L * Transform({x + 0.15f, 0.47f, 0.0f}, {0.045f, 0.9f, 0.045f}), c);
    }
    if (heads > 1) b.Mesh().AddBox(L * Transform({0.46f, 0.88f, 0.0f}, {0.665f, 0.13f, 0.05f}), c);
    else for (int i = 0; i < 2; ++i) b.Mesh().AddBox(L * Transform({0.24f + 0.09f * static_cast<float>(i), 0.8f - 0.16f * static_cast<float>(i), 0.0f}, {0.2f, 0.07f, 0.045f}, 0.0f, 0.0f, -0.9f), c);
}

// A player's mask, `size` metres high, looking along the +Z of `L`: laughing or weeping, each half a colour of its own.
inline void Mask(PropBuilder& b, const glm::mat4& L, float size, bool laughing, const glm::vec3& left, const glm::vec3& right)
{
    MeshBuilder& m = b.Mesh();
    const glm::mat4 S = L * glm::scale(glm::mat4(1.0f), glm::vec3(size));
    const auto wide = [](float y) { // half its width: broad at the brow, narrowing to the chin
        const float t = std::clamp((y + 0.5f), 0.0f, 1.0f);
        return 0.39f * std::pow(std::sin((0.1f + 0.84f * t) * kPi * 0.93f), 0.55f);
    };
    const auto skin = [&](float x, float y) {
        const float w = std::max(wide(y), 0.02f), k = std::clamp(x / w, -1.0f, 1.0f);
        return glm::vec3(x, y, 0.24f * std::sqrt(1.0f - k * k) * (1.0f - 0.9f * y * y));
    };
    for (const float s : {-1.0f, 1.0f}) {
        m.AddCloth(14, 24, [&](float u, float v) {
            const float y = v - 0.5f, a = (s > 0.0f ? u : u - 1.0f) * kPi * 0.5f;
            return glm::vec3(S * glm::vec4(skin(std::sin(a) * wide(y), y), 1.0f));
        }, Lit(s > 0.0f ? right : left), Lit(kDark * 2.0f));
        const auto dot = [&](float x, float y, glm::vec3 scale, const glm::vec4& c) { m.AddSmoothSphere(S * Transform(skin(s * x, y), scale), 6, 12, c); };
        for (int i = 0; i <= 8; ++i) { // the eyes, curved slits; the brows over them
            const float k = static_cast<float>(i) / 4.0f - 1.0f, arc = 0.035f * (1.0f - k * k);
            dot(0.165f + 0.085f * k, 0.09f + (laughing ? arc : -arc * 0.8f - 0.02f * k), {0.05f, 0.065f - 0.03f * std::abs(k), 0.04f}, Lit(kDark));
            dot(0.17f + 0.115f * k, 0.215f + (laughing ? arc : -0.045f * k), {0.052f, 0.034f, 0.05f}, Lit((s > 0.0f ? right : left) * 0.55f));
        }
        dot(0.23f, -0.09f, laughing ? glm::vec3(0.13f, 0.12f, 0.05f) : glm::vec3(0.05f, 0.05f, 0.04f), laughing ? Lit({0.42f, 0.09f, 0.10f}) : Glow(kBlue * 0.7f));
        if (!laughing) for (int i = 0; i < 7; ++i) dot(0.2f - 0.004f * static_cast<float>(i), 0.02f - 0.055f * static_cast<float>(i), {0.034f, 0.07f, 0.03f}, Glow(kBlue * 0.6f)); // tears
    }
    for (int i = 0; i <= 14; ++i) {
        const float k = static_cast<float>(i) / 7.0f - 1.0f, bend = 0.12f * k * k, y = laughing ? -0.27f + bend : -0.16f - bend;
        m.AddSmoothSphere(S * Transform(skin(0.2f * k, y), {0.075f, 0.13f - 0.085f * std::abs(k), 0.05f}), 6, 12, Lit({0.30f, 0.035f, 0.05f}));
        m.AddSmoothSphere(S * Transform(skin(0.185f * k, y) + glm::vec3(0, 0, 0.014f), {0.055f, 0.085f - 0.06f * std::abs(k), 0.045f}), 6, 12, Lit(kDark));
    }
    m.AddTaper(S * Transform({0.0f, 0.03f, 0.265f}, {0.1f, 0.24f, 0.11f}, 0.0f, -0.08f), 10, 0.45f, Lit(left * 0.95f));
}

// The seats, the floor and the arch (LastsongTheatre.cpp); the stage and the house behind it (LastsongStage.cpp).
void Seats(const Frame& f);
void Stage(const Frame& f);

} // namespace mv::lastsong
