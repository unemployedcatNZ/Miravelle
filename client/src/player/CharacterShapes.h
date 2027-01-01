#pragma once

// The shapes characters and their clothes are sculpted from, and the pieces of armour more than one of them wears.
// Armour and clothes are built in the space of the part they're worn on: the torso (from the hips), the head (from
// the neck), the thigh (from the hip) and the shin (likewise, below the knee).

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/glm.hpp>

namespace mv {

// Shapes, all as unit primitives placed and stretched: a rounded lump, a tapered limb, a box.
void Lump(MeshBuilder& b, const glm::vec3& at, const glm::vec3& size, const glm::vec4& c, int rings = 5, int segments = 10);
// From `bottom` (width across, depth) up to `top` (scaled by k), along Y.
// A skirt of cloth, open at the bottom and seen from both sides, with enough in it to bend as it's draped over the legs
// (see Drape). Sized as Limb is; `pleated` lets it fall in folds, deeper toward the floor.
void Skirt(MeshBuilder& b, float y0, float y1, float width, float depth, float k, const glm::vec4& c, bool pleated = false);
void Limb(MeshBuilder& b, float y0, float y1, float width, float depth, float k, const glm::vec4& c, float x = 0.0f, float z = 0.0f, int segments = 10);
// Soft stand-ins for boxes and cylinders: the same size, but rounded and smooth-shaded.
void Soft(MeshBuilder& b, const glm::mat4& box, const glm::vec4& c);
void Soft(MeshBuilder& b, const glm::vec3& at, const glm::vec3& size, const glm::vec4& c);
void SoftBand(MeshBuilder& b, const glm::mat4& cylinder, int segments, const glm::vec4& c);
// A box stretched from a to b (sx by sz across).
glm::mat4 Between(const glm::vec3& a, const glm::vec3& b, float sx, float sz);

// The build of whoever's wearing it.
struct Build {
    bool female = false;
    float wide = 1.0f;      // across the body
    float shoulderX = 0.3f; // where the arms join
};

// A rounded breastplate, a ridge down it, lames, tassets and pauldrons.
void AddPlatebody(MeshBuilder& b, const Build& body, const glm::vec4& plate, const glm::vec4& edge, const glm::vec4& strap);
// A rounded dome, cheek guards, a nasal and a crest.
void AddHelmet(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge);
// A hood drawn up over the head and falling to a slack point behind, open at the face, its edge rolled back.
void AddHood(MeshBuilder& b, const glm::vec4& cloth, const glm::vec4& edge);
// A cuisse on the thigh; a poleyn and greave on the shin.
void AddCuisse(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge);
void AddGreave(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge);
// A cloak over everything, hemmed, with a clasp at the throat.
void AddCloak(MeshBuilder& b, const Build& body, const glm::vec4& cloth, const glm::vec4& hem, const glm::vec4& clasp);

} // namespace mv
