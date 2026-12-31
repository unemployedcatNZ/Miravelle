#pragma once

// Who has a toolbelt and a bank account, and where the bank can be used.

#include "miravelle/shared/game/Character.h"

#include <glm/glm.hpp>

#include <string>

namespace mv::game {

// The Keeper of the Stones: Ysolde shows you how to bind your tools to a toolbelt, so they take no room in the bag.
// From then on every tool you carry goes on it; a better one of a kind takes the old one's place, which goes back
// in the bag.
inline constexpr const char* kToolbeltQuest = "the_keeper_of_the_stones";
bool HasToolbelt(const Character& c);
// A Word with the Tellers: Ysolde sends you to the Bank of Brightwater, and any teller there opens an account for
// you. From then on talking to a teller opens the bank.
inline constexpr const char* kBankQuest = "a_word_with_the_tellers";
bool HasBank(const Character& c);
// One of the bank's tellers (anyone at the counter can open the bank for you).
bool IsTeller(const std::string& npc);
// Standing close enough to a teller to use the bank (the server checks this before every bank action).
bool NearTeller(glm::vec2 position);

} // namespace mv::game
