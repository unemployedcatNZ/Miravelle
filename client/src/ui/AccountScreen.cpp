#include "ui/AccountScreen.h"

#include "player/Looks.h"
#include "ui/Theme.h"

#include "miravelle/shared/progression/Experience.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

using namespace ui;

namespace {

bool Inside(glm::vec2 p, const glm::vec4& r) { return p.x >= r.x && p.y >= r.y && p.x < r.z && p.y < r.w; }

double Now() { return static_cast<double>(SDL_GetTicks()) / 1000.0; }

} // namespace

AccountScreen::AccountScreen(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void AccountScreen::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, std::round(44.0f * scale));
    m_headingFont = Font::Load(dir + kFontSemiBold, std::round(15.0f * scale));
    m_bodyFont = Font::Load(dir + kFontRegular, std::round(16.5f * scale));
    m_smallFont = Font::Load(dir + kFontMedium, std::round(13.0f * scale));
    m_fontScale = scale;
}

void AccountScreen::ShowLogin(std::string message, bool problem)
{
    m_page = Page::Login;
    m_characters.clear(); // never show another account's cached preview
    m_selected = 0;
    m_refreshFailed = false;
    m_deleteId.reset();
    m_lastClickRow = -1;
    m_message = std::move(message);
    m_problem = problem;
    m_password.Clear();
    m_focus = m_email.Empty() ? 0 : 1;
    m_busy = false;
}

void AccountScreen::ShowCharacters(const std::vector<net::CharacterInfo>& characters, std::string message, bool problem)
{
    m_page = Page::Characters;
    m_refreshFailed = false;
    m_lastClickRow = -1;
    m_characters = characters;
    m_selected = std::clamp(m_selected, 0, std::max(0, static_cast<int>(m_characters.size()) - 1));
    m_message = std::move(message);
    m_problem = problem;
    m_deleteId.reset();
    m_password.Clear(); // not kept any longer than needed
    m_busy = false;
}

void AccountScreen::ShowUnavailable(std::string message)
{
    m_page = Page::Characters;
    m_password.Clear();
    m_refreshFailed = true;
    m_deleteId.reset();
    m_lastClickRow = -1;
    ShowProblem(message.empty() ? "Couldn't load your characters. Please retry." : std::move(message));
}

void AccountScreen::ShowProblem(std::string message)
{
    m_deleteId.reset();
    m_message = std::move(message);
    m_problem = true;
    m_busy = false;
}

game::Appearance AccountScreen::PreviewLook() const
{
    if (m_page == Page::Create) return m_look;
    if (m_page == Page::Characters && m_selected < static_cast<int>(m_characters.size())) {
        return game::Appearance::Unpack(m_characters[static_cast<std::size_t>(m_selected)].appearance);
    }
    return {};
}

std::uint8_t AccountScreen::PreviewGear() const
{
    if (m_page == Page::Characters && m_selected < static_cast<int>(m_characters.size())) return m_characters[static_cast<std::size_t>(m_selected)].gear;
    return 0; // a new character starts with nothing on
}

bool AccountScreen::HasPreview() const
{
    return m_page == Page::Create || (m_page == Page::Characters && !m_characters.empty());
}

AccountScreen::Action AccountScreen::TakeAction()
{
    Action a = std::move(m_action);
    m_action = {};
    return a;
}

void AccountScreen::Request(Action action)
{
    if (m_busy) return;
    m_deleteId.reset();
    m_action = std::move(action);
    if (m_action.type != Action::Type::Quit && m_action.type != Action::Type::LogOut) {
        m_busy = true;
        m_message.clear();
    }
}

TextField* AccountScreen::Focused()
{
    if (m_page == Page::Login) return m_focus == 0 ? &m_email : &m_password;
    if (m_page == Page::Create) return &m_name;
    return nullptr;
}

void AccountScreen::SelectCharacter(int row)
{
    if (row != m_selected) m_deleteId.reset();
    m_selected = row;
}

void AccountScreen::BeginCreation()
{
    if (m_page != Page::Characters || m_busy || m_refreshFailed || m_characters.size() >= game::kMaxCharactersPerAccount) return;
    m_deleteId.reset();
    m_lastClickRow = -1;
    m_page = Page::Create;
    m_name.Clear();
    m_look = {};
    m_message.clear();
    m_focus = 0;
}

void AccountScreen::Back()
{
    m_deleteId.reset();
    if (m_page == Page::Create) {
        m_page = Page::Characters;
        m_message.clear();
    }
}

void AccountScreen::BeginDelete()
{
    if (m_page != Page::Characters || m_busy || m_refreshFailed || m_characters.empty()) return;
    m_deleteId = m_characters[static_cast<std::size_t>(m_selected)].id;
    m_lastClickRow = -1;
    m_message.clear();
}

void AccountScreen::ConfirmDelete(std::int64_t displayedId)
{
    // A click may still target a button drawn before a selection change or a list refresh.
    if (m_page != Page::Characters || m_busy || m_refreshFailed || m_deleteId != displayedId ||
        m_characters.empty() || m_characters[static_cast<std::size_t>(m_selected)].id != displayedId) return;
    Action action;
    action.type = Action::Type::DeleteCharacter;
    action.id = displayedId;
    Request(std::move(action));
}

void AccountScreen::Submit()
{
    switch (m_page) {
    case Page::Login: {
        if (m_focus == 0) {
            m_focus = 1;
            return;
        }
        Action a;
        a.type = Action::Type::LogIn;
        a.email = m_email.Text();
        a.password = m_password.Text();
        Request(std::move(a));
        break;
    }
    case Page::Characters:
        if (m_refreshFailed) {
            Request(Action{Action::Type::RefreshCharacters});
        } else if (m_selected < static_cast<int>(m_characters.size())) {
            Action a;
            a.type = Action::Type::Play;
            a.id = m_characters[static_cast<std::size_t>(m_selected)].id;
            Request(std::move(a));
        }
        break;
    case Page::Create: {
        const std::string problem = game::CheckCharacterName(m_name.Text());
        if (!problem.empty()) {
            ShowProblem(problem);
            return;
        }
        Action a;
        a.type = Action::Type::CreateCharacter;
        a.name = m_name.Text();
        a.appearance = m_look;
        Request(std::move(a));
        break;
    }
    }
}

void AccountScreen::HandleEvent(const SDL_Event& event, glm::vec2 mouse)
{
    switch (event.type) {
    case SDL_EVENT_MOUSE_WHEEL:
        if (m_bodyFont && m_status.view.Contains(mouse)) m_status.Move(-event.wheel.y * m_bodyFont->LineHeight());
        break;
    case SDL_EVENT_TEXT_INPUT:
        if (TextField* f = Focused()) f->Insert(event.text.text);
        break;
    case SDL_EVENT_KEY_DOWN: {
        const SDL_Keycode key = event.key.key;
        const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
        TextField* f = Focused();
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (!event.key.repeat) Submit();
        } else if (key == SDLK_TAB && m_page == Page::Login) {
            m_focus = 1 - m_focus;
        } else if (key == SDLK_ESCAPE && !event.key.repeat) {
            Back();
        } else if (m_page == Page::Characters && (key == SDLK_UP || key == SDLK_DOWN) && !m_characters.empty()) {
            SelectCharacter(std::clamp(m_selected + (key == SDLK_UP ? -1 : 1), 0, static_cast<int>(m_characters.size()) - 1));
            m_lastClickRow = -1;
        } else if (f) {
            if (key == SDLK_BACKSPACE) ctrl ? f->BackspaceWord() : f->Backspace();
            else if (key == SDLK_DELETE) f->Delete();
            else if (key == SDLK_LEFT) ctrl ? f->MoveWordLeft() : f->MoveLeft();
            else if (key == SDLK_RIGHT) ctrl ? f->MoveWordRight() : f->MoveRight();
            else if (key == SDLK_HOME) f->MoveHome();
            else if (key == SDLK_END) f->MoveEnd();
            else if (key == SDLK_V && ctrl) {
                if (char* text = SDL_GetClipboardText()) {
                    f->Insert(text);
                    SDL_free(text);
                }
            }
        }
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button != SDL_BUTTON_LEFT) break;
        for (std::size_t i = 0; i < m_fieldRects.size(); ++i) {
            if (Inside(mouse, m_fieldRects[i])) {
                m_focus = static_cast<int>(i);
                if (TextField* f = Focused()) f->MoveEnd();
                return;
            }
        }
        for (std::size_t i = 0; i < m_rowRects.size(); ++i) {
            if (Inside(mouse, m_rowRects[i])) {
                if (m_page != Page::Characters || i >= m_characters.size()) return;
                const int row = static_cast<int>(i);
                const double now = Now();
                SelectCharacter(row);
                if (row == m_lastClickRow && now - m_lastClickTime < 0.4) Submit(); // double click: play
                m_lastClickRow = row;
                m_lastClickTime = now;
                return;
            }
        }
        for (const Button& b : m_buttons) {
            if (b.Contains(mouse) && b.click) {
                const auto click = b.click; // may rebuild m_buttons
                click();
                return;
            }
        }
        break;
    default:
        break;
    }
}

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
        for (std::size_t i = 0; i < m_characters.size(); ++i) {
            const net::CharacterInfo& c = m_characters[i];
            const glm::vec2 rMin(left, y), rMax(right, y + rowHeight - 8.0f * s);
            const bool selected = static_cast<int>(i) == m_selected;
            const bool hover = Inside(mouse, {rMin.x, rMin.y, rMax.x, rMax.y});
            canvas.Rect(rMin, rMax, selected ? kCardHover : (hover ? kCard : glm::vec4(0.0f)), 10.0f * s, 1.0f * s,
                selected ? kStar : kBorder);
            if (selected) Stud(canvas, {right - 22.0f * s, (rMin.y + rMax.y) * 0.5f}, 8.0f * s, kStar);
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
            canvas.TextFit(*m_bodyFont, {rMin.x + 66.0f * s, textTop}, c.name, kText, right - left - 102 * s);
            canvas.Text(*m_smallFont, {rMin.x + 66.0f * s, textTop + 2.0f * s + m_bodyFont->LineHeight()}, std::format("Level {}", c.level), kTextFaint);
            if (!m_refreshFailed) m_rowRects.push_back({rMin.x, rMin.y, rMax.x, rMax.y});
            y += rowHeight;
        }
        y = pageMax.y - 30.0f * s - buttonHeight * 2.0f - 12.0f * s;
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
