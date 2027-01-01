#include "ui/AccountScreen.h"

#include "player/Looks.h"
#include "ui/AccountScreenParts.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

// Drawing the login and character screens.
namespace mv {

using namespace ui;

bool AccountScreen::DrawButton(Canvas& canvas, glm::vec2 min, glm::vec2 max, const std::string& label, glm::vec2 mouse, bool enabled,
    bool primary, std::function<void()> click)
{
    const float s = m_fontScale;
    const bool hover = ui::Button(canvas, *m_headingFont, min, max, label, mouse, primary ? ButtonStyle::Primary : ButtonStyle::Secondary, s, enabled);
    if (enabled) m_buttons.push_back({min, max, std::move(click)});
    return hover;
}

void AccountScreen::DrawField(Canvas& canvas, glm::vec2 min, glm::vec2 max, const std::string& label, const TextField& field, bool focused,
    bool secret, float time, int index)
{
    const float s = m_fontScale;
    canvas.Text(*m_smallFont, {min.x, min.y - m_smallFont->LineHeight() - 6.0f * s}, label, kTextDim);
    canvas.Rect(min, max, focused ? glm::vec4(0.0f, 0.0f, 0.0f, 0.35f) : glm::vec4(0.0f, 0.0f, 0.0f, 0.25f), 8.0f * s, 1.0f * s,
        focused ? kStar : kBorder);
    if (focused) {
        canvas.Shadow(min, max, WithAlpha(kStar, 0.10f), 8.0f * s, 4.0f * s);
    }
    std::string shown = field.Text();
    std::size_t caret = field.Caret();
    if (secret) {
        std::size_t count = 0;
        for (std::size_t i = 0; i < shown.size(); ++i) count += (static_cast<unsigned char>(shown[i]) & 0xC0) != 0x80;
        std::size_t before = 0;
        for (std::size_t i = 0; i < caret; ++i) before += (static_cast<unsigned char>(shown[i]) & 0xC0) != 0x80;
        shown.assign(count, '*');
        caret = before;
    }
    const glm::vec2 textAt(min.x + 14.0f * s, (min.y + max.y) * 0.5f - m_bodyFont->LineHeight() * 0.5f);
    canvas.PushClip(min + 2.0f * s, max - 2.0f * s);
    const float caretX = textAt.x + m_bodyFont->Measure(std::string_view(shown).substr(0, caret));
    const float shift = std::max(0.0f, caretX - (max.x - 14.0f * s));
    canvas.Text(*m_bodyFont, textAt - glm::vec2(shift, 0.0f), shown, kText);
    if (focused && std::fmod(time, 1.0f) < 0.6f) {
        canvas.Rect({caretX - shift, textAt.y + 2.0f * s}, {caretX - shift + 1.5f * s, textAt.y + m_bodyFont->LineHeight() - 2.0f * s}, kAccent);
    }
    canvas.PopClip();
    if (static_cast<int>(m_fieldRects.size()) <= index) m_fieldRects.resize(static_cast<std::size_t>(index) + 1);
    m_fieldRects[static_cast<std::size_t>(index)] = {min.x, min.y, max.x, max.y};
}

void AccountScreen::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, float time)
{
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const Viewport screen(screenWidth, screenHeight);
    const float s = screen.Scale();
    if (std::abs(s - m_fontScale) > 0.04f) LoadFonts(s);
    if (!m_titleFont || !m_headingFont || !m_bodyFont || !m_smallFont) return;
    m_buttons.clear();
    m_fieldRects.clear();
    m_rowRects.clear();

    canvas.Begin(screenWidth, screenHeight);
    // A chart of the night sky behind the account controls, fading into the live world.
    const float panelWidth = 460.0f * s;
    const float panelHeight = (m_page == Page::Login ? 380.0f : m_page == Page::Characters ? 520.0f : 500.0f) * s;
    const auto panel = screen.Place({64 * s, (h - panelHeight) * 0.5f + 44 * s}, {panelWidth, panelHeight}, 12 * s);
    const auto panelMin = panel.min, panelMax = panel.max;
    const float cx = (panelMin.x + panelMax.x) * 0.5f;
    canvas.Gradient({0, 0}, {w * 0.74f, h}, kPanelSolid, WithAlpha(kPanel, 0.0f), 0.0f, true);
    canvas.Gradient({0, h * 0.6f}, {w, h}, WithAlpha(kPanel, 0.0f), WithAlpha(kPanel, 0.65f));
    const glm::vec2 pole(cx, panelMin.y - 109.0f * s);
    for (float r : {238.0f, 246.0f, 342.0f})
        Orbit(canvas, pole, r * s, s, WithAlpha(kGold, 0.17f));
    for (int i = 1; i < 136; ++i) {
        const glm::vec2 p(static_cast<float>((i * 389) % 670) * s, h * std::fmod(i * 0.618034f, 1.0f));
        const float light = 0.55f + 0.28f * std::sin(time + i);
        if (i % 11 == 0) Stud(canvas, p, 5.0f * s, WithAlpha(kStar, light));
        else canvas.Rect(p - s, p + s, WithAlpha(kText, light), s);
    }
    for (float sign : {-1.0f, 1.0f}) {
        auto last = pole + glm::vec2(sign * 48.0f * s, 0);
        for (glm::vec2 point : {glm::vec2(71, 0), glm::vec2(114, -16), glm::vec2(156, 6), glm::vec2(185, 2), glm::vec2(224, 22)}) {
            const auto at = pole + point * glm::vec2(sign * s, s);
            canvas.Line(last, at, s, WithAlpha(kGold, 0.62f));
            Stud(canvas, at, (point.x == 114 ? 7.0f : 4.0f) * s, kAccent);
            last = at;
        }
    }
    Emblem(canvas, pole, 32.0f * s);
    const std::string title = "Miravelle";
    canvas.TextHalo(*m_titleFont, {cx - m_titleFont->Measure(title) * 0.5f, panelMin.y - 72.0f * s},
        title, kText, kShadow, 2.0f * s);

    if (HasPreview()) {
        // A partial brass dial around the model. Keep its centre aligned with the preview lens.
        const glm::vec2 centre(w * 0.68f, h * 0.5f);
        const float radius = std::min(h * 0.34f, w * 0.245f);
        for (int i = -25; i <= 25; ++i) {
            const float angle = i * 0.08726646f;
            const glm::vec2 ray(std::sin(angle), -std::cos(angle));
            const auto at = centre + ray * radius;
            canvas.Line(at, at + ray * (i % 3 == 0 ? 11.0f : 5.0f) * s, 1.3f * s, kBorderStrong);
            if (i % 9 == 0) Stud(canvas, at - ray * 12.0f * s, 7.0f * s, kAccent);
        }
        if (m_page == Page::Characters) {
            const auto& selected = m_characters[static_cast<std::size_t>(m_selected)];
            const float yName = h * 0.82f;
            const float available = 2 * std::min(centre.x - panelMax.x - 24 * s, w - centre.x - 24 * s);
            const Font& font = m_titleFont->Measure(selected.name) <= available ? *m_titleFont : *m_headingFont;
            const float half = std::min(available, font.Measure(selected.name)) * 0.5f;
            canvas.TextFit(font, {centre.x - half, yName}, selected.name, kText, available);
            const float yLevel = yName + font.LineHeight() + 12.0f * s;
            TextCentred(canvas, *m_headingFont, {centre.x, yLevel}, std::format("Level {}", selected.level), kAccent);
            for (float sign : {-1.0f, 1.0f}) {
                const glm::vec2 start(centre.x + sign * 48.0f * s, yLevel);
                Stud(canvas, start, 5 * s, kStar);
                canvas.Line(start, start + glm::vec2(sign * 60.0f * s, 0), s, kBorderStrong);
            }
        }
    }

    // Exit Game, top right, on every page here (it works even while waiting on the server).
    {
        const float ew = m_headingFont->Measure("Exit Game") + 44.0f * s;
        const glm::vec2 eMax(w - 40.0f * s, 44.0f * s + 40.0f * s);
        // A solid dark backing (with a shadow) so it stands out against the bright sky.
        const glm::vec2 eMin = eMax - glm::vec2(ew, 40.0f * s);
        canvas.Shadow(eMin + glm::vec2(0.0f, 4.0f * s), eMax + glm::vec2(0.0f, 4.0f * s), kShadow, 8.0f * s, 12.0f * s);
        canvas.Rect(eMin, eMax, kPanelSolid, 8.0f * s);
        DrawButton(canvas, eMax - glm::vec2(ew, 40.0f * s), eMax, "Exit Game", mouse, true, false, [this] { m_action = Action{Action::Type::Quit}; });
    }

    Panel(canvas, panelMin, panelMax, s, 18.0f);
    const glm::vec2 pageMin = panelMin + 12.0f * s, pageMax = panelMax - 12.0f * s;
    const float left = pageMin.x + 28.0f * s, right = pageMax.x - 28.0f * s;
    float y = pageMin.y + 26.0f * s;
    const auto heading = [&](const std::string& text) {
        Title(canvas, *m_headingFont, {left, y}, text, s);
        y += m_bodyFont->LineHeight() + 30.0f * s;
    };
    const bool can = !m_busy;
    const float buttonHeight = 44.0f * s;

    if (m_page == Page::Login) {
        heading("Account login");
        y += m_smallFont->LineHeight();
        DrawField(canvas, {left, y}, {right, y + 42.0f * s}, "Email", m_email, m_focus == 0, false, time, 0);
        y += 42.0f * s + 20.0f * s + m_smallFont->LineHeight();
        DrawField(canvas, {left, y}, {right, y + 42.0f * s}, "Password", m_password, m_focus == 1, true, time, 1);
        y += 42.0f * s + 30.0f * s;
        DrawButton(canvas, {left, y}, {right, y + buttonHeight}, "Log in", mouse, can, true, [this] {
            m_focus = 1;
            Submit();
        });
        y += buttonHeight + 12.0f * s;
        DrawButton(canvas, {left, y}, {right, y + buttonHeight}, "Create an account", mouse, can, false, [this] {
            std::string problem = game::CheckEmail(m_email.Text());
            if (problem.empty()) problem = game::CheckPassword(m_password.Text());
            if (!problem.empty()) {
                ShowProblem(problem);
                return;
            }
            Action a;
            a.type = Action::Type::CreateAccount;
            a.email = m_email.Text();
            a.password = m_password.Text();
            Request(std::move(a));
        });
    } else if (m_page == Page::Characters) {
        if (m_refreshFailed) heading(m_characters.empty() ? "Character list unavailable" : "Showing the last known characters");
        else heading("Choose a character");
        const float rowHeight = 68.0f * s;
        if (m_characters.empty() && !m_refreshFailed) {
            canvas.Text(*m_bodyFont, {left, y}, "You have no characters yet.", kTextFaint);
        }
        // The list scrolls when there are more than fit above the buttons.
        const float buttonsTop = pageMax.y - 30.0f * s - buttonHeight * 2.0f - 12.0f * s;
        m_list.Arrange({{left, y}, {right, buttonsTop - 12.0f * s}}, rowHeight * static_cast<float>(m_characters.size()) - 8.0f * s);
        if (std::exchange(m_showSelected, false)) {
            const float rowTop = rowHeight * static_cast<float>(m_selected), rowBottom = rowTop + rowHeight - 8.0f * s;
            m_list.Move(std::min(0.0f, rowTop - m_list.offset));
            m_list.Move(std::max(0.0f, rowBottom - m_list.view.Height() - m_list.offset));
        }
        const float rowRight = right - (m_list.limit > 0 ? 14.0f * s : 0.0f); // room for the scroll bar
        canvas.PushClip(m_list.view.min - glm::vec2(1.0f * s, 1.0f * s), m_list.view.max + glm::vec2(1.0f * s, 1.0f * s));
        y -= m_list.offset;
        for (std::size_t i = 0; i < m_characters.size(); ++i) {
            const net::CharacterInfo& c = m_characters[i];
            const glm::vec2 rMin(left, y), rMax(rowRight, y + rowHeight - 8.0f * s);
            const float shownTop = std::max(rMin.y, m_list.view.min.y), shownBottom = std::min(rMax.y, m_list.view.max.y);
            y += rowHeight;
            if (shownBottom <= shownTop) {
                if (!m_refreshFailed) m_rowRects.push_back({});
                continue;
            }
            const bool selected = static_cast<int>(i) == m_selected;
            const bool hover = m_list.view.Contains(mouse) && Inside(mouse, {rMin.x, rMin.y, rMax.x, rMax.y});
            canvas.Rect(rMin, rMax, selected ? kCardHover : (hover ? kCard : glm::vec4(0.0f)), 10.0f * s, 1.0f * s,
                selected ? kStar : kBorder);
            if (selected) Stud(canvas, {rowRight - 22.0f * s, (rMin.y + rMax.y) * 0.5f}, 8.0f * s, kStar);
            // Their face in a round frame on the left (their initial until it's drawn).
            const glm::vec2 ic(rMin.x + 32.0f * s, (rMin.y + rMax.y) * 0.5f);
            const float fr = 22.0f * s;
            const unsigned face = m_faces ? m_faces(c.appearance) : 0u;
            if (face) {
                canvas.Rect(ic - fr, ic + fr, {0.02f, 0.025f, 0.035f, 1.0f}, fr);
                canvas.Image(ic - fr, ic + fr, face, {0.0f, 1.0f}, {1.0f, 0.0f}, glm::vec4(1.0f), fr);
                canvas.Rect(ic - fr, ic + fr, glm::vec4(0.0f), fr, (selected ? 2.0f : 1.0f) * s, selected ? kAccent : kBorderStrong);
            } else {
                canvas.Rect(ic - fr, ic + fr, selected ? kAccent : kCard, fr);
                TextCentred(canvas, *m_headingFont, ic, c.name.substr(0, 1), selected ? kOnAccent : kTextDim);
            }
            const float textTop = (rMin.y + rMax.y) * 0.5f - (m_bodyFont->LineHeight() + m_smallFont->LineHeight() + 2.0f * s) * 0.5f;
            canvas.TextFit(*m_bodyFont, {rMin.x + 66.0f * s, textTop}, c.name, kText, rowRight - left - 102 * s);
            canvas.Text(*m_smallFont, {rMin.x + 66.0f * s, textTop + 2.0f * s + m_bodyFont->LineHeight()}, std::format("Level {}", c.level), kTextFaint);
            if (!m_refreshFailed) m_rowRects.push_back({rMin.x, shownTop, rMax.x, shownBottom});
        }
        canvas.PopClip();
        if (m_list.limit > 0) {
            const auto thumb = m_list.Thumb(s);
            canvas.Rect(thumb.min, thumb.max, kTextDim, 2.0f * s);
        }
        y = buttonsTop;
        const float half = (right - left - 14.0f * s) * 0.5f;
        const bool any = !m_refreshFailed && !m_characters.empty();
        DrawButton(canvas, {left, y}, {right, y + buttonHeight},
            m_refreshFailed ? "Retry" : "Enter the world", mouse, can && (m_refreshFailed || any), true, [this] { Submit(); });
        y += buttonHeight + 12.0f * s;
        const bool room = !m_refreshFailed && static_cast<int>(m_characters.size()) < game::kMaxCharactersPerAccount;
        DrawButton(canvas, {left, y}, {left + half * 0.66f, y + buttonHeight}, "New", mouse, can && room, false, [this] { BeginCreation(); });
        const bool cancelling = m_deleteId.has_value();
        DrawButton(canvas, {left + half * 0.66f + 10.0f * s, y}, {right - half * 0.66f - 10.0f * s, y + buttonHeight},
            cancelling ? "Cancel" : "Delete", mouse, can && any, false, [this, cancelling] {
                if (cancelling) Back();
                else BeginDelete();
            });
        DrawButton(canvas, {right - half * 0.66f, y}, {right, y + buttonHeight}, "Log out", mouse, can, false, [this] {
            Request(Action{Action::Type::LogOut});
        });
    } else {
        heading("A new character");
        y += m_smallFont->LineHeight();
        DrawField(canvas, {left, y}, {right, y + 42.0f * s}, "Name", m_name, true, false, time, 0);
        y += 42.0f * s + 8.0f * s;
        if (!m_name.Empty()) {
            const std::string problem = game::CheckCharacterName(m_name.Text());
            canvas.TextFit(*m_smallFont, {left, y}, problem.empty() ? "A fine name." : problem, problem.empty() ? kSuccess : kDanger, right - left);
        }
        y += m_smallFont->LineHeight() + 18.0f * s;

        canvas.Text(*m_smallFont, {left, y}, "Body", kTextDim);
        y += m_smallFont->LineHeight() + 6.0f * s;
        const float half = (right - left - 14.0f * s) * 0.5f;
        DrawButton(canvas, {left, y}, {left + half, y + 38.0f * s}, "Masculine", mouse, can, !m_look.female, [this] { m_look.female = false; });
        DrawButton(canvas, {right - half, y}, {right, y + 38.0f * s}, "Feminine", mouse, can, m_look.female, [this] { m_look.female = true; });
        y += 38.0f * s + 18.0f * s;

        const auto swatches = [&](const std::string& label, int count, int& value, glm::vec4 (*colour)(int)) {
            canvas.Text(*m_smallFont, {left, y}, label, kTextDim);
            y += m_smallFont->LineHeight() + 6.0f * s;
            const float size = 36.0f * s;
            for (int i = 0; i < count; ++i) {
                const glm::vec2 min(left + static_cast<float>(i) * (size + 10.0f * s), y);
                const bool chosen = value == i;
                if (chosen) {
                    canvas.Rect(min - 4.0f * s, min + size + 4.0f * s, glm::vec4(0.0f), size * 0.5f + 4.0f * s, 2.0f * s, kAccent);
                }
                canvas.Rect(min, min + size, colour(i), size * 0.5f, 1.0f * s, kBorderStrong);
                if (can) m_buttons.push_back({min, min + size, [&value, i] { value = i; }});
            }
            y += size + 18.0f * s;
        };
        swatches("Skin", game::Appearance::kSkinTones, m_look.skin, &SkinTone);
        swatches("Hair", game::Appearance::kHairColours, m_look.hair, &HairColour);

        y = pageMax.y - 30.0f * s - buttonHeight;
        DrawButton(canvas, {left, y}, {left + half, y + buttonHeight}, "Create", mouse, can, true, [this] { Submit(); });
        DrawButton(canvas, {right - half, y}, {right, y + buttonHeight}, "Back", mouse, can, false, [this] { Back(); });
    }

    // What happened, or what we're waiting for.
    const std::string status = m_busy ? "Please wait..." : m_message;
    if (status != m_lastStatus || m_deleteId || status.empty()) m_status = {};
    m_lastStatus = status;
    if (m_deleteId) {
        // Keep confirmation away from the original button so a double-click cannot delete.
        const auto& target = m_characters[static_cast<std::size_t>(m_selected)];
        const glm::vec2 min(panelMin.x, panelMax.y + 10.0f * s);
        const glm::vec2 max(panelMax.x, min.y + 68.0f * s);
        Panel(canvas, min, max, s, 12.0f);
        canvas.TextFit(*m_headingFont, {min.x + 20 * s, min.y + 22 * s - m_headingFont->LineHeight() * 0.5f},
            target.name, kDanger, max.x - min.x - 200 * s);
        TextMid(canvas, *m_smallFont, min.x + 20 * s, min.y + 45 * s, "This cannot be undone.", kText);
        DrawButton(canvas, {max.x - 166 * s, min.y + 13 * s}, max - 13 * s, "Delete forever", mouse, can, false,
            [this, id = target.id] { ConfirmDelete(id); });
    } else if (!status.empty()) {
        const float statusY = panelMax.y + 16.0f * s;
        const auto lines = WrapText(*m_bodyFont, status, panelWidth - 52 * s);
        const float step = m_bodyFont->LineHeight();
        const float total = step * static_cast<float>(lines.size());
        const bool bad = m_problem && !m_busy;
        const glm::vec2 sMin(panelMin.x, statusY);
        const glm::vec2 sMax(panelMax.x, std::min(h - 8 * s, statusY + total + 20 * s));
        Panel(canvas, sMin, sMax, s, 12.0f);
        canvas.Rect({sMin.x + 14.0f * s, sMin.y + 12.0f * s}, {sMin.x + 17.0f * s, sMax.y - 12.0f * s}, bad ? kDanger : kAccent, 1.5f * s);
        m_status.Arrange({sMin + glm::vec2(0, 10 * s), sMax - glm::vec2(0, 10 * s)}, total);
        canvas.PushClip(m_status.view.min, m_status.view.max);
        float lineY = m_status.view.min.y - m_status.offset;
        for (const auto& line : lines) {
            canvas.Text(*m_bodyFont, {sMin.x + 28 * s, lineY}, line, bad ? kDanger : kText);
            lineY += step;
        }
        canvas.PopClip();
        if (m_status.limit > 0) {
            const auto thumb = m_status.Thumb(s);
            canvas.Rect(thumb.min, thumb.max, kTextDim, 2 * s);
        }
    }
    canvas.End();
}

} // namespace mv
