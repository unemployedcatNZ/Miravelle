#include "Store.h"
#include "TestFramework.h"
#include "ui/AccountScreen.h"

#include <SDL3/SDL.h>

#include <barrier>

// The login and character screens.
using namespace mv;

MV_TEST("Character list failures keep previews and Enter retries only the list")
{
    AccountScreen screen("");
    SDL_Event enter{};
    enter.type = SDL_EVENT_KEY_DOWN;
    enter.key.key = SDLK_RETURN;
    const auto submit = [&] {
        screen.HandleEvent(enter, {});
        return screen.TakeAction();
    };
    using Type = AccountScreen::Action::Type;
    screen.ShowUnavailable("");
    MV_CHECK(screen.CurrentPage() == AccountScreen::Page::Characters && submit().type == Type::RefreshCharacters);
    screen.ShowCharacters({{7, "Aldric", 5, 12, 3}});
    screen.ShowUnavailable("Character deleted.");
    MV_CHECK(screen.Characters().size() == 1 && screen.PreviewGear() == 3);
    MV_CHECK(submit().type == Type::RefreshCharacters);
    screen.ShowCharacters({{9, "Bryn", 0, 1}});
    const auto play = submit();
    MV_CHECK(play.type == Type::Play && play.id == 9);
    screen.ShowLogin();
    screen.ShowUnavailable("");
    MV_CHECK(screen.Characters().empty() && submit().type == Type::RefreshCharacters);
    screen.ShowCharacters({});
    MV_CHECK(submit().type == Type::None);
}

MV_TEST("Leaving character selection cancels deletion on both Back and Escape")
{
    using Type = AccountScreen::Action::Type;
    AccountScreen screen("");
    screen.ShowCharacters({{7, "Aldric"}, {9, "Bryn"}});
    for (const bool escape : {false, true}) {
        screen.BeginDelete();
        screen.BeginCreation();
        MV_CHECK(screen.CurrentPage() == AccountScreen::Page::Create);
        if (escape) {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.key = SDLK_ESCAPE;
            screen.HandleEvent(key, {});
        } else {
            screen.Back();
        }
        MV_CHECK(screen.CurrentPage() == AccountScreen::Page::Characters);
        screen.ConfirmDelete(7);
        MV_CHECK(screen.TakeAction().type == Type::None);
        screen.BeginDelete();
        MV_CHECK(screen.TakeAction().type == Type::None);
        screen.Back();
        screen.ConfirmDelete(7);
        MV_CHECK(screen.TakeAction().type == Type::None);
    }
}

MV_TEST("Only explicit confirmation for the current character sends one deletion")
{
    using Type = AccountScreen::Action::Type;
    AccountScreen screen("");
    const std::vector<net::CharacterInfo> list{{7, "Aldric"}, {9, "Bryn"}};
    screen.ShowCharacters(list);
    screen.BeginDelete();
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_DOWN;
    screen.HandleEvent(key, {});
    key.key.key = SDLK_UP;
    screen.HandleEvent(key, {});
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);

    screen.BeginDelete();
    screen.ShowCharacters(list);
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);
    screen.BeginDelete();
    screen.ShowUnavailable("Retry");
    screen.BeginDelete();
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);
    screen.ShowCharacters(list);
    screen.BeginDelete();
    screen.ShowLogin();
    screen.ShowCharacters(list);
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);

    key.key.key = SDLK_DOWN;
    screen.HandleEvent(key, {});
    screen.BeginDelete();
    screen.BeginDelete(); // a double click on the original button
    screen.ConfirmDelete(7); // stale button from the previous selection
    MV_CHECK(screen.TakeAction().type == Type::None);
    screen.ConfirmDelete(9);
    const auto request = screen.TakeAction();
    MV_CHECK(request.type == Type::DeleteCharacter && request.id == 9);
    screen.ConfirmDelete(9);
    MV_CHECK(screen.TakeAction().type == Type::None);
}

MV_TEST("Escape cancels deletion and Enter only requests play for the selected character")
{
    AccountScreen screen("");
    screen.ShowCharacters({{7, "Aldric"}, {9, "Bryn"}});
    const auto press = [&](SDL_Keycode code) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        screen.HandleEvent(event, {});
    };
    using Type = AccountScreen::Action::Type;
    screen.BeginDelete();
    press(SDLK_ESCAPE);
    screen.ConfirmDelete(7); // late click on the dismissed prompt
    MV_CHECK(screen.TakeAction().type == Type::None);

    press(SDLK_DOWN);
    screen.BeginDelete();
    press(SDLK_RETURN);
    const auto play = screen.TakeAction();
    MV_CHECK(play.type == Type::Play && play.id == 9);
    screen.ShowProblem("World unavailable");
    screen.ConfirmDelete(9);
    MV_CHECK(screen.TakeAction().type == Type::None);

    screen.BeginDelete();
    screen.ConfirmDelete(9);
    const auto confirmed = screen.TakeAction();
    MV_CHECK(confirmed.type == Type::DeleteCharacter && confirmed.id == 9);
    MV_CHECK(screen.TakeAction().type == Type::None);
}
