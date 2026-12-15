#pragma once

#include "miravelle/shared/game/Inventory.h"

#include "miravelle/engine/ui/Canvas.h"

#include <glm/glm.hpp>

#include <string>

namespace mv {

// Little pictures drawn from shapes (until there are painted icons): items in the bag and skills.
void DrawItemIcon(Canvas& canvas, ItemIcon icon, glm::vec2 center, float size);
void DrawSkillIcon(Canvas& canvas, const std::string& skill, glm::vec2 center, float size);

} // namespace mv
