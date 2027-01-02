#pragma once

#include "miravelle/engine/render/Picture.h"
#include "miravelle/engine/ui/Canvas.h"

#include <glm/glm.hpp>

#include <string>
#include <string_view>
#include <unordered_map>

namespace mv::ui {

// The interface's painted glass (drawn by scripts/ui-art): the leaded pieces of windows, every icon, and the great window
// of the loading and login screens. Make one while there's a graphics context; the drawing functions use whichever there is.
class Art {
public:
    explicit Art(const std::string& assetsDirectory);
    ~Art();
    Art(const Art&) = delete;
    Art& operator=(const Art&) = delete;

    static const Art* Current() { return s_current; }

    Picture frames;
    Picture quarry;
    Picture window; // transparency says when each pane lights
    Picture icons;

    // An icon by its name in icons.txt. Draws nothing if there isn't one.
    void Icon(Canvas& canvas, std::string_view name, glm::vec2 centre, float size, const glm::vec4& tint) const;

private:
    std::unordered_map<std::string, int> m_iconIndex;
    glm::ivec2 m_iconGrid{1};
    static const Art* s_current;
};

void DrawIcon(Canvas& canvas, std::string_view name, glm::vec2 centre, float size, const glm::vec4& tint = glm::vec4(1.0f));

// The great window over the whole screen, cropped to fit, lit as far as `progress` (0 to 1).
void DrawGreatWindow(Canvas& canvas, glm::vec2 screen, float progress);

} // namespace mv::ui
