#pragma once

// Pieces and colours shared by the places of the southern woods.

#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

namespace mv::wood {

inline glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
inline glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
inline float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }
inline glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, Ground(p.x, p.y) + up, p.y}; }

// The colours of the wood's magic.
inline const glm::vec3 kCyan{0.4f, 1.6f, 1.8f};

inline const glm::vec3 kViolet{1.1f, 0.5f, 2.0f};
inline const glm::vec3 kAmber{2.0f, 1.3f, 0.4f};
inline const glm::vec3 kGloomLight{1.3f, 1.45f, 0.55f}; // Dreadmere's lamps: a sickly yellow-green

// A crystal: two cones base to base, standing on its point (or floating).
void Crystal(PropBuilder& b, const glm::vec3& center, float height, float width, const glm::vec3& glow, float yaw = 0.0f);

// A crown of leaves: a soft, smooth mass with clusters bulging from its edge, lit and fresh above and deep beneath.
// Shaped by its own numbers (from where it stands), so the wood is laid out as before.
void Crown(PropBuilder& b, const glm::mat4& shape, const glm::vec4& leaf);

// A standing stone with runes cut into its face, glowing.
void RuneStone(PropBuilder& b, const glm::vec3& g, float yaw, float height, const glm::vec3& glow, bool solid = true);

// A lamp along the trail: a carved stone post with a crystal floating over it.
void CrystalLamp(PropBuilder& b, glm::vec2 p, bool light);

// An arch over the trail: two gnarled stone pillars, a lintel, vines, and a sigil glowing in the middle.
void Arch(PropBuilder& b, glm::vec2 c, glm::vec2 along, float halfWidth, float height);

// A lamp post of black iron, its lantern burning a sickly yellow-green.
void GloomLamp(PropBuilder& b, glm::vec2 p, bool light);

} // namespace mv::wood
