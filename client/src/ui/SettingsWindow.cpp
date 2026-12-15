#include "SettingsWindow.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

namespace {

const glm::vec4 kInk{0.24f, 0.15f, 0.08f, 1.0f};
const glm::vec4 kInkFaded{0.24f, 0.15f, 0.08f, 0.55f};
const glm::vec4 kInkFaint{0.24f, 0.15f, 0.08f, 0.22f};
const glm::vec4 kRedInk{0.55f, 0.13f, 0.08f, 1.0f};
const glm::vec4 kPaper{0.93f, 0.86f, 0.7f, 0.98f};
const glm::vec4 kPaperLight{0.97f, 0.92f, 0.8f, 1.0f};
const glm::vec4 kPaperDark{0.84f, 0.74f, 0.55f, 1.0f};
const glm::vec4 kLeather{0.17f, 0.1f, 0.055f, 0.97f};
const glm::vec4 kGilt{0.62f, 0.47f, 0.24f, 1.0f};

bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

} // namespace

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
        slider("Camera", "Mouse sensitivity", &GameSettings::mouseSensitivity, 0.25f, 3.0f, 0.05f, F::Multiplier),
        slider("Camera", "Arrow-key turn speed", &GameSettings::turnSpeed, 0.25f, 3.0f, 0.05f, F::Multiplier),
        toggle("Camera", "Invert camera tilt", &GameSettings::invertTilt),
        toggle("Interface", "Minimap turns with the camera", &GameSettings::rotateMinimap),
        toggle("Interface", "Names above characters", &GameSettings::showNames),
        toggle("Interface", "Quest tracker", &GameSettings::showQuestTracker),
    };
}

void SettingsWindow::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + "Cinzel.ttf", std::round(30.0f * scale));
    m_headingFont = Font::Load(dir + "Cinzel.ttf", std::round(18.0f * scale));
    m_bodyFont = Font::Load(dir + "EBGaramond.ttf", std::round(20.0f * scale));
    m_smallFont = Font::Load(dir + "EBGaramond.ttf", std::round(16.0f * scale));
    m_fontScale = scale;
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
        if (Inside(mouse, m_closeMin, m_closeMax) || Inside(mouse, m_doneMin, m_doneMax)) {
            Close();
            return true;
        }
        if (Inside(mouse, m_resetMin, m_resetMax)) {
            settings = GameSettings{};
            m_changed = true;
            return true;
        }
        for (std::size_t i = 0; i < m_items.size(); ++i) {
            Item& item = m_items[i];
            // A little slack around the controls makes them easier to hit.
            const glm::vec2 slack(8.0f * m_fontScale, 10.0f * m_fontScale);
            if (!Inside(mouse, item.controlMin - slack, item.controlMax + slack)) {
                continue;
            }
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
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    if (std::abs(s - m_fontScale) > 0.04f) {
        LoadFonts(s);
    }
    if (!m_titleFont || !m_headingFont || !m_bodyFont || !m_smallFont) {
        return;
    }

    // Size the window to its contents.
    const float rowHeight = 40.0f * s;
    const float sectionHeight = 44.0f * s;
    int sections = 0;
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        if (i == 0 || m_items[i].section != m_items[i - 1].section) {
            ++sections;
        }
    }
    const float contentHeight = static_cast<float>(sections) * sectionHeight + static_cast<float>(m_items.size()) * rowHeight;
    const glm::vec2 size(std::min(640.0f * s, w - 40.0f * s), contentHeight + 150.0f * s);
    m_panelMin = (glm::vec2(w, h) - size) * 0.5f + glm::vec2(0.0f, 10.0f * s);
    m_panelMax = m_panelMin + size;

    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {w, h}, {0.0f, 0.0f, 0.0f, 0.3f});
    canvas.Rect(m_panelMin + 6.0f * s, m_panelMax + 6.0f * s, {0.0f, 0.0f, 0.0f, 0.4f}, 16.0f * s);
    canvas.Rect(m_panelMin, m_panelMax, kLeather, 16.0f * s, 2.0f * s, kGilt);
    const glm::vec2 pageMin = m_panelMin + 12.0f * s, pageMax = m_panelMax - 12.0f * s;
    canvas.Rect(pageMin, pageMax, kPaper, 8.0f * s, 1.0f * s, kInkFaded);

    // Title banner.
    const std::string title = "Settings";
    const float titleWidth = m_titleFont->Measure(title) + 60.0f * s;
    const glm::vec2 bannerMin((m_panelMin.x + m_panelMax.x - titleWidth) * 0.5f, m_panelMin.y - 24.0f * s);
    const glm::vec2 bannerMax = bannerMin + glm::vec2(titleWidth, 50.0f * s);
    canvas.Rect(bannerMin + 2.0f * s, bannerMax + 2.0f * s, {0.0f, 0.0f, 0.0f, 0.35f}, 8.0f * s);
    canvas.Rect(bannerMin, bannerMax, kPaperLight, 8.0f * s, 2.0f * s, kInk);
    canvas.Text(*m_titleFont, {bannerMin.x + 30.0f * s, (bannerMin.y + bannerMax.y) * 0.5f - m_titleFont->LineHeight() * 0.5f}, title, kRedInk);

    // Close button.
    const float cb = 30.0f * s;
    m_closeMax = glm::vec2(m_panelMax.x + 8.0f * s, m_panelMin.y - 8.0f * s) + glm::vec2(0.0f, cb);
    m_closeMin = m_closeMax - cb;
    canvas.Rect(m_closeMin, m_closeMax, Inside(mouse, m_closeMin, m_closeMax) ? kRedInk : kLeather, cb * 0.5f, 2.0f * s, kGilt);
    const float xw = m_headingFont->Measure("X");
    canvas.Text(*m_headingFont, {(m_closeMin.x + m_closeMax.x - xw) * 0.5f, (m_closeMin.y + m_closeMax.y) * 0.5f - m_headingFont->LineHeight() * 0.5f},
        "X", kPaperLight);

    // Rows: a label on the left, its switch or slider on the right.
    const float left = pageMin.x + 36.0f * s;
    const float right = pageMax.x - 36.0f * s;
    float y = pageMin.y + 40.0f * s;
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        Item& item = m_items[i];
        if (i == 0 || item.section != m_items[i - 1].section) {
            canvas.Text(*m_headingFont, {left, y + 10.0f * s}, item.section, kRedInk);
            const float hw = m_headingFont->Measure(item.section);
            const float ly = y + 10.0f * s + m_headingFont->LineHeight() * 0.55f;
            canvas.Rect({left + hw + 14.0f * s, ly}, {right, ly + 1.0f * s}, kInkFaint);
            y += sectionHeight;
        }
        const float mid = y + rowHeight * 0.5f;
        canvas.Text(*m_bodyFont, {left + 12.0f * s, mid - m_bodyFont->LineHeight() * 0.5f}, item.label, kInk);

        if (item.toggle) {
            // A switch: a pill with a knob, red when on.
            const bool on = settings.*item.toggle;
            const glm::vec2 pill(50.0f * s, 26.0f * s);
            item.controlMax = {right, mid + pill.y * 0.5f};
            item.controlMin = item.controlMax - pill;
            const bool hover = Inside(mouse, item.controlMin - 8.0f * s, item.controlMax + 8.0f * s);
            canvas.Rect(item.controlMin, item.controlMax, on ? kRedInk : kPaperDark, pill.y * 0.5f, 1.5f * s, hover ? kInk : kInkFaded);
            const float r = pill.y * 0.5f - 4.0f * s;
            const glm::vec2 knob(on ? item.controlMax.x - pill.y * 0.5f : item.controlMin.x + pill.y * 0.5f, mid);
            canvas.Rect(knob - r, knob + r, kPaperLight, r, 1.0f * s, kInkFaded);
            const std::string state = on ? "On" : "Off";
            const float sw = m_smallFont->Measure(state);
            canvas.Text(*m_smallFont, {item.controlMin.x - sw - 12.0f * s, mid - m_smallFont->LineHeight() * 0.5f}, state, on ? kInk : kInkFaded);
        } else {
            // A slider: a track filled up to the value, a knob, and the value beside it.
            const float v = settings.*item.value;
            const float f = (v - item.min) / (item.max - item.min);
            const float valueWidth = 64.0f * s;
            item.controlMax = {right - valueWidth, mid + 4.0f * s};
            item.controlMin = {item.controlMax.x - 220.0f * s, mid - 4.0f * s};
            const bool hover = static_cast<int>(i) == m_dragging || Inside(mouse, item.controlMin - glm::vec2(8.0f, 10.0f) * s, item.controlMax + glm::vec2(8.0f, 10.0f) * s);
            canvas.Rect(item.controlMin, item.controlMax, kPaperDark, 4.0f * s, 1.0f * s, kInkFaded);
            const float kx = item.controlMin.x + f * (item.controlMax.x - item.controlMin.x);
            canvas.Rect(item.controlMin, {kx, item.controlMax.y}, kRedInk, 4.0f * s);
            const float r = (hover ? 11.0f : 9.5f) * s;
            canvas.Rect(glm::vec2(kx, mid) - r, glm::vec2(kx, mid) + r, kPaperLight, r, 2.0f * s, hover ? kRedInk : kInk);
            const std::string text = FormatValue(item, v);
            const float tw = m_bodyFont->Measure(text);
            canvas.Text(*m_bodyFont, {right - tw, mid - m_bodyFont->LineHeight() * 0.5f}, text, kInk);
        }
        y += rowHeight;
    }

    // Footer: Restore defaults on the left, Done on the right.
    auto button = [&](const std::string& label, glm::vec2& min, glm::vec2& max, float x, bool alignRight) {
        const float bw = m_bodyFont->Measure(label) + 40.0f * s;
        const float by = pageMax.y - 58.0f * s;
        min = {alignRight ? x - bw : x, by};
        max = min + glm::vec2(bw, 38.0f * s);
        const bool hover = Inside(mouse, min, max);
        canvas.Rect(min, max, hover ? kRedInk : kPaperLight, 7.0f * s, 1.5f * s, hover ? kRedInk : kInk);
        canvas.Text(*m_bodyFont, {min.x + 20.0f * s, (min.y + max.y) * 0.5f - m_bodyFont->LineHeight() * 0.5f}, label, hover ? kPaperLight : kInk);
    };
    button("Restore defaults", m_resetMin, m_resetMax, left, false);
    button("Done", m_doneMin, m_doneMax, right, true);
    const std::string hint = "Changes are saved automatically";
    const float hw = m_smallFont->Measure(hint);
    const float hx = (m_resetMax.x + m_doneMin.x - hw) * 0.5f;
    if (hx > m_resetMax.x + 10.0f * s) {
        canvas.Text(*m_smallFont, {hx, (m_resetMin.y + m_resetMax.y) * 0.5f - m_smallFont->LineHeight() * 0.5f}, hint, kInkFaded);
    }
    canvas.End();
}

} // namespace mv
