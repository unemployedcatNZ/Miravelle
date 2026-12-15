#pragma once

#include "SidePanel.h"
#include "miravelle/shared/game/Skills.h"

namespace mv {

// Skills (K): each skill you've discovered, with its level and progress to the next.
class SkillsWindow : public SidePanel {
public:
    explicit SkillsWindow(const std::string& assetsDirectory);

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const SkillBook& skills);
};

} // namespace mv
