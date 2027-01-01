#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "ui/Theme.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/MainlandTerrain.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <string>

// Keyboard and mouse: who gets each event, and what it does.
namespace mv {

void MiravelleClient::OnEvent(const SDL_Event& event)
{
    Window& window = GetWindow();
    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_TEXT_INPUT)
        profile::Mark("first_input_received");
    // Before the world, the account screens take everything.
    if (m_inAccountScreens) {
        m_accountScreen->HandleEvent(event, CursorPixels());
        return;
    }
    if (WorldPaused()) {
        if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_ESCAPE) ||
            (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT &&
                ui::Inside(CursorPixels(), m_returnMin, m_returnMax))) LogOutToCharacters();
        return;
    }
    if (m_dragPanel) {
        if (event.type == SDL_EVENT_MOUSE_MOTION) {
            const auto id = m_dragPanel == m_bagWindow.get() ? ui::Widget::Bag :
                m_dragPanel == m_skillsWindow.get() ? ui::Widget::Skills : ui::Widget::Character;
            m_settings.layout.Move(id, glm::vec2(window.PixelWidth(), window.PixelHeight()),
                CursorPixels() - m_dragOffset, m_dragPanel->Size());
        }
        if ((event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) ||
            event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            m_dragPanel = nullptr;
            if (!m_settingsPath.empty()) m_settings.Save(m_settingsPath);
        }
        return;
    }
    if (m_editLayout) {
        HandleHudEdit(event);
        return;
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F2 && !event.key.repeat &&
        m_mode == CameraMode::Player && !m_chat->IsTyping() && !m_dialogue->IsOpen() &&
        !m_reportWindow->IsOpen() && !m_staffWindow->IsOpen()) {
        EditHud();
        return;
    }
    // While the map is open it gets first say over input.
    if (m_worldMap->IsOpen() && m_worldMap->HandleEvent(event, window.PixelScale())) {
        return;
    }
    // The power menu: a choice, or a click anywhere else puts it away. Esc does too.
    if (m_logoutMenu->IsOpen()) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && m_menuBar->ButtonAt(CursorPixels()) != "logout") {
            const bool onMenu = m_logoutMenu->Contains(CursorPixels());
            switch (m_logoutMenu->HandleClick(CursorPixels())) {
            case LogoutMenu::Choice::LogOut: LogOutToCharacters(); return;
            case LogoutMenu::Choice::Exit: RequestQuit(); return;
            case LogoutMenu::Choice::None: break;
            }
            if (onMenu) return;
        } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_logoutMenu->Close();
            return;
        }
    }
    // The report windows sit over everything: they take the keyboard and mouse (the menu bar still works).
    if (m_reportWindow->IsOpen() || m_staffWindow->IsOpen()) {
        const bool onMenu = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && m_menuBar->Contains(CursorPixels());
        if (!onMenu) {
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                m_reportWindow->HandleClick(CursorPixels());
                m_staffWindow->HandleClick(CursorPixels());
            } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                m_staffWindow->HandleWheel(CursorPixels(), event.wheel.y);
            } else if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP || event.type == SDL_EVENT_TEXT_INPUT) {
                m_reportWindow->HandleEvent(event);
                m_staffWindow->HandleEvent(event);
            } else if (event.type != SDL_EVENT_MOUSE_BUTTON_UP && event.type != SDL_EVENT_WINDOW_FOCUS_LOST) {
                return;
            }
            if (event.type != SDL_EVENT_MOUSE_BUTTON_UP && event.type != SDL_EVENT_WINDOW_FOCUS_LOST) return;
        }
    }
    // While typing in the chat box, the keyboard is all its own; Enter (once Speak Up opens chat) starts typing.
    if (m_chat->IsTyping()) {
        if (m_chat->HandleEvent(event)) return;
    } else if (event.type == SDL_EVENT_KEY_DOWN && (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER || event.key.key == SDLK_SLASH ||
                                                       event.key.key == SDLK_KP_DIVIDE) &&
               !event.key.repeat && CanOpenChat() && !m_dialogue->IsOpen() && m_mode == CameraMode::Player) {
        // / opens it ready for a command (the key itself was pressed before typing began, so put it in by hand).
        m_chat->Open(event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER ? "" : "/");
        return;
    }
    // Dialogue draws above the other panels. Its scroll and clicks belong to it first.
    if (!m_worldMap->IsOpen() && m_dialogue->Contains(CursorPixels())) {
        if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            m_dialogue->Scroll(event.wheel.y);
            return;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
            m_dialogue->Click(CursorPixels());
            return;
        }
    }
    // Floating panels draw above the movable menu. Give their visible controls first refusal.
    const auto cursor = CursorPixels();
    const bool menuCovered = m_settingsWindow->Contains(cursor) || m_journal->Contains(cursor) ||
        m_bagWindow->Contains(cursor) || m_bagWindow->MenuContains(cursor) || m_skillsWindow->Contains(cursor) ||
        m_characterWindow->Contains(cursor) || m_lootWindow->Contains(cursor) || m_bankWindow->Contains(cursor);
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && !m_worldMap->IsOpen() &&
        !menuCovered && m_menuBar->Contains(cursor)) {
        const std::string button = m_menuBar->ButtonAt(CursorPixels());
        if (button != "report") m_reportWindow->Close();
        if (button != "staff") m_staffWindow->Close();
        if (button == "logout") {
            if (m_logoutMenu->IsOpen()) {
                m_logoutMenu->Close();
            } else if (glm::vec2 bMin, bMax; m_menuBar->ButtonRect("logout", bMin, bMax)) {
                m_logoutMenu->Open(bMin, bMax);
            }
            return;
        }
        m_logoutMenu->Close();
        if (button == "report") {
            ToggleReportWindow();
        } else if (button == "staff") {
            ToggleStaffReports();
        } else if (button == "quests") {
            ToggleQuestJournal();
        } else if (button == "bag") {
            ToggleBag();
        } else if (button == "skills") {
            ToggleSkills();
        } else if (button == "character") {
            ToggleCharacter();
        } else if (button == "settings") {
            ToggleSettings();
        }
        return;
    }
    // The Settings window takes clicks and drags on itself, and Esc closes it.
    if (m_settingsWindow->IsOpen()) {
        const bool used = m_settingsWindow->HandleEvent(event, CursorPixels(), m_settings);
        if (m_settingsWindow->TakeLayoutRequest()) {
            EditHud();
            return;
        }
        if (m_settingsWindow->TakeChanged()) {
            ApplySettings();
            m_settings.Save(m_settingsPath);
        }
        if (used) {
            return;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_settingsWindow->Close();
            return;
        }
    }
    // The Bag and Skills panels take clicks on themselves.
    if (!m_worldMap->IsOpen() && !m_journal->IsOpen() && HandleSidePanelEvent(event)) {
        return;
    }
    // The Quest Log takes clicks on itself, and Esc closes it.
    if (m_journal->IsOpen()) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && m_journal->HandleClick(CursorPixels(), m_character.quests)) {
            return;
        }
        if (event.type == SDL_EVENT_MOUSE_WHEEL && m_journal->Contains(CursorPixels())) {
            m_journal->HandleWheel(CursorPixels(), event.wheel.y);
            return;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            if (!m_journal->CancelConfirm()) m_journal->Close(); // Esc first puts away "are you sure?"
            return;
        }
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            profile::Mark("first_input");
            m_rightDownPixel = CursorPixels(); // a click (not a drag) attacks whatever is under it
            m_rightDragged = 0.0f;
            window.SetMouseCaptured(true); // turn the camera while held
            m_snappingNorth = false;
        } else if (event.button.button == SDL_BUTTON_LEFT && m_mode == CameraMode::Player) {
            profile::Mark("first_input");
            const glm::vec2 pixel = CursorPixels();
            if (const int slot = ActionSlotAt(pixel); slot >= 0) {
                CastSlot(slot);
                break;
            }
            if (m_minimap->HitsNorthMarker(pixel, window.PixelWidth(), window.PixelHeight())) {
                m_snappingNorth = true; // the compass: turn the camera to face north
                break;
            }
            const bool onMinimap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {}).has_value();
            // Clicking a person or creature only selects them: it shouldn't then steer us toward the cursor while held.
            const bool selecting = !onMinimap && (PickCreature(pixel, false) != 0 || PickNpc(pixel) >= 0 || PickPlayer(pixel) != 0);
            if (MoveToCursor(true)) {
                m_holdingMove = !onMinimap && !selecting && m_talkTarget < 0 && m_talkingTo < 0 && m_chopTarget < 0 && m_choppingTree < 0 && m_gateTarget < 0 && m_pickUpTarget == 0 && !m_smeltTarget && !m_smelting && !m_fishTarget && !m_fishing && !m_cookTarget && !m_cooking && m_examineTarget.empty() && m_attackTarget == 0;
                // Clicking away from the person you're talking to ends the conversation.
                if (m_talkingTo >= 0 && m_destination) {
                    m_dialogue->Close();
                    m_talkingTo = -1;
                }
            }
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            window.SetMouseCaptured(false);
            if (m_rightDragged >= 0.0f && m_rightDragged < 6.0f && m_mode == CameraMode::Player && !m_dialogue->Contains(m_rightDownPixel) && !m_menuBar->Contains(m_rightDownPixel)) {
                if (const std::uint32_t creature = PickCreature(m_rightDownPixel, true); creature != 0) {
                    AttackCreature(creature);
                } else if (const std::uint32_t corpse = PickCreature(m_rightDownPixel, false);
                           corpse != 0 && (m_creatureViews.at(corpse).flags & net::kCreatureLootable)) {
                    m_lootClickPixel = m_rightDownPixel;
                    LootCorpse(corpse);
                } else if (const int npc = PickNpc(m_rightDownPixel); npc >= 0) {
                    SelectNpc(npc);
                    InterruptActivities(game::ActivityChange::Navigate);
                    m_gateTarget = -1;
                    TalkTo(npc);
                }
            }
        } else if (event.button.button == SDL_BUTTON_LEFT) {
            m_holdingMove = false;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (window.IsMouseCaptured()) {
            m_rightDragged += std::abs(event.motion.xrel) + std::abs(event.motion.yrel);
            if (m_mode == CameraMode::Fly) {
                m_flyCamera.Look(event.motion.xrel, event.motion.yrel);
            } else {
                m_orbitCamera.Look(event.motion.xrel, m_settings.invertTilt ? -event.motion.yrel : event.motion.yrel);
            }
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (m_mode == CameraMode::Player) {
            m_orbitCamera.Zoom(event.wheel.y);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        // While someone is talking, Space or Enter moves the conversation on and Esc ends it.
        if (m_dialogue->IsOpen()) {
            if ((event.key.key == SDLK_SPACE || event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) && !event.key.repeat) {
                m_dialogue->Advance();
                break;
            }
            if (event.key.key == SDLK_ESCAPE) {
                m_dialogue->Close();
                break;
            }
        }
        if (event.key.key == SDLK_ESCAPE && !event.key.repeat) {
            // Esc closes whatever is open (handled above); with nothing open, it opens Settings.
            if (m_journal->IsOpen()) {
                m_journal->Close();
            } else if (m_bagWindow->IsOpen() || m_skillsWindow->IsOpen() || m_characterWindow->IsOpen() || m_bankWindow->IsOpen()) {
                m_bankWindow->Close();
                m_bagWindow->Close();
                m_skillsWindow->Close();
                m_characterWindow->Close();
            } else if ((m_selected != 0 || m_selectedNpc >= 0 || m_selectedPlayer != 0) && m_mode == CameraMode::Player) {
                m_selected = 0; // first Esc lets go of the target
                m_selectedNpc = -1;
                m_selectedPlayer = 0;
            } else if (m_mode == CameraMode::Player) {
                ToggleSettings();
            }
        } else if (event.key.key == SDLK_TAB && m_mode == CameraMode::Player) {
            CycleTarget((event.key.mod & SDL_KMOD_SHIFT) != 0);
        } else if (event.key.key >= SDLK_1 && event.key.key < SDLK_1 + kActionSlots && !event.key.repeat && m_mode == CameraMode::Player) {
            CastSlot(static_cast<int>(event.key.key - SDLK_1)); // the action bar
        } else if (event.key.key == SDLK_SPACE && !event.key.repeat) {
            profile::Mark("first_input");
            m_jumpQueued = true;
        } else if (event.key.key == SDLK_M && !event.key.repeat) {
            if (m_journal->IsOpen()) {
                m_journal->Close();
            }
            ToggleWorldMap();
        } else if (event.key.key == SDLK_Q && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleQuestJournal();
        } else if (event.key.key == SDLK_B && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleBag();
        } else if (event.key.key == SDLK_K && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleSkills();
        } else if (event.key.key == SDLK_C && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleCharacter();
        } else if (event.key.key == SDLK_F1 && !event.key.repeat) {
            if (m_mode == CameraMode::Player) {
                m_mode = CameraMode::Fly;
                m_flyCamera = FlyCamera(m_orbitCamera.Position(), 90.0f, 0.0f);
                m_flyCamera.LookAt(m_player.position + glm::vec3(0, 1.6f, 0));
            } else {
                m_mode = CameraMode::Player;
            }
            MV_INFO("Camera mode: {}", m_mode == CameraMode::Fly ? "fly" : "player");
        }
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        window.SetMouseCaptured(false);
        m_holdingMove = false;
        break;
    default:
        break;
    }
}

} // namespace mv
