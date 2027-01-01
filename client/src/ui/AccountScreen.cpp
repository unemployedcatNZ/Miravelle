#include "ui/AccountScreen.h"

#include "ui/AccountScreenParts.h"
#include "ui/Theme.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

// Logging in and choosing a character: what the player does there.
namespace mv {

using namespace ui;

namespace {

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
    m_showSelected = true;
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

game::PackedGear AccountScreen::PreviewGear() const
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
    m_showSelected = true;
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
        else if (m_page == Page::Characters && m_list.view.Contains(mouse)) m_list.Move(-event.wheel.y * 68.0f * m_fontScale);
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

} // namespace mv
