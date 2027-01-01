#pragma once

// Quests under way: objectives ticked off, tracked and given up.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <string>

namespace mv::game {

// Ticks quest objectives that depend on what you carry. Called after every change.
void UpdateObjectives(Character& c);
// What the quest tracker shows for a quest: its current objective, with a count where there's one ("... (2/4)").
std::string TrackedObjective(const Character& c, const std::string& quest);
// The Quest Log's story of a finished quest: where there was a path to choose, the one they chose.
std::string CompletedStory(const Character& c, const std::string& quest);
// Gives up a quest under way: it goes back to not started (to be taken up again from whoever gave it),
// and whatever it handed over on accepting is taken back, so taking it again doesn't hand out a second.
// False if the quest isn't under way.
bool AbandonQuest(Character& c, const std::string& quest, Events& events);

} // namespace mv::game
