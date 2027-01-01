#include "SettingsWindow.h"
#include "Layout.h"
#include "Diagnostics.h"

#include "Theme.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

using namespace ui;

SettingsWindow::SettingsWindow(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
    using F = Item::Format;
    auto toggle = [](std::string section, std::string label, bool GameSettings::* field) {
        Item item;
        item.section = std::move(section);
        item.label = std::move(label);
        item.toggle = field;
        return item;
    };
    auto slider = [](std::string section, std::string label, float GameSettings::* field, float min, float max, float step, F format) {
        Item item;
        item.section = std::move(section);
        item.label = std::move(label);
        item.value = field;
        item.min = min;
        item.max = max;
        item.step = step;
        item.format = format;
        return item;
    };
    m_items = {
        toggle("Display", "Fullscreen", &GameSettings::fullscreen),
        toggle("Display", "Vertical sync", &GameSettings::vsync),
        slider("Display", "Field of view", &GameSettings::fieldOfView, 60.0f, 100.0f, 1.0f, F::Degrees),
        toggle("Graphics", "Ambient occlusion", &GameSettings::ambientOcclusion),
        toggle("Graphics", "Bloom", &GameSettings::bloom),
        toggle("Graphics", "Outlines", &GameSettings::outlines),
        toggle("Graphics", "Light shafts", &GameSettings::lightShafts),
        toggle("Graphics", "Grass", &GameSettings::grass),
        slider("Camera", "Mouse sensitivity", &GameSettings::mouseSensitivity, 0.25f, 3.0f, 0.05f, F::Multiplier),
        slider("Camera", "Arrow-key turn speed", &GameSettings::turnSpeed, 0.25f, 3.0f, 0.05f, F::Multiplier),
        toggle("Camera", "Invert camera tilt", &GameSettings::invertTilt),
        toggle("Gameplay", "Minimap turns with the camera", &GameSettings::rotateMinimap),
        toggle("Gameplay", "Names above characters", &GameSettings::showNames),
        toggle("Gameplay", "Quest tracker", &GameSettings::showQuestTracker),
        toggle("Gameplay", "Auto loot (take everything from a corpse)", &GameSettings::autoLoot),
        slider("Sound", "Music volume", &GameSettings::musicVolume, 0.0f, 1.0f, 0.05f, F::Percent),
        slider("Sound", "Sound effects volume", &GameSettings::soundVolume, 0.0f, 1.0f, 0.05f, F::Percent),
    };
    for (const Item& item : m_items) {
        if (m_tabs.empty() || m_tabs.back().name != item.section) m_tabs.push_back({item.section, 0, {}});
        m_mostRows = std::max(m_mostRows, ++m_tabs.back().rows);
    }
}

void SettingsWindow::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, std::round(26.0f * scale));
    m_tabFont = Font::Load(dir + kFontSemiBold, std::round(14.5f * scale));
    m_bodyFont = Font::Load(dir + kFontRegular, std::round(16.0f * scale));
    m_fontScale = scale;
}

void SettingsWindow::ShowTab(std::size_t tab)
{
    m_tab = std::min(tab, m_tabs.size() - 1);
    m_dragging = -1;
}

void SettingsWindow::Close()
{
    m_open = false;
    m_dragging = -1;
}

bool SettingsWindow::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_panelMin, m_panelMax);
}

bool SettingsWindow::TakeChanged()
{
    const bool changed = m_changed;
    m_changed = false;
    return changed;
}

std::string SettingsWindow::FormatValue(const Item& item, float v)
{
    if (item.format == Item::Format::Degrees) {
        return std::format("{:.0f}\xC2\xB0", v);
    }
    if (item.format == Item::Format::Percent) {
        return v <= 0.0f ? std::string("Off") : std::format("{:.0f}%", v * 100.0f);
    }
    return std::format("{:.2f}\xC3\x97", v);
}

void SettingsWindow::SetFromMouse(Item& item, float x, GameSettings& settings)
{
    const float f = std::clamp((x - item.controlMin.x) / std::max(1.0f, item.controlMax.x - item.controlMin.x), 0.0f, 1.0f);
    float v = item.min + f * (item.max - item.min);
    if (item.step > 0.0f) {
        v = item.min + std::round((v - item.min) / item.step) * item.step;
    }
    v = std::clamp(v, item.min, item.max);
    if (settings.*item.value != v) {
        settings.*item.value = v;
        m_changed = true;
    }
}

bool SettingsWindow::HandleEvent(const SDL_Event& event, glm::vec2 mouse, GameSettings& settings)
{
    if (!m_open) {
        return false;
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (event.button.button != SDL_BUTTON_LEFT || !Contains(mouse)) {
            return false;
        }
        if (Inside(mouse, m_layoutMin, m_layoutMax)) {
            m_layoutRequested = true;
            Close();
            return true;
        }
        if (Inside(mouse, m_closeMin, m_closeMax) || Inside(mouse, m_doneMin, m_doneMax)) {
            Close();
            return true;
        }
        if (m_reportMax.x > m_reportMin.x && Inside(mouse, m_reportMin, m_reportMax)) {
            Diagnostics::Client().ShowExportDialog();
            return true;
        }
        if (Inside(mouse, m_resetMin, m_resetMax)) {
            // Only what's in view: nobody expects the other tabs to change behind their back.
            const GameSettings defaults;
            for (const Item& item : m_items) {
                if (!Shown(item)) continue;
                if (item.toggle) settings.*item.toggle = defaults.*item.toggle;
                else settings.*item.value = defaults.*item.value;
            }
            m_changed = true;
            return true;
        }
        for (std::size_t i = 0; i < m_tabs.size(); ++i) {
            if (!m_tabs[i].hit.Contains(mouse)) continue;
            ShowTab(i);
            return true;
        }
        for (std::size_t i = 0; i < m_items.size(); ++i) {
            Item& item = m_items[i];
            if (!Shown(item) || !item.hit.Contains(mouse)) continue;
            if (item.toggle) {
                settings.*item.toggle = !(settings.*item.toggle);
                m_changed = true;
            } else {
                m_dragging = static_cast<int>(i);
                SetFromMouse(item, mouse.x, settings);
            }
            return true;
        }
        return true;
    }
    case SDL_EVENT_MOUSE_MOTION:
        if (m_dragging >= 0) {
            SetFromMouse(m_items[static_cast<std::size_t>(m_dragging)], mouse.x, settings);
            return true;
        }
        return false;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (m_dragging >= 0 && event.button.button == SDL_BUTTON_LEFT) {
            m_dragging = -1;
            return true;
        }
        return false;
    case SDL_EVENT_MOUSE_WHEEL:
        return Contains(mouse);
    default:
        return false;
    }
}

void SettingsWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, const GameSettings& settings)
{
    if (!m_open) {
        return;
    }
    const Viewport screen(screenWidth, screenHeight);
    const float w = screen.size.x, h = screen.size.y;
    // The same size whichever tab is open: room for the longest, with the footer under it.
    constexpr float kTabsTop = 92.0f, kTabHeight = 40.0f, kRowsTop = kTabsTop + kTabHeight + 14.0f, kRowHeight = 44.0f;
    const float height = kRowsTop + kRowHeight * static_cast<float>(m_mostRows) + 106.0f;
    const float s = screen.Scale(820.0f, 12);
    if (std::abs(s - m_fontScale) > 0.04f) {
        LoadFonts(s);
    }
    if (!m_titleFont || !m_tabFont || !m_bodyFont) {
        return;
    }

    const float rowHeight = kRowHeight * s;
    const auto panel = screen.Centre({640 * s, height * s}, 12);
    m_panelMin = panel.min;
    m_panelMax = panel.max;

    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {w, h}, kBackdrop);
    Panel(canvas, m_panelMin, m_panelMax, s, 16.0f);

    const float left = m_panelMin.x + 32.0f * s;
    const float right = m_panelMax.x - 32.0f * s;
    Emblem(canvas, {left + 19 * s, m_panelMin.y + 42 * s}, 18 * s);
    Title(canvas, *m_titleFont, {left + 55 * s, m_panelMin.y + 26.0f * s}, "Settings", s);

    // Close button.
    const float cb = 32.0f * s;
    m_closeMin = glm::vec2(m_panelMax.x - 20.0f * s - cb, m_panelMin.y + 22.0f * s);
    m_closeMax = m_closeMin + cb;
    m_layoutMin = m_closeMin - glm::vec2(184 * s, 0);
    m_layoutMax = m_closeMax - glm::vec2(48 * s, 0);
    Button(canvas, *m_bodyFont, m_layoutMin, m_layoutMax, "Edit HUD   F2", mouse, ButtonStyle::Secondary, s);
    CloseButton(canvas, m_closeMin, m_closeMax, mouse, s);

    // The tabs, side by side.
    const float tabsTop = m_panelMin.y + kTabsTop * s;
    const float tabWidth = (right - left) / static_cast<float>(m_tabs.size());
    canvas.Rect({left, tabsTop}, {right, tabsTop + kTabHeight * s}, kCard, 9.0f * s);
    for (std::size_t i = 0; i < m_tabs.size(); ++i) {
        Tab& tab = m_tabs[i];
        tab.hit.min = {left + tabWidth * static_cast<float>(i), tabsTop};
        tab.hit.max = tab.hit.min + glm::vec2(tabWidth, kTabHeight * s);
        const bool selected = i == m_tab;
        if (selected) {
            canvas.Rect(tab.hit.min + 3.0f * s, tab.hit.max - 3.0f * s, kCardHover, 7.0f * s, s, kAccent);
        }
        TextCentred(canvas, *m_tabFont, (tab.hit.min + tab.hit.max) * 0.5f, tab.name,
            selected ? kAccent : tab.hit.Contains(mouse) ? kText : kTextDim);
    }

    // Rows: a label on the left, its switch or slider on the right, a card behind the row under the mouse.
    float y = m_panelMin.y + kRowsTop * s;
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        Item& item = m_items[i];
        if (!Shown(item)) continue;
        const float mid = y + rowHeight * 0.5f;
        const glm::vec2 rowMin(left - 12.0f * s, y + 2.0f * s), rowMax(right + 12.0f * s, y + rowHeight - 2.0f * s);
        const bool rowHover = Inside(mouse, rowMin, rowMax) || static_cast<int>(i) == m_dragging;
        if (rowHover) {
            canvas.Rect(rowMin, rowMax, kCard, 8.0f * s);
        }
        TextMid(canvas, *m_bodyFont, left, mid, item.label, rowHover ? kText : glm::vec4(kText.r, kText.g, kText.b, 0.85f));

        if (item.toggle) {
            const bool on = settings.*item.toggle;
            const glm::vec2 pill(42.0f * s, 24.0f * s);
            item.controlMax = {right, mid + pill.y * 0.5f};
            item.controlMin = item.controlMax - pill;
            item.hit = {{item.controlMin.x - 8 * s, y}, {item.controlMax.x + 8 * s, y + rowHeight}};
            Switch(canvas, item.controlMin, item.controlMax, on, item.hit.Contains(mouse), s);
        } else {
            // A slider: a thin track filled up to the value, a knob, and the value beside it.
            const float v = settings.*item.value;
            const float f = (v - item.min) / (item.max - item.min);
            const float valueWidth = 64.0f * s;
            item.controlMax = {right - valueWidth, mid + 2.0f * s};
            item.controlMin = {item.controlMax.x - 200.0f * s, mid - 2.0f * s};
            item.hit = {{item.controlMin.x - 8 * s, y}, {item.controlMax.x + 8 * s, y + rowHeight}};
            const bool hover = static_cast<int>(i) == m_dragging || item.hit.Contains(mouse);
            canvas.Rect(item.controlMin, item.controlMax, kTrack, 2.0f * s);
            const float kx = item.controlMin.x + f * (item.controlMax.x - item.controlMin.x);
            canvas.Gradient(item.controlMin, {kx, item.controlMax.y}, kGold, kStar, 2.0f * s, true);
            const float r = (hover ? 9.0f : 7.5f) * s;
            if (hover) {
                canvas.Rect(glm::vec2(kx, mid) - r - 5.0f * s, glm::vec2(kx, mid) + r + 5.0f * s, kAccentSoft, r + 5.0f * s);
            }
            canvas.Rect(glm::vec2(kx, mid) - r, glm::vec2(kx, mid) + r, kPanelSolid, r, s, kStar);
            Stud(canvas, {kx, mid}, r * 0.74f, kStar);
            const std::string text = FormatValue(item, v);
            const float tw = m_bodyFont->Measure(text);
            TextMid(canvas, *m_bodyFont, right - tw, mid, text, kTextDim);
        }
        y += rowHeight;
    }

    // Footer: Restore defaults on the left, Done on the right.
    const float by = m_panelMax.y - 28.0f * s - 40.0f * s;
    canvas.Rect({m_panelMin.x + 1.0f, by - 20.0f * s}, {m_panelMax.x - 1.0f, by - 19.0f * s}, kDivider);
    const float resetW = m_bodyFont->Measure("Restore defaults") + 36.0f * s;
    m_resetMin = {left, by};
    m_resetMax = m_resetMin + glm::vec2(resetW, 40.0f * s);
    Button(canvas, *m_bodyFont, m_resetMin, m_resetMax, "Restore defaults", mouse, ButtonStyle::Secondary, s);
    const float doneW = m_bodyFont->Measure("Done") + 56.0f * s;
    m_doneMax = {right, by + 40.0f * s};
    m_doneMin = m_doneMax - glm::vec2(doneW, 40.0f * s);
    Button(canvas, *m_bodyFont, m_doneMin, m_doneMax, "Done", mouse, ButtonStyle::Primary, s);
    m_reportMin = {m_resetMax.x + 12.0f * s, by};
    m_reportMax = {m_doneMin.x - 12.0f * s, m_doneMax.y};
    if (m_reportMax.x - m_reportMin.x >= m_bodyFont->Measure("Diagnostics") + 12.0f * s)
        Button(canvas, *m_bodyFont, m_reportMin, m_reportMax, "Diagnostics", mouse, ButtonStyle::Secondary, s);
    else m_reportMax = m_reportMin;
    canvas.End();
}

} // namespace mv
