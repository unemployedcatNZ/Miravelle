#pragma once

#include "world/props/PropBuilder.h"

#include <glm/glm.hpp>

namespace mv::greymarsh {

// Greymarsh Hospital (mainland::kHospital), abandoned long ago: the lane down to it from Physician's Turn, its railed
// grounds and burial plot, and the hospital, its great ward standing open to the sky where the roof has come in. The
// middle of the ward is left clear: that's where the ghosts drift (see game::TutorialSpawns).
void Hospital(PropBuilder& b);

// Whether scenery growing here would stand in the lane or the hospital's grounds (`margin` more metres round them).
bool Clears(glm::vec2 p, float margin);

} // namespace mv::greymarsh
