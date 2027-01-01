#pragma once

#include "miravelle/shared/game/Inventory.h"

#include "miravelle/engine/ui/Canvas.h"

#include <glm/glm.hpp>

#include <string>

namespace mv {

// Pictures of each class's outfit and skills (drawn through Icons.h, which has everything else).
void DrawOutfitIcon(Canvas& canvas, game::CharacterClass kind, OutfitPiece piece, glm::vec2 center, float size);
void DrawClassSpellIcon(Canvas& canvas, const std::string& spell, glm::vec2 center, float size);

} // namespace mv
