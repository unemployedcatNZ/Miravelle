#include "ui/AccountScreen.h"

#include "player/Looks.h"

#include "miravelle/shared/progression/Experience.h"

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
    m_titleFont = Font::Load(dir + "Cinzel.ttf", std::round(40.0f * scale));
    m_headingFont = Font::Load(dir + "Cinzel.ttf", std::round(18.0f * scale));
    m_bodyFont = Font::Load(dir + "EBGaramond.ttf", std::round(21.0f * scale));
    m_smallFont = Font::Load(dir + "EBGaramond.ttf", std::round(17.0f * scale));
    m_fontScale = scale;
}

void AccountScreen::ShowLogin(std::string message, bool problem)
{
    m_page = Page::Login;
    m_message = std::move(message);
    m_problem = problem;
    m_password.Clear();
    m_focus = m_email.Empty() ? 0 : 1;
    m_busy = false;
}

void AccountScreen::ShowCharacters(const std::vector<net::CharacterInfo>& characters, std::string message, bool problem)
{
    m_page = Page::Characters;
    m_characters = characters;
    m_selected = std::clamp(m_selected, 0, std::max(0, static_cast<int>(m_characters.size()) - 1));
    m_message = std::move(message);
    m_problem = problem;
    m_confirmDelete = false;
    m_password.Clear(); // not kept any longer than needed
    m_busy = false;
}

void AccountScreen::ShowProblem(std::string message)
{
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
        if (m_selected < static_cast<int>(m_characters.size())) {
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
            if (m_page == Page::Create) {
                m_page = Page::Characters;
                m_message.clear();
            }
        } else if (m_page == Page::Characters && (key == SDLK_UP || key == SDLK_DOWN) && !m_characters.empty()) {
            m_selected = std::clamp(m_selected + (key == SDLK_UP ? -1 : 1), 0, static_cast<int>(m_characters.size()) - 1);
            m_confirmDelete = false;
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
                const int row = static_cast<int>(i);
                const double now = Now();
                if (row == m_lastClickRow && now - m_lastClickTime < 0.4) {
                    m_selected = row;
                    Submit(); // double click: play
                } else {
                    if (row != m_selected) m_confirmDelete = false;
                    m_selected = row;
                }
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
    const bool hover = enabled && mouse.x >= min.x && mouse.y >= min.y && mouse.x < max.x && mouse.y < max.y;
    const glm::vec4 fill = primary ? (hover ? glm::vec4(0.62f, 0.2f, 0.12f, 1.0f) : glm::vec4(0.52f, 0.15f, 0.09f, 1.0f))
                                   : (hover ? kPaperLight : kPaperDark);
    canvas.Rect(min + 2.0f * s, max + 2.0f * s, {0.0f, 0.0f, 0.0f, 0.25f}, 6.0f * s);
    canvas.Rect(min, max, enabled ? fill : glm::vec4(fill.r, fill.g, fill.b, 0.45f), 6.0f * s, 1.5f * s, primary ? kGilt : kInkFaded);
    const float w = m_headingFont->Measure(label);
    glm::vec4 ink = primary ? glm::vec4(0.98f, 0.93f, 0.82f, 1.0f) : kInk;
    if (!enabled) ink.a *= 0.45f;
    canvas.Text(*m_headingFont, {(min.x + max.x - w) * 0.5f, (min.y + max.y) * 0.5f - m_headingFont->LineHeight() * 0.5f}, label, ink);
    if (enabled) m_buttons.push_back({min, max, std::move(click)});
    return hover;
}

void AccountScreen::DrawField(Canvas& canvas, glm::vec2 min, glm::vec2 max, const std::string& label, const TextField& field, bool focused,
    bool secret, float time, int index)
{
    const float s = m_fontScale;
    canvas.Text(*m_smallFont, {min.x, min.y - m_smallFont->LineHeight() - 3.0f * s}, label, kInkFaded);
    canvas.Rect(min, max, kPaperLight, 5.0f * s, (focused ? 2.0f : 1.0f) * s, focused ? kRedInk : kInkFaded);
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
    const glm::vec2 textAt(min.x + 10.0f * s, (min.y + max.y) * 0.5f - m_bodyFont->LineHeight() * 0.5f);
    canvas.PushClip(min + 2.0f * s, max - 2.0f * s);
    const float caretX = textAt.x + m_bodyFont->Measure(std::string_view(shown).substr(0, caret));
    const float shift = std::max(0.0f, caretX - (max.x - 14.0f * s));
    canvas.Text(*m_bodyFont, textAt - glm::vec2(shift, 0.0f), shown, kInk);
    if (focused && std::fmod(time, 1.0f) < 0.6f) {
        canvas.Rect({caretX - shift, textAt.y + 2.0f * s}, {caretX - shift + 1.5f * s, textAt.y + m_bodyFont->LineHeight() - 2.0f * s}, kInk);
    }
    canvas.PopClip();
    if (static_cast<int>(m_fieldRects.size()) <= index) m_fieldRects.resize(static_cast<std::size_t>(index) + 1);
    m_fieldRects[static_cast<std::size_t>(index)] = {min.x, min.y, max.x, max.y};
}

void AccountScreen::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, float time)
{
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    if (std::abs(s - m_fontScale) > 0.04f) LoadFonts(s);
    if (!m_titleFont || !m_headingFont || !m_bodyFont || !m_smallFont) return;
    m_buttons.clear();
    m_fieldRects.clear();
    m_rowRects.clear();

    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {w * 0.5f, h}, {0.0f, 0.0f, 0.0f, 0.25f});

    // The game's name, top left.
    canvas.TextHalo(*m_titleFont, {60.0f * s, 40.0f * s}, "Miravelle", {0.95f, 0.85f, 0.6f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.8f}, 2.0f * s);

    const float panelWidth = 460.0f * s;
    const float panelHeight = m_page == Page::Login ? 400.0f * s : m_page == Page::Characters ? 520.0f * s : 500.0f * s;
    const glm::vec2 panelMin(60.0f * s, std::max(120.0f * s, (h - panelHeight) * 0.5f));
    const glm::vec2 panelMax = panelMin + glm::vec2(panelWidth, panelHeight);
    canvas.Rect(panelMin + 6.0f * s, panelMax + 6.0f * s, {0.0f, 0.0f, 0.0f, 0.4f}, 16.0f * s);
    canvas.Rect(panelMin, panelMax, kLeather, 16.0f * s, 2.0f * s, kGilt);
    const glm::vec2 pageMin = panelMin + 12.0f * s, pageMax = panelMax - 12.0f * s;
    canvas.Rect(pageMin, pageMax, kPaper, 8.0f * s, 1.0f * s, kInkFaded);
    const float left = pageMin.x + 30.0f * s, right = pageMax.x - 30.0f * s;
    float y = pageMin.y + 26.0f * s;
    const auto heading = [&](const std::string& text) {
        canvas.Text(*m_headingFont, {left, y}, text, kRedInk);
        y += m_headingFont->LineHeight() + 8.0f * s;
        canvas.Rect({left, y}, {right, y + 1.0f * s}, kInkFaint);
        y += 26.0f * s;
    };
    const bool can = !m_busy;
    const float buttonHeight = 44.0f * s;

    if (m_page == Page::Login) {
        heading("Log in");
        y += m_smallFont->LineHeight();
        DrawField(canvas, {left, y}, {right, y + 42.0f * s}, "Email", m_email, m_focus == 0, false, time, 0);
        y += 42.0f * s + 20.0f * s + m_smallFont->LineHeight();
        DrawField(canvas, {left, y}, {right, y + 42.0f * s}, "Password", m_password, m_focus == 1, true, time, 1);
        y += 42.0f * s + 30.0f * s;
        const float half = (right - left - 14.0f * s) * 0.5f;
        DrawButton(canvas, {left, y}, {left + half, y + buttonHeight}, "Log in", mouse, can, true, [this] {
            m_focus = 1;
            Submit();
        });
        DrawButton(canvas, {right - half, y}, {right, y + buttonHeight}, "New account", mouse, can, false, [this] {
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
        heading("Choose a character");
        const float rowHeight = 58.0f * s;
        if (m_characters.empty()) {
            canvas.Text(*m_bodyFont, {left, y}, "You have no characters yet.", kInkFaded);
        }
        for (std::size_t i = 0; i < m_characters.size(); ++i) {
            const net::CharacterInfo& c = m_characters[i];
            const glm::vec2 rMin(left, y), rMax(right, y + rowHeight - 8.0f * s);
            const bool selected = static_cast<int>(i) == m_selected;
            const bool hover = Inside(mouse, {rMin.x, rMin.y, rMax.x, rMax.y});
            canvas.Rect(rMin, rMax, selected ? kPaperLight : (hover ? glm::vec4(0.95f, 0.89f, 0.75f, 1.0f) : glm::vec4(0.0f)), 6.0f * s,
                (selected ? 2.0f : 1.0f) * s, selected ? kRedInk : kInkFaint);
            canvas.Text(*m_bodyFont, {rMin.x + 14.0f * s, rMin.y + 4.0f * s}, c.name, kInk);
            canvas.Text(*m_smallFont, {rMin.x + 14.0f * s, rMin.y + 6.0f * s + m_bodyFont->LineHeight()}, std::format("Level {}", c.level), kInkFaded);
            m_rowRects.push_back({rMin.x, rMin.y, rMax.x, rMax.y});
            y += rowHeight;
        }
        y = pageMax.y - 30.0f * s - buttonHeight * 2.0f - 12.0f * s;
        const float half = (right - left - 14.0f * s) * 0.5f;
        const bool any = !m_characters.empty();
        DrawButton(canvas, {left, y}, {right, y + buttonHeight}, "Enter the world", mouse, can && any, true, [this] { Submit(); });
        y += buttonHeight + 12.0f * s;
        const bool room = static_cast<int>(m_characters.size()) < game::kMaxCharactersPerAccount;
        DrawButton(canvas, {left, y}, {left + half * 0.66f, y + buttonHeight}, "New", mouse, can && room, false, [this] {
            m_page = Page::Create;
            m_name.Clear();
            m_look = {};
            m_message.clear();
            m_focus = 0;
        });
        DrawButton(canvas, {left + half * 0.66f + 10.0f * s, y}, {right - half * 0.66f - 10.0f * s, y + buttonHeight},
            m_confirmDelete ? "Really?" : "Delete", mouse, can && any, false, [this] {
                if (!m_confirmDelete) {
                    m_confirmDelete = true;
                    m_message = "Click again to delete " + m_characters[static_cast<std::size_t>(m_selected)].name + " for ever.";
                    m_problem = true;
                    return;
                }
                Action a;
                a.type = Action::Type::DeleteCharacter;
                a.id = m_characters[static_cast<std::size_t>(m_selected)].id;
                Request(std::move(a));
                m_confirmDelete = false;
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
            canvas.Text(*m_smallFont, {left, y}, problem.empty() ? "A fine name." : problem, problem.empty() ? kInkFaded : kRedInk);
        }
        y += m_smallFont->LineHeight() + 18.0f * s;

        canvas.Text(*m_smallFont, {left, y}, "Body", kInkFaded);
        y += m_smallFont->LineHeight() + 6.0f * s;
        const float half = (right - left - 14.0f * s) * 0.5f;
        DrawButton(canvas, {left, y}, {left + half, y + 38.0f * s}, "Masculine", mouse, can, !m_look.female, [this] { m_look.female = false; });
        DrawButton(canvas, {right - half, y}, {right, y + 38.0f * s}, "Feminine", mouse, can, m_look.female, [this] { m_look.female = true; });
        y += 38.0f * s + 18.0f * s;

        const auto swatches = [&](const std::string& label, int count, int& value, glm::vec4 (*colour)(int)) {
            canvas.Text(*m_smallFont, {left, y}, label, kInkFaded);
            y += m_smallFont->LineHeight() + 6.0f * s;
            const float size = 36.0f * s;
            for (int i = 0; i < count; ++i) {
                const glm::vec2 min(left + static_cast<float>(i) * (size + 10.0f * s), y);
                const bool chosen = value == i;
                canvas.Rect(min - (chosen ? 3.0f : 0.0f) * s, min + size + (chosen ? 3.0f : 0.0f) * s, colour(i), size * 0.5f, (chosen ? 2.5f : 1.0f) * s,
                    chosen ? kRedInk : kInkFaded);
                if (can) m_buttons.push_back({min, min + size, [&value, i] { value = i; }});
            }
            y += size + 18.0f * s;
        };
        swatches("Skin", game::Appearance::kSkinTones, m_look.skin, &SkinTone);
        swatches("Hair", game::Appearance::kHairColours, m_look.hair, &HairColour);

        y = pageMax.y - 30.0f * s - buttonHeight;
        DrawButton(canvas, {left, y}, {left + half, y + buttonHeight}, "Create", mouse, can, true, [this] { Submit(); });
        DrawButton(canvas, {right - half, y}, {right, y + buttonHeight}, "Back", mouse, can, false, [this] {
            m_page = Page::Characters;
            m_message.clear();
        });
    }

    // What happened, or what we're waiting for.
    const std::string status = m_busy ? "Please wait..." : m_message;
    if (!status.empty()) {
        const float statusY = panelMax.y + 16.0f * s;
        const float sw = m_bodyFont->Measure(status);
        canvas.Rect({panelMin.x, statusY}, {panelMin.x + std::max(panelWidth, sw + 30.0f * s), statusY + m_bodyFont->LineHeight() + 14.0f * s},
            {0.0f, 0.0f, 0.0f, 0.55f}, 8.0f * s);
        canvas.Text(*m_bodyFont, {panelMin.x + 15.0f * s, statusY + 7.0f * s}, status,
            m_problem && !m_busy ? glm::vec4(1.0f, 0.62f, 0.5f, 1.0f) : glm::vec4(0.95f, 0.92f, 0.82f, 1.0f));
    }
    canvas.End();
}

} // namespace mv
