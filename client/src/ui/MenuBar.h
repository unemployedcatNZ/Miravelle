#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace mv {

// The row of menu buttons in the bottom-right corner of the screen. Each opens a window
// (the Quest Log for now). A button can be highlighted to draw a new player's eye to it.
class MenuBar {
public:
    enum class Icon { QuestLog, Settings, Skills, Bag, Character, Report, Staff, Power };

    struct Button {
        std::string id;
        std::string label; // tooltip, e.g. "Quest Log"
        std::string key;   // shortcut shown in the tooltip, e.g. "Q" (empty for none)
        Icon icon;
        bool highlighted = false; // glows and shows a "!" until it's next used
        bool active = false;      // its window is open
        int count = 0;            // a red number on the corner (e.g. open reports); 0 shows none
    };

    explicit MenuBar(const std::string& assetsDirectory);

    void Add(Button button) { m_buttons.push_back(std::move(button)); }
    // Puts a button just before another (at the end if there's no such button). Nothing if it's already there.
    void Insert(Button button, const std::string& beforeId);
    void Remove(const std::string& id);
    Button* Find(const std::string& id);

    // The id of the button under the pixel, or empty.
    std::string ButtonAt(glm::vec2 pixel) const;
    bool Contains(glm::vec2 pixel) const;
    // Screen rectangle of a button, as drawn last frame (for pointing tips at it).
    bool ButtonRect(const std::string& id, glm::vec2& min, glm::vec2& max) const;

    // The bar's screen rectangle, as drawn last frame.
    glm::vec2 BarMin() const { return m_barMin; }
    glm::vec2 BarMax() const { return m_barMax; }

    glm::vec2 Size() const;
    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, float time, glm::vec2 origin);

private:
    void DrawIcon(Canvas& canvas, Icon icon, glm::vec2 center, float size, bool lit);

    std::unique_ptr<Font> m_font, m_keyFont, m_badgeFont;
    std::vector<Button> m_buttons;
    std::vector<glm::vec4> m_rects; // min.xy, max.xy per button, from the last draw
    glm::vec2 m_barMin{0.0f}, m_barMax{0.0f};
};

} // namespace mv
