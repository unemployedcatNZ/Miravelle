#include "app/MiravelleClient.h"
#include "ui/Theme.h"

#include <SDL3/SDL.h>

namespace mv {
namespace {
struct Toolbar {
    ui::Bounds panel, reset, cancel, save;
    explicit Toolbar(glm::vec2 screen)
    {
        const auto p = glm::round(screen * 0.5f) - glm::vec2(295, 49);
        panel = {p, p + glm::vec2(590, 98)};
        reset = {p + glm::vec2(230, 14), p + glm::vec2(340, 52)};
        cancel = {p + glm::vec2(350, 14), p + glm::vec2(450, 52)};
        save = {p + glm::vec2(460, 14), p + glm::vec2(574, 52)};
    }
};
}

void MiravelleClient::EditHud()
{
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_rightDragged = -1;
    m_settingsWindow->Close();
    m_worldMap->Close();
    m_journal->Close();
    m_logoutMenu->Close();
    m_bagWindow->CloseMenu();
    m_editLayout = m_settings.layout;
    m_dragHud = -1;
    m_focusHud = 0;
}

void MiravelleClient::HandleHudEdit(const SDL_Event& event)
{
    const glm::vec2 screen(GetWindow().PixelWidth(), GetWindow().PixelHeight());
    const Toolbar bar(screen);
    const auto mouse = CursorPixels();
    const auto move = [&](glm::vec2 at) {
        const auto& b = m_hud.boxes[m_focusHud];
        m_editLayout->Move(static_cast<ui::Widget>(m_focusHud), screen, at, b.max - b.min);
    };
    const auto save = [&] {
        m_settings.layout = *m_editLayout;
        if (!m_settingsPath.empty()) m_settings.Save(m_settingsPath);
        m_editLayout.reset();
    };
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) m_dragHud = -1;
    if (event.type == SDL_EVENT_KEY_DOWN) {
        const auto key = event.key.key;
        if (key == SDLK_ESCAPE) { m_editLayout.reset(); return; }
        if (m_dragHud >= 0) return;
        if (!event.key.repeat && (key == SDLK_RETURN || key == SDLK_F2)) { save(); return; }
        if (key == SDLK_TAB) m_focusHud = (m_focusHud + 1) % int(m_hud.boxes.size());
        const glm::vec2 delta((key == SDLK_RIGHT) - (key == SDLK_LEFT), (key == SDLK_DOWN) - (key == SDLK_UP));
        if (delta != glm::vec2(0)) move(m_hud.boxes[m_focusHud].min + delta * ((event.key.mod & SDL_KMOD_SHIFT) ? 10.f : 1.f));
    }
    if (m_dragHud >= 0) {
        if (event.type == SDL_EVENT_MOUSE_MOTION) move(mouse - m_dragOffset);
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) {
            move(mouse - m_dragOffset);
            m_dragHud = -1;
        }
        return;
    }
    if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN) return;
    if (event.button.button == SDL_BUTTON_LEFT && bar.panel.Contains(mouse) && !SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_SPACE]) {
        if (bar.save.Contains(mouse)) save();
        else if (bar.cancel.Contains(mouse)) m_editLayout.reset();
        else if (bar.reset.Contains(mouse)) *m_editLayout = {};
        return;
    }
    for (int i = int(m_hud.boxes.size()) - 1; i >= 0; --i) {
        if (!m_hud.boxes[i].Contains(mouse)) continue;
        m_focusHud = i;
        if (event.button.button == SDL_BUTTON_RIGHT) m_editLayout->positions[i].reset();
        if (event.button.button == SDL_BUTTON_LEFT) {
            m_dragHud = i;
            m_dragOffset = mouse - m_hud.boxes[i].min;
        }
        break;
    }
}

void MiravelleClient::DrawHudEdit(int width, int height)
{
    using namespace ui;
    if (!m_hudFont || !m_bannerFont) return;
    auto& canvas = *m_canvas;
    const glm::vec2 screen(width, height);
    const auto mouse = CursorPixels();
    canvas.Begin(width, height);
    canvas.Rect({0,0}, screen, WithAlpha(kBackdrop, 0.48f));
    for (float x = std::fmod(screen.x * .5f,40.f); x < screen.x; x += 40)
        canvas.Line({x, 0}, {x, screen.y}, 1, WithAlpha(kText, .09f));
    for (float y = std::fmod(screen.y * .5f,40.f); y < screen.y; y += 40)
        canvas.Line({0, y}, {screen.x, y}, 1, WithAlpha(kText, .09f));
    for (int i = 0; i < int(m_hud.boxes.size()); ++i) {
        const auto& b = m_hud.boxes[i];
        const bool active = i == m_focusHud;
        const auto ink = active ? kAccent : kInfo;
        canvas.Rect(b.min, b.max, WithAlpha(ink, active ? .19f : .08f), 9, active ? 2.f : 1.f, ink);
        const auto mid = glm::round((b.min + b.max) * .5f);
        const glm::vec2 half(26 + m_hudFont->Measure(kHudLabels[i]) * .5f, 15);
        canvas.Rect(mid - half, mid + half, kPanelSolid, 15, 1, ink);
        TextCentred(canvas, *m_hudFont, mid, kHudLabels[i], ink);
        for (float y : {-4.f, 0.f, 4.f}) {
            const auto dot = mid + glm::vec2(12 - half.x, y);
            canvas.Line(dot, dot + glm::vec2(4, 0), 1.5f, ink);
        }
    }
    if (m_dragHud < 0 && !SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_SPACE]) {
        const Toolbar bar(screen);
        Panel(canvas, bar.panel.min, bar.panel.max);
        TextMid(canvas, *m_bannerFont, bar.panel.min.x + 22, bar.panel.min.y + 33, "Arrange HUD", kAccent);
        Button(canvas, *m_hudFont, bar.reset.min, bar.reset.max, "Reset all", mouse);
        Button(canvas, *m_hudFont, bar.cancel.min, bar.cancel.max, "Cancel", mouse);
        Button(canvas, *m_hudFont, bar.save.min, bar.save.max, "Save", mouse, ButtonStyle::Primary);
        TextCentred(canvas, *m_hudFont, bar.panel.min + glm::vec2(295, 73),
            "Drag to move   /   Right-click resets   /   Tab + arrows   /   Hold Space to hide", kTextDim);
    }
    canvas.End();
}
} // namespace mv
