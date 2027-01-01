#pragma once

// Developer shortcuts (offline, or on a --dev server).

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Quest.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mv::game {

struct DevSetup {
    std::int64_t xp = 0;
    std::vector<std::pair<std::string, int>> items;
    std::vector<std::pair<std::string, QuestStage>> quests;
    bool Empty() const { return xp <= 0 && items.empty() && quests.empty(); }
};

void ApplyDevSetup(Character& c, const DevSetup& setup);

// Puts a character at Choosing a Path, as if they had played up to it: every quest before it is done, with the skills and
// gear those give, and they are at least kPathLevel. Someone who already has a class gives it up, with its outfit and its
// quest, so each class can be tried in turn.
inline constexpr int kPathLevel = 10;
void StartChoosingPath(Character& c);

} // namespace mv::game
