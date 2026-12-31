#pragma once

#include "world/props/PropBuilder.h"

#include <glm/glm.hpp>

namespace mv::dawnwatch {

// Dawnwatch Abbey (mainland::kDawnwatch), the fallen seat of an order of paladins: the Pilgrims' Road from the end of the
// East Avenue, the causeway over the sea, and the abbey in its broken walls on the island at the end of it. The middle of
// the roofless church is left clear: that's where the Oathbroken walk (see game::TutorialSpawns).
void Abbey(PropBuilder& b);

// Whether scenery growing here would stand in the road (`margin` more metres round it).
bool Clears(glm::vec2 p, float margin);

} // namespace mv::dawnwatch
