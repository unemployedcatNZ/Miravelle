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

} // namespace mv::game
