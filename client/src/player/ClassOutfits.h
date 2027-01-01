#pragma once

// What each class wears and wields: built for one body, in the space of the part it's worn on (see CharacterShapes.h).

#include "player/CharacterShapes.h"

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/shared/game/Classes.h"

#include <glm/glm.hpp>

#include <optional>

namespace mv {

// How a class's weapon is carried and used.
enum class WeaponStyle {
    Blade, // in the right hand, hanging at the side: raised and brought down, for blows and skills alike
    Staff, // stood upright in the left hand: the right gathers light and throws it
    Bow,   // upright in the left hand: raised and drawn
    Instrument, // slung on the back: brought round and played, for blows and skills alike
};
WeaponStyle StyleOf(game::CharacterClass k);

struct ClassOutfit {
    std::optional<Mesh> head, chest, leg, shin, back, weapon;
    std::optional<Mesh> sleeve, glove; // on the upper arm and the forearm, with the chest
    std::optional<Mesh> light; // gathered in the hand as a skill is used
    bool robed = false; // the chest comes with a robe to the ankles
    std::optional<Mesh> arrow; // on the bow's string as it's drawn (Rangers only)
};

// Everything the class has (not None).
ClassOutfit BuildOutfit(game::CharacterClass k, const Build& body);

} // namespace mv
