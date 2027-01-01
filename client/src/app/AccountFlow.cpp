#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "player/Looks.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <string>
#include <utility>

// The screens before the world: logging in and choosing a character.
namespace mv {

void MiravelleClient::LogOutToCharacters()
{
    MV_INFO("Logging out of the world");
    if (PlayingOffline() || !m_login.Connected()) {
        ShowAccountScreens(); // a guest, offline, or the login was lost: log in again
        return;
    }
    ShowAccountScreens({}, false, true);
    m_accountScreen->SetBusy(true);
    m_login.ListCharacters(); // the answer shows the character list
}

void MiravelleClient::ShowAccountScreens(std::string message, bool problem, bool keepLogin)
{
    m_inAccountScreens = true;
    m_net.Shutdown();
    if (!keepLogin) m_login.Close();
    ClearWorldActions();
    m_character = game::NewCharacter();
    m_characterRole = game::Role::Player;
    Respawn();
    if (!keepLogin) m_accountScreen->ShowLogin(std::move(message), problem);
}

void MiravelleClient::SetPlayerLook(const game::Appearance& look)
{
    const std::uint8_t packed = look.Pack();
    if (packed != m_shownLook) {
        m_playerModel = CharacterModel(LookFor(look));
        m_shownLook = packed;
    }
}

void MiravelleClient::UpdateAccountScreens(float deltaSeconds)
{
    AccountScreen& screen = *m_accountScreen;
    using Type = AccountScreen::Action::Type;
    const AccountScreen::Action action = screen.TakeAction();
    if (action.type != Type::None) profile::Mark("first_input");
    switch (action.type) {
    case Type::LogIn:
    case Type::CreateAccount:
        m_login.LogIn(m_options.loginHost, m_options.loginPort, &m_knownServers, action.type == Type::CreateAccount, action.email, action.password);
        break;
    case Type::CreateCharacter:
        m_login.CreateCharacter(action.name, action.appearance.Pack());
        break;
    case Type::DeleteCharacter:
        m_login.DeleteCharacter(action.id);
        break;
    case Type::RefreshCharacters:
        if (m_login.Connected()) m_login.ListCharacters();
        else screen.ShowLogin("Connection lost. Please log in again.", true);
        break;
    case Type::Play:
        profile::Mark("character_selected");
        m_login.Play(action.id);
        break;
    case Type::LogOut:
        m_login.Close();
        screen.ShowLogin();
        break;
    case Type::Quit:
        RequestQuit();
        break;
    case Type::None:
        break;
    }

    LoginSession::Events events = m_login.Poll(LocalClock());
    if (!events.failure.empty()) {
        screen.ShowProblem(events.failure);
    }
    if (events.list) {
        net::CharacterList& list = *events.list;
        if (list.refreshFailed) {
            screen.ShowUnavailable(list.message);
        } else if (!list.ok && screen.CurrentPage() == AccountScreen::Page::Login) {
            screen.ShowLogin(list.message, true);
        } else if (!list.ok) {
            screen.ShowProblem(list.message);
            if (!list.characters.empty()) screen.ShowCharacters(list.characters, list.message, true);
        } else {
            screen.ShowCharacters(list.characters, list.message, false);
            // --play <name>: straight into the world.
            if (!m_options.playName.empty() && !m_autoPlayed) {
                m_autoPlayed = true;
                for (const net::CharacterInfo& c : list.characters) {
                    if (game::TidyName(m_options.playName) == c.name) {
                        screen.SetBusy(true);
                        profile::Mark("character_selected");
                        m_login.Play(c.id);
                    }
                }
            }
        }
    }
    if (events.ticket) {
        // In we go: the world server takes it from here.
        const game::Appearance look = screen.PreviewLook();
        // The login stays open while we play, so Log Out can go straight back to the character list.
        m_inAccountScreens = false;
        SetPlayerLook(look);
        Respawn();
        NetSession::Settings settings;
        settings.worldHash = m_worldHash;
        settings.host = events.ticket->host;
        settings.port = events.ticket->port;
        settings.ticket = events.ticket->ticket;
        settings.appearance = look.Pack();
        settings.known = &m_knownServers;
        MV_INFO("Entering the world at {}:{}", settings.host, settings.port);
        m_net.Start(settings);
        return;
    }

    // Show the character being chosen or made, turned to face us, a little right of centre (the panel is on the left).
    if (screen.HasPreview()) {
        SetPlayerLook(screen.PreviewLook());
        // Dressed as they were when last played.
        const game::ShownGear gear = game::UnpackGear(screen.PreviewGear());
        m_playerModel.SetWearing(gear.helmet, gear.platebody, gear.platelegs);
        m_playerModel.SetWearingCloak(gear.cloak);
        m_playerModel.SetNecroGear(gear.robes, gear.hood, gear.boneStaff);
        m_playerModel.SetHoldingAxe(gear.hand == game::GearHand::Axe);
        m_playerModel.SetHoldingPickaxe(gear.hand == game::GearHand::Pickaxe);
        m_playerModel.SetHoldingSword(gear.hand == game::GearHand::Sword);
        m_playerModel.SetSwingingSword(false);
    }
    m_playerYaw = glm::radians(90.0f - m_scene->spawnYawDegrees) + 3.14159265f;
    m_playerModel.Animate(0.0f, true, deltaSeconds);
    const glm::vec2 f = m_orbitCamera.FlatForward();
    const glm::vec3 right(-f.y, 0.0f, f.x);
    m_orbitCamera.Update(m_player.position + glm::vec3(0.0f, 1.2f, 0.0f) - right * 1.1f, deltaSeconds, &tutorial::TerrainHeight);
}

} // namespace mv
