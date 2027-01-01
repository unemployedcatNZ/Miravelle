#pragma once

// How each skill looks as it's used: its colour, what flies, and the shapes it's drawn with.

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/shared/game/Spells.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace mv {

// The colours of light skills are made of.
enum class Glow : std::uint8_t { Shadow, Grave, Sun, Song, Steel, Leaf, Ember, Frost, Clear, Count };

// Brighter than white, so it glows.
glm::vec3 GlowColor(Glow g);
Glow GlowOf(game::Spell spell);

// How a strike reaches its target.
enum class Flight : std::uint8_t {
    Bolt,  // a ball of light with a tail, in a shallow arc
    Arrow, // flat and fast
    Fall,  // a hammer of light, from above
    Beam,  // a shaft of light standing over them
    Blow,  // nothing flies: the blade's already there
};
Flight FlightOf(game::Spell spell);

// Built on first use (they need the graphics context).
struct SpellMeshes {
    struct Set {
        std::optional<Mesh> ball, ring; // a unit sphere; a flat ring of radius 1
    };
    std::array<Set, static_cast<std::size_t>(Glow::Count)> glow;
    std::optional<Mesh> arrow, hammer;  // pointing and falling along +Z and -Y
    std::optional<Mesh> ice, brambles;  // round the feet of something held fast
    const Set& Of(Glow g) const { return glow[static_cast<std::size_t>(g)]; }
};
SpellMeshes BuildSpellMeshes();

} // namespace mv
