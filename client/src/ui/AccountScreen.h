#pragma once
#include "Layout.h"

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/text/TextField.h"

#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

union SDL_Event;

namespace mv {

// The screens before the world: logging in (or making an account), choosing a character, and making one.
// Drawn over the island; the game does the talking to the login server and tells this what came back.
class AccountScreen {
public:
    enum class Page { Login, Characters, Create };

    // What the player asked for.
    struct Action {
        enum class Type { None, LogIn, CreateAccount, CreateCharacter, DeleteCharacter, RefreshCharacters, Play, LogOut, Quit } type = Type::None;
        std::string email, password, name;
        game::Appearance appearance;
        std::int64_t id = 0;
    };

    explicit AccountScreen(const std::string& assetsDirectory);

    Page CurrentPage() const { return m_page; }
    void ShowLogin(std::string message = {}, bool problem = false);
    void ShowCharacters(const std::vector<net::CharacterInfo>& characters, std::string message = {}, bool problem = false);
    void ShowUnavailable(std::string message);
    void ShowProblem(std::string message); // on whichever page is showing
    void SetBusy(bool busy)
    {
        m_busy = busy;
        if (busy) m_deleteId.reset();
    }
    void SetEmail(const std::string& email) { m_email.SetText(email); }

    // The character to show beside the panel: the one chosen, or the one being made.
    game::Appearance PreviewLook() const;
    // The characters on the list (to draw their faces for it).
    const std::vector<net::CharacterInfo>& Characters() const { return m_characters; }
    game::PackedGear PreviewGear() const; // what the character being shown is wearing and holding (game::PackGear)
    // Gives the face to show on the list for each look (Appearance::Pack()); 0 for none yet.
    void SetFaces(std::function<unsigned(std::uint8_t look)> faces) { m_faces = std::move(faces); }
    bool HasPreview() const;

    bool WantsTextInput() const { return m_page == Page::Login || m_page == Page::Create; }
    void HandleEvent(const SDL_Event& event, glm::vec2 mouse);
    Action TakeAction();

    // Character screen commands, independent of the rendered button rectangles.
    void BeginCreation();
    void Back();
    void BeginDelete();
    void ConfirmDelete(std::int64_t displayedId);

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, float time);

private:
    struct Button {
        glm::vec2 min{0.0f}, max{0.0f};
        std::function<void()> click;
        bool Contains(glm::vec2 p) const { return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y; }
    };

    void LoadFonts(float scale);
    void SelectCharacter(int row);
    void Submit(); // Enter
    void Request(Action action);
    TextField* Focused();
    bool DrawButton(Canvas& canvas, glm::vec2 min, glm::vec2 max, const std::string& label, glm::vec2 mouse, bool enabled, bool primary,
        std::function<void()> click);
    void DrawField(Canvas& canvas, glm::vec2 min, glm::vec2 max, const std::string& label, const TextField& field, bool focused, bool secret,
        float time, int index);

    std::string m_assets;
    std::unique_ptr<Font> m_titleFont, m_headingFont, m_bodyFont, m_smallFont;
    float m_fontScale = 0.0f;

    Page m_page = Page::Login;
    bool m_busy = false;
    std::string m_message;
    std::string m_lastStatus;
    ui::ScrollArea m_status;
    ui::ScrollArea m_list;      // the characters, when they don't all fit
    bool m_showSelected = true; // scroll to the chosen one on the next draw
    bool m_problem = false;
    TextField m_email{static_cast<std::size_t>(game::kMaxEmailLength)};
    TextField m_password{static_cast<std::size_t>(game::kMaxPasswordLength)};
    TextField m_name{static_cast<std::size_t>(game::kMaxNameLength)};
    int m_focus = 0; // which field on the page
    std::vector<net::CharacterInfo> m_characters;
    std::function<unsigned(std::uint8_t)> m_faces;
    int m_selected = 0;
    bool m_refreshFailed = false;
    std::optional<std::int64_t> m_deleteId;
    double m_lastClickTime = -1.0;
    int m_lastClickRow = -1;
    game::Appearance m_look;
    Action m_action;
    std::vector<Button> m_buttons;          // drawn this frame, for clicks
    std::vector<glm::vec4> m_fieldRects;    // min.xy, max.xy of each text field
    std::vector<glm::vec4> m_rowRects;      // character rows; empty where scrolled out of sight
};

} // namespace mv
