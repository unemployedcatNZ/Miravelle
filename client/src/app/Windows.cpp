#include "app/MiravelleClient.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/MainlandTerrain.h"

#include <SDL3/SDL.h>

// Opening, closing and drawing the windows: bag, skills, character, quest log and settings.
namespace mv {

void MiravelleClient::ToggleQuestJournal()
{
    m_questLogHintTime = -1.0f; // they've found it
    m_menuBar->Find("quests")->highlighted = false;
    if (m_journal->IsOpen()) {
        m_journal->Close();
        return;
    }
    if (m_worldMap->IsOpen()) {
        m_worldMap->Close();
    }
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_settingsWindow->Close();
    m_journal->Open(m_character.quests);
    MV_DEBUG("Quest Log opened");
}

void MiravelleClient::ToggleSettings()
{
    if (m_settingsWindow->IsOpen()) {
        m_settingsWindow->Close();
        return;
    }
    m_journal->Close();
    if (m_worldMap->IsOpen()) {
        m_worldMap->Close();
    }
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_settingsWindow->Open();
    MV_DEBUG("Settings opened");
}

void MiravelleClient::ApplySettings()
{
    Window& window = GetWindow();
    window.SetFullscreen(m_settings.fullscreen);
    window.SetVSync(m_settings.vsync);
    m_music.Start(m_settings.musicVolume); // the first time, it starts; after that, just the volume
    m_sounds.Start(m_settings.soundVolume);
    m_orbitCamera.fovDegrees = m_settings.fieldOfView;
    m_orbitCamera.mouseSensitivity = 0.15f * m_settings.mouseSensitivity;
    if (!m_settings.rotateMinimap) {
        m_minimap->upDirection = {0.0f, 1.0f}; // north up
    }
}

// --- Bag and Skills panels ----------------------------------------------------------------------

void MiravelleClient::ToggleBag()
{
    m_skillsWindow->Close();
    m_bagWindow->Toggle();
    if (m_bagWindow->IsOpen()) {
        m_menuBar->Find("bag")->highlighted = false;
    }
}

void MiravelleClient::ToggleSkills()
{
    m_bagWindow->Close();
    m_skillsWindow->Toggle();
    if (m_skillsWindow->IsOpen()) {
        m_menuBar->Find("skills")->highlighted = false;
    }
}

void MiravelleClient::ToggleCharacter()
{
    m_characterWindow->Toggle();
    if (m_characterWindow->IsOpen()) {
        m_menuBar->Find("character")->highlighted = false;
    }
}

bool MiravelleClient::HandleSidePanelEvent(const SDL_Event& event)
{
    const glm::vec2 mouse = CursorPixels();
    if (m_characterWindow->HandleDrag(event, mouse)) {
        return true; // turning the character in the Character window
    }
    const bool leftClick = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT;
    const bool rightClick = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_RIGHT;
    // The loot window: click an item to take it, Take all for everything, the cross (or Esc) to close.
    if (m_lootWindow->IsOpen()) {
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_lootWindow->Hide();
            return true;
        }
        if ((leftClick || rightClick) && m_lootWindow->Contains(mouse)) {
            if (leftClick && m_lootWindow->CloseButtonContains(mouse)) m_lootWindow->Hide();
            else if (const auto take = m_lootWindow->TakeAt(mouse)) RequestLoot(m_lootWindow->Creature(), *take);
            return true;
        }
    }
    // The bag menu draws above the bank and may extend across its slots.
    if (!((leftClick || rightClick) && m_bagWindow->MenuContains(mouse))) {
        bool used = false;
        if (const auto action = m_bankWindow->HandleEvent(event, mouse, m_character.bank, used)) DoBankAction(*action);
        if (used) return true;
    }
    // The bag's right-click menu takes the next click, wherever it lands.
    if (m_bagWindow->MenuOpen() && (leftClick || rightClick)) {
        const int slot = m_bagWindow->MenuSlot();
        const auto choice = leftClick ? m_bagWindow->MenuChoiceAt(mouse, m_character.bag) : std::nullopt;
        const bool overMenu = m_bagWindow->MenuContains(mouse);
        m_bagWindow->CloseMenu();
        if (choice == BagWindow::Choice::Equip) EquipFromBag(slot);
        if (choice == BagWindow::Choice::Eat) EatFromBag(slot);
        if (choice == BagWindow::Choice::Drop) DropFromBag(slot);
        if (choice && *choice >= BagWindow::Choice::Deposit1) DepositToBank(slot, BagWindow::DepositCount(*choice));
        if (choice || overMenu) return true;
        if (!rightClick || !m_bagWindow->Contains(mouse)) return m_bagWindow->Contains(mouse);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE && m_bagWindow->MenuOpen()) {
        m_bagWindow->CloseMenu();
        return true;
    }
    if (rightClick && m_bagWindow->IsOpen() && m_bagWindow->Contains(mouse)) {
        if (const auto slot = m_bagWindow->SlotAt(mouse, m_character.bag)) m_bagWindow->OpenMenu(*slot, mouse + glm::vec2(-156.0f, 6.0f)); // to the left: the bag is at the screen's right edge
        return true;
    }
    for (SidePanel* panel : {static_cast<SidePanel*>(m_bagWindow.get()), static_cast<SidePanel*>(m_skillsWindow.get()),
             static_cast<SidePanel*>(m_characterWindow.get())}) {
        if (!panel->IsOpen()) {
            continue;
        }
        if (leftClick && panel->Contains(mouse)) {
            if (panel->CloseButtonContains(mouse)) {
                panel->Close();
            } else if (!m_bankWindow->IsOpen() && mouse.y < panel->Origin().y + 44) {
                m_dragPanel = panel;
                m_dragOffset = mouse - panel->Origin();
            } else if (panel == m_bagWindow.get()) {
                // Clicking gear in the bag puts it on; clicking food eats it. With the bank open, it goes in the bank.
                if (const auto slot = m_bagWindow->SlotAt(mouse, m_character.bag); slot && m_bankWindow->IsOpen()) {
                    DepositToBank(*slot, m_bankWindow->Amount());
                } else if (slot) {
                    const ItemDef* def = FindItem(m_character.bag.Slots()[static_cast<std::size_t>(*slot)].item);
                    if (def && def->Equippable()) EquipFromBag(*slot);
                    else if (def && (def->Edible() || def->Raw())) EatFromBag(*slot); // raw: told it needs cooking
                }
            } else if (panel == m_characterWindow.get()) {
                if (const auto slot = m_characterWindow->GearAt(mouse)) UnequipSlot(*slot);
                else if (const auto tool = m_characterWindow->ToolAt(mouse)) TakeToolFromBelt(*tool);
            }
            return true;
        }
        if (event.type == SDL_EVENT_MOUSE_WHEEL && panel->Contains(mouse)) {
            return true;
        }
    }
    return false;
}

void MiravelleClient::DrawSidePanels(int screenWidth, int screenHeight)
{
    const glm::vec2 screen(screenWidth, screenHeight);
    const glm::vec2 anchor = screen - glm::vec2(18, 88);
    const auto place = [&](ui::Widget id, const SidePanel& panel, glm::vec2 corner) {
        if (m_bankWindow->IsOpen()) return corner;
        return m_settings.layout.Place(id, screen, corner - panel.Size(), panel.Size()).max;
    };
    m_menuBar->Find("bag")->active = m_bagWindow->IsOpen();
    m_bagWindow->SetBanking(m_bankWindow->IsOpen());
    DepositFirstForTesting();
    m_menuBar->Find("skills")->active = m_skillsWindow->IsOpen();
    m_menuBar->Find("character")->active = m_characterWindow->IsOpen();
    glm::vec2 characterAnchor = anchor;
    if (m_bagWindow->IsOpen()) characterAnchor.x -= m_bagWindow->Size().x + 12.0f;
    const glm::vec2 bankAnchor = characterAnchor; // the bank beside the Bag, and the Character window beyond it
    if (m_bankWindow->IsOpen()) characterAnchor.x -= m_bankWindow->Size().x + 12.0f;
    if (m_options.bagMenu && m_bagWindow->IsOpen() && !m_character.bag.Slots()[0].item.empty()) {
        m_options.bagMenu = false;
        m_bagWindow->OpenMenu(0, anchor - glm::vec2(m_bagWindow->Size().x + 10.0f, m_bagWindow->Size().y - 40.0f));
    }
    else if (m_skillsWindow->IsOpen()) characterAnchor.x -= m_skillsWindow->Size().x + 12.0f;
    // Drawn first, so the Bag's and Skills' tooltips (which open to their left) go over it.
    RenderPortrait();
    m_characterWindow->Draw(*m_canvas, screenWidth, screenHeight, place(ui::Widget::Character, *m_characterWindow, characterAnchor), CursorPixels(),
        m_characterName.empty() ? "Traveller" : m_characterName, m_character, m_portrait.Texture(), m_characterRole,
        CharacterStats{m_health, m_maxHealth, m_mana, m_maxMana});
    m_bankWindow->Draw(*m_canvas, screenWidth, screenHeight, bankAnchor, CursorPixels(), m_character.bank, m_time);
    m_bagWindow->Draw(*m_canvas, screenWidth, screenHeight, place(ui::Widget::Bag, *m_bagWindow, anchor), CursorPixels(), m_character.bag, m_character.coins, m_time);
    m_skillsWindow->Draw(*m_canvas, screenWidth, screenHeight, place(ui::Widget::Skills, *m_skillsWindow, anchor), CursorPixels(), m_character.skills);
}

} // namespace mv
