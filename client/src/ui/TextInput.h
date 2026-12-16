#pragma once

#include "miravelle/shared/text/TextField.h"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_events.h>

namespace mv::ui {

// The editing keys of a text box (typing, Backspace, arrows, Home/End, Ctrl+V), shared by the windows that have one.
// Returns true if the event was a key or typing (so it shouldn't also reach the game). Enter, Tab and Esc are left to
// the window, and also return false.
inline bool EditText(TextField& field, const SDL_Event& event)
{
    if (event.type == SDL_EVENT_TEXT_INPUT) {
        field.Insert(event.text.text);
        return true;
    }
    if (event.type == SDL_EVENT_KEY_UP) return true;
    if (event.type != SDL_EVENT_KEY_DOWN) return false;
    const SDL_Keycode key = event.key.key;
    const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
    switch (key) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_TAB:
    case SDLK_ESCAPE:
        return false;
    case SDLK_BACKSPACE: ctrl ? field.BackspaceWord() : field.Backspace(); break;
    case SDLK_DELETE: field.Delete(); break;
    case SDLK_LEFT: ctrl ? field.MoveWordLeft() : field.MoveLeft(); break;
    case SDLK_RIGHT: ctrl ? field.MoveWordRight() : field.MoveRight(); break;
    case SDLK_HOME: field.MoveHome(); break;
    case SDLK_END: field.MoveEnd(); break;
    case SDLK_V:
        if (ctrl) {
            if (char* text = SDL_GetClipboardText()) {
                field.Insert(text);
                SDL_free(text);
            }
        }
        break;
    default: break;
    }
    return true;
}

} // namespace mv::ui
