#pragma once

// Everything about one character that the server keeps.

#include "miravelle/shared/game/Classes.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/Skills.h"
#include "miravelle/shared/progression/Experience.h"

#include <cstdint>

namespace mv::game {

// Everything about a character that the server keeps (and, later, saves).
struct Character {
    CharacterClass characterClass = CharacterClass::None; // chosen at the end of "Choosing a Path"
    Experience experience;
    Inventory bag;
    Equipment gear; // worn and held, not in the bag
    Toolbelt belt;  // tools carried on the belt (once Ysolde has shown you how), not in the bag
    Bank bank;      // kept at the Bank of Brightwater (once you have an account there)
    SkillBook skills;
    QuestLog quests;
    std::int64_t coins = 0; // the coin pouch: every coin goes here, never in the bag
};

// A new character: level 1, empty bag, and the tutorial's quests not yet started.
Character NewCharacter();

} // namespace mv::game
