#pragma once
#include "Layout.h"

#include "settings/GameSettings.h"

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

union SDL_Event;

namespace mv {

// The Settings window: Display, Camera and Interface options as switches and sliders.
// Changes take effect straight away.
class SettingsWindow {
public:
    explicit SettingsWindow(const std::string& assetsDirectory);

    void Open() { m_open = true; }
    void Close();
    bool IsOpen() const { return m_open; }
    bool Contains(glm::vec2 pixel) const;

    // Mouse input. Returns true if the window used the event.
    bool HandleEvent(const SDL_Event& event, glm::vec2 mouse, GameSettings& settings);
    // True once after any setting was changed.
    bool TakeChanged();

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, const GameSettings& settings);

private:
    struct Item {
        std::string section; // starts a new section when it differs from the item before
        std::string label;
        bool GameSettings::* toggle = nullptr;
        float GameSettings::* value = nullptr;
        float min = 0.0f, max = 1.0f, step = 0.0f;
        enum class Format { Degrees, Multiplier, Percent } format = Format::Multiplier;
        glm::vec2 controlMin{0.0f}, controlMax{0.0f}; // where its switch or slider was drawn
        ui::Bounds hit;
    };

    void LoadFonts(float scale);
    void SetFromMouse(Item& item, float x, GameSettings& settings);
    static std::string FormatValue(const Item& item, float v);

    std::string m_assets;
    std::unique_ptr<Font> m_titleFont, m_headingFont, m_bodyFont, m_smallFont;
    float m_fontScale = 0.0f;

    std::vector<Item> m_items;
    bool m_open = false;
    bool m_changed = false;
    int m_dragging = -1; // slider being dragged
    glm::vec2 m_panelMin{0.0f}, m_panelMax{0.0f}, m_closeMin{0.0f}, m_closeMax{0.0f};
    glm::vec2 m_resetMin{0.0f}, m_resetMax{0.0f}, m_doneMin{0.0f}, m_doneMax{0.0f};
    glm::vec2 m_reportMin{0.0f}, m_reportMax{0.0f};
};

} // namespace mv
