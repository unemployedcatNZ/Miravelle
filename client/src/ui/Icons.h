#pragma once

#include "miravelle/shared/game/Inventory.h"

#include "miravelle/engine/ui/Canvas.h"

#include <glm/glm.hpp>

#include <string>

namespace mv {

// An item's picture by its name in the icon sheet. Spells and trades go by their own keys (ui::DrawIcon).
std::string IconName(ItemIcon icon);
void DrawItemIcon(Canvas& canvas, ItemIcon icon, glm::vec2 center, float size);

} // namespace mv
