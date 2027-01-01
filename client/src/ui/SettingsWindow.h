#pragma once

#include <utility>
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

// The Settings window: switches and sliders, a tab for each kind (Display, Graphics, Camera, Gameplay and Sound).
// Changes take effect straight away.
class SettingsWindow {
public:
    explicit SettingsWindow(const std::string& assetsDirectory);

    void Open() { m_open = true; }
    void Close();
    bool IsOpen() const { return m_open; }
    bool Contains(glm::vec2 pixel) const;
    void ShowTab(std::size_t tab);

    // Mouse input. Returns true if the window used the event.
    bool HandleEvent(const SDL_Event& event, glm::vec2 mouse, GameSettings& settings);
    // True once after any setting was changed.
    bool TakeChanged();
    bool TakeLayoutRequest() { return std::exchange(m_layoutRequested, false); }

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, const GameSettings& settings);

private:
    struct Item {
        std::string section; // the tab it's on
        std::string label;
        bool GameSettings::* toggle = nullptr;
        float GameSettings::* value = nullptr;
        float min = 0.0f, max = 1.0f, step = 0.0f;
        enum class Format { Degrees, Multiplier, Percent } format = Format::Multiplier;
        glm::vec2 controlMin{0.0f}, controlMax{0.0f}; // where its switch or slider was drawn
        ui::Bounds hit;
    };

    struct Tab {
        std::string name;
        int rows = 0;
        ui::Bounds hit;
    };

    bool Shown(const Item& item) const { return item.section == m_tabs[m_tab].name; }
    void LoadFonts(float scale);
    void SetFromMouse(Item& item, float x, GameSettings& settings);
    static std::string FormatValue(const Item& item, float v);

    std::string m_assets;
    std::unique_ptr<Font> m_titleFont, m_tabFont, m_bodyFont;
    float m_fontScale = 0.0f;

    std::vector<Item> m_items; // those on the same tab together
    std::vector<Tab> m_tabs;
    std::size_t m_tab = 0; // stays as it was when the window is opened again
    int m_mostRows = 0;
    bool m_open = false;
    bool m_changed = false;
    int m_dragging = -1; // slider being dragged
    bool m_layoutRequested = false;
    glm::vec2 m_layoutMin{}, m_layoutMax{};
    glm::vec2 m_panelMin{0.0f}, m_panelMax{0.0f}, m_closeMin{0.0f}, m_closeMax{0.0f};
    glm::vec2 m_resetMin{0.0f}, m_resetMax{0.0f}, m_doneMin{0.0f}, m_doneMax{0.0f};
    glm::vec2 m_reportMin{0.0f}, m_reportMax{0.0f};
};

} // namespace mv
