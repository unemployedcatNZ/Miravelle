#pragma once

#include "world/props/PropBuilder.h"

namespace mv::rogues {

// The rogues' camp in the crags east of the castle (mainland::kRogueCamp): a hollow walled in by rock, tents and
// smaller fires round its edge and the big fire at the back before their chief's pavilion, where the loot is heaped; a
// spiked palisade and a lookout tower at its mouth, and a track marked with ragged flags down to the East Avenue.
// The middle is left open: that's where the rogues walk (see game::TutorialSpawns).
void Camp(PropBuilder& b);

// Whether scenery growing here would stand in the camp or on its track (`margin` more metres round about).
bool Clears(glm::vec2 p, float margin);

} // namespace mv::rogues
