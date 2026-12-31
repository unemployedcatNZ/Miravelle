// The castle smelter in the courtyard's corner: a squat stone furnace with a glowing mouth and a tall chimney,
// with the smith's anvil, a coal heap and a water trough beside it. Part of PropBuilder.

#include "world/props/PropBuilder.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv {

namespace {
glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); } // alpha 0: unlit (emissive), as in PropBuilder.cpp
} // namespace

void PropBuilder::Smelter(const glm::vec3& base, float yaw)
{
    // Local +Z is the front (the mouth); everything is placed by turning local offsets by yaw.
    const float c = std::cos(yaw), s = std::sin(yaw);
    auto at = [&](float x, float y, float z) { return base + glm::vec3(x * c + z * s, y, -x * s + z * c); };
    const glm::vec4 stone = StoneColor(0.25f), dark = StoneColor(0.6f), soot = StoneColor(0.85f);

    // The furnace: a wide plinth, a squat body and a narrower top, then the chimney.
    SolidBox(at(0.0f, 0.3f, 0.0f), {2.4f, 0.6f, 2.4f}, dark, yaw);
    SolidBox(at(0.0f, 1.3f, 0.0f), {2.0f, 1.4f, 2.0f}, stone, yaw);
    m_mb.AddBox(at(0.0f, 2.25f, 0.0f), {1.6f, 0.5f, 1.6f}, stone, yaw);
    m_mb.AddBox(at(0.0f, 2.55f, 0.0f), {1.75f, 0.12f, 1.75f}, dark, yaw); // a lip
    m_mb.AddBox(at(0.2f, 3.6f, -0.2f), {0.62f, 2.1f, 0.62f}, stone, yaw);  // chimney
    m_mb.AddBox(at(0.2f, 4.7f, -0.2f), {0.74f, 0.14f, 0.74f}, soot, yaw);
    // Stones picked out on the faces, so it doesn't look like one block.
    for (int i = 0; i < 10; ++i) {
        const float x = R(-0.85f, 0.85f), y = R(0.8f, 1.9f);
        m_mb.AddBox(at(x, y, 1.0f), {R(0.25f, 0.45f), R(0.18f, 0.28f), 0.05f}, StoneColor(R(0.1f, 0.5f)), yaw);
        m_mb.AddBox(at(1.0f, y, x), {0.05f, R(0.18f, 0.28f), R(0.25f, 0.45f)}, StoneColor(R(0.1f, 0.5f)), yaw);
    }
    // The mouth: a sooty arch around a glowing opening, with embers and a lip of slag.
    m_mb.AddBox(at(0.0f, 1.05f, 1.01f), {1.0f, 0.85f, 0.04f}, soot, yaw);
    m_mb.AddBox(at(0.0f, 1.0f, 1.03f), {0.72f, 0.6f, 0.03f}, Glow({3.4f, 1.2f, 0.25f}), yaw);
    m_mb.AddBox(at(0.0f, 0.82f, 1.05f), {0.56f, 0.18f, 0.03f}, Glow({6.0f, 3.0f, 0.8f}), yaw);
    m_mb.AddBox(at(0.0f, 0.66f, 1.12f), {0.9f, 0.1f, 0.26f}, dark, yaw);
    // A crucible pouring spout on the side, and a mould tray under it with a bar cooling in it.
    m_mb.AddBox(at(1.08f, 1.3f, 0.4f), {0.25f, 0.12f, 0.2f}, dark, yaw);
    m_mb.AddBox(at(1.35f, 0.25f, 0.4f), {0.5f, 0.12f, 0.35f}, soot, yaw);
    m_mb.AddBox(at(1.35f, 0.33f, 0.4f), {0.34f, 0.05f, 0.12f}, Glow({2.6f, 0.8f, 0.15f}), yaw);
    // Bellows on the other side: a leather bag on a wooden board.
    m_mb.AddBox(at(-1.35f, 0.55f, 0.3f), {0.5f, 0.08f, 0.8f}, WoodColor(0.2f), yaw);
    m_mb.AddBox(at(-1.35f, 0.72f, 0.3f), {0.42f, 0.26f, 0.6f}, Lit({0.32f, 0.2f, 0.11f}), yaw);
    m_mb.AddBox(at(-1.1f, 0.75f, 0.7f), {0.08f, 0.08f, 0.3f}, dark, yaw);

    // The smith's anvil on a stump, a heap of coal and a trough of water.
    Log(at(2.0f, 0.0f, 1.9f), at(2.0f, 0.55f, 1.9f), 0.28f, WoodColor(0.3f));
    m_mb.AddBox(at(2.0f, 0.68f, 1.9f), {0.32f, 0.22f, 0.7f}, Lit({0.2f, 0.2f, 0.22f}), yaw);
    m_mb.AddBox(at(2.0f, 0.83f, 1.95f), {0.42f, 0.1f, 0.85f}, Lit({0.26f, 0.26f, 0.28f}), yaw);
    m_collision.AddCylinder({at(2.0f, 0.0f, 1.9f).x, at(2.0f, 0.0f, 1.9f).z}, 0.45f, base.y, base.y + 0.9f);
    for (int i = 0; i < 22; ++i) {
        const float a = R(0.0f, 6.28f), d = std::sqrt(R(0.0f, 1.0f)) * 0.8f;
        m_mb.AddBox(at(-1.9f + std::cos(a) * d, R(0.05f, 0.35f) * (1.0f - d), -0.9f + std::sin(a) * d), glm::vec3(R(0.12f, 0.22f)),
            Lit({0.06f, 0.055f, 0.05f}), R(0.0f, 3.0f));
    }
    SolidBox(at(-2.1f, 0.3f, 1.4f), {0.6f, 0.6f, 1.3f}, WoodColor(0.2f), yaw);
    m_mb.AddBox(at(-2.1f, 0.58f, 1.4f), {0.46f, 0.04f, 1.15f}, Lit({0.12f, 0.2f, 0.24f}), yaw);

    // The fire inside lights the corner and flickers like any other.
    WarmLight(at(0.0f, 1.1f, 1.6f), 1.6f, 11.0f);
}

} // namespace mv
