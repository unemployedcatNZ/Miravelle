#pragma once

// How the creatures drawn as people look, by kind.

#include "player/CharacterModel.h"

#include <string>

namespace mv {

inline constexpr float kGoblinScale = 0.72f;

// How big a goblin is drawn, against a person: raiders are small; the Goblin General towers over everyone.
float GoblinScale(const std::string& kind);

// Green-skinned raiders in patched, muddy rags; the general in blackened plate and the Dragon's red.
CharacterAppearance GoblinLook(std::uint32_t id, const std::string& kind);

} // namespace mv
