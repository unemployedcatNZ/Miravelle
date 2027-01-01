#pragma once

#include "Layout.h"

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/shared/progression/Experience.h"

namespace mv::ui {

// Drawing only. The caller supplies the current animation state and portrait textures.
struct Hud {
    Canvas& canvas;
    const Font& regular;
    const Font& bold;
    const Font* plate;

    void ExperienceBar(int screenWidth, int screenHeight, Bounds area, glm::vec2 mouse,
                       const Experience& xp, float shown) const;
    void Frame(glm::vec2 min, unsigned portrait, const std::string& name, int level, int health,
               int maxHealth, bool dead, bool hostile, int mana = 0, int maxMana = 0) const;
};

} // namespace mv::ui
