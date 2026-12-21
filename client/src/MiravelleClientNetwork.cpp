// Online play: joining the world server, predicting our own movement, and showing other players.

#include "MiravelleClient.h"

#include "ui/Theme.h"

#include "player/Looks.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>

namespace mv {

namespace {

constexpr float kRemoteLabelDistance = 60.0f;
constexpr float kCorrectionEaseRate = 10.0f; // how quickly a server correction is eased away (per second)
const glm::vec4 kNoticeColor{0.75f, 0.85f, 1.0f, 1.0f};

} // namespace

double MiravelleClient::LocalClock()
{
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point start = Clock::now();
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void MiravelleClient::StartNetwork()
{
    m_rules.spawn = m_scene->spawnPosition;
    m_rules.killHeight = tutorial::kSeaLevel + 1.0f;
    m_worldHash = m_treeField.WorldHash(m_scene->collision->ShapesHash());
    if (PlayingOffline()) {
        MV_INFO("Playing offline");
        return;
    }
    if (m_options.guest) {
        NetSession::Settings settings;
        settings.host = m_options.serverHost;
        settings.port = m_options.serverPort;
        settings.name = m_options.name;
        settings.known = &m_knownServers;
        MV_INFO("Joining the world server at {}:{} as a guest", settings.host, settings.port);
        m_net.Start(settings);
        return;
    }
    ShowAccountScreens();
    if (m_options.sampleCharacters) {
        m_accountScreen->ShowCharacters({{1, "Charlie", game::Appearance{false, 1, 0}.Pack(), 4}, {2, "Maren", game::Appearance{true, 3, 2}.Pack(), 2},
            {3, "Tobin", game::Appearance{false, 4, 4}.Pack(), 1}});
    }
    if (!m_options.loginEmail.empty()) {
        m_accountScreen->SetEmail(m_options.loginEmail);
        m_accountScreen->SetBusy(true);
        m_login.LogIn(m_options.loginHost, m_options.loginPort, &m_knownServers, false, m_options.loginEmail, m_options.loginPassword);
    }
}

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

void MiravelleClient::ClearWorldActions()
{
    GetWindow().SetMouseCaptured(false);
    SDL_SetCursor(SDL_GetDefaultCursor());
    m_cursorKind = 0;
    m_rightDragged = -1.0f; // ignore the release of a pre-disconnect press
    m_holdingMove = m_jumpQueued = m_snappingNorth = false;
    m_destination.reset();
    m_route.clear();
    m_clickMarker = {};
    m_predictor.Reset();
    m_drawOffset = {};
    m_logoutMenu->Close();
    m_remoteCharacters.clear();
    m_creatureViews.clear();
    m_goblinModels.clear();
    m_ground.items.clear();
    m_lootWindow->Hide();
    m_lootTarget = m_pickUpTarget = m_hoveredCreature = m_hoveredCorpse = 0;
    m_examineTarget.clear();
    m_selectedNpc = -1;
    m_selectedPlayer = 0;
    m_playerModel.SetTalking(false);
    m_globalCooldown = 0;
    m_spellCooldowns.clear();
    m_playerModel.SetSwingingSword(false);
    m_playerModel.SetSwingingPickaxe(false);
    m_bolts.clear();
    m_bursts.clear();
    m_floaters.clear();
    m_speech.clear();
    m_creatureSpeech.clear();
    m_banners.clear();
    m_bannerTime = 0;
    m_messages.clear();
    m_progressText.clear();
    m_progressTime = 1000.0f;
    m_chat->Close();
    m_chat->TakeSent();
    InterruptActivities(game::ActivityChange::Reset);
    m_dialogue->Close();
    m_talkingTo = m_talkTarget = m_gateTarget = -1;
    m_selected = 0;
    m_gatesSynced = false;
    m_journal->Close();
    m_journal->TakeAbandoned();
    m_reportWindow->TakeSubmitted();
    m_staffWindow->TakeUpdate();
    m_staffWindow->TakeRefresh();
    m_reportWindow->Close();
    m_staffWindow->Close();
    m_reportsFetched = false;
    m_bagWindow->CloseMenu();
    m_bagWindow->Close();
    m_bankWindow->Close();
    m_skillsWindow->Close();
    m_characterWindow->Close();
    m_settingsWindow->Close();
    if (m_worldMap->IsOpen()) ToggleWorldMap();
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

bool MiravelleClient::ExportCollision(const std::string& path) const
{
    const std::vector<std::uint8_t> bytes = m_scene->collision->SaveShapes();
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        MV_ERROR("Couldn't write {}", path);
        return false;
    }
    MV_INFO("Wrote {} collision shapes to {} (hash {:016x})", m_scene->collision->ShapeCount(), path, m_scene->collision->ShapesHash());

    // The trees, beside it, so the server knows where everyone can chop.
    const std::string treePath = std::filesystem::path(path).replace_extension(".trees").string();
    const std::vector<std::uint8_t> treeBytes = m_treeField.Serialize();
    std::ofstream treeOut(treePath, std::ios::binary);
    treeOut.write(reinterpret_cast<const char*>(treeBytes.data()), static_cast<std::streamsize>(treeBytes.size()));
    if (!treeOut) {
        MV_ERROR("Couldn't write {}", treePath);
        return false;
    }
    MV_INFO("Wrote {} trees to {}", m_treeField.Count(), treePath);
    return true;
}

void MiravelleClient::UpdateNetwork(float deltaSeconds)
{
    const double now = LocalClock();
    const auto beforePoll = m_net.GetStatus();
    NetSession::Events events = m_net.Poll(now, glm::vec2(m_player.position.x, m_player.position.z));
    if (events.lostConnection || (beforePoll != m_net.GetStatus() && m_net.GetStatus() == NetSession::Status::Refused)) {
        ClearWorldActions();
    }
    // A final packet and a disconnect can arrive in the same poll. Never
    // reopen a window or replay movement from the interrupted connection.
    if (!m_net.Joined()) return;
    for (std::string& notice : events.notices) {
        ShowMessage(std::move(notice), m_net.GetStatus() == NetSession::Status::Refused ? glm::vec4(1.0f, 0.6f, 0.5f, 1.0f) : kNoticeColor);
    }

    if (events.welcome) {
        const net::Welcome& welcome = *events.welcome;
        if (welcome.worldHash != m_worldHash) {
            MV_WARN("Our world ({:016x}) differs from the server's ({:016x}); re-export it with --export-collision", m_worldHash, welcome.worldHash);
            ShowMessage("This game's world doesn't match the server's, so movement may stutter.", {1.0f, 0.6f, 0.5f, 1.0f});
        }
        // The server decides where we are.
        if (glm::distance(welcome.state.position, m_player.position) > 0.5f) {
            m_destination.reset();
            m_route.clear();
        }
        m_player = welcome.state;
        m_characterName = welcome.name;
        m_characterRole = welcome.role;
        if (welcome.resumed) {
            m_playerYaw = welcome.yaw;
        }
        m_predictor.Reset(welcome.lastSequence);
        m_drawOffset = glm::vec3(0.0f);
        if (!welcome.resumed && !m_devSetup.Empty()) {
            m_net.SendDevSetup(m_devSetup); // only --dev servers accept these
        }
    }

    // The server's word on our character and the trees replaces whatever we had.
    if (events.progress) {
        m_character = std::move(*events.progress);
    }
    if (events.felledTrees) {
        for (std::uint32_t i = 0; i < GatherCount(); ++i) {
            m_treeField.SetStanding(i);
            if (IsRock(static_cast<int>(i))) {
                RockAt(static_cast<int>(i)).SetBroken(false);
            } else {
                m_trees[i].SetFelled(false);
            }
        }
        for (const std::uint32_t tree : *events.felledTrees) {
            if (tree < GatherCount()) {
                m_treeField.Fell(tree);
                if (IsRock(static_cast<int>(tree))) {
                    RockAt(static_cast<int>(tree)).SetBroken(true);
                } else {
                    m_trees[tree].SetFelled(true);
                }
            }
        }
    }
    if (events.creatures && m_net.Joined()) {
        ApplyCreatures(*events.creatures);
    }
    for (net::LootContents& loot : events.loot) ShowLoot(loot.creature, std::move(loot.items));
    if (events.ground) {
        m_ground.items = std::move(*events.ground);
    }
    if (events.openGates) {
        SetGates(*events.openGates, !m_gatesSynced);
        m_gatesSynced = true;
    }
    ApplyGameEvents(events.gameEvents);
    if (events.reports) m_staffWindow->SetReports(std::move(events.reports->reports));
    for (const net::ChatLine& line : events.chat) {
        if (line.channel == net::ChatChannel::Say) {
            Hear(line.from, line.text);
        } else {
            m_chat->AddLine(line.from, line.text, ChatBox::Kind::System, m_time);
        }
    }

    if (events.playerState && m_net.Joined()) {
        const glm::vec3 before = m_player.position;
        const net::Predictor::Correction correction =
            m_predictor.Reconcile(*events.playerState, m_player, *m_scene->collision, m_rules, m_motor);
        if (correction.applied) {
            if (correction.teleported) {
                m_drawOffset = glm::vec3(0.0f);
                if (glm::distance(before, m_player.position) > net::Predictor::kSnapDistance) {
                    MV_INFO("The server moved us to {:.1f}, {:.1f}", m_player.position.x, m_player.position.z);
                    FaceSpawn();
                }
            } else {
                m_drawOffset += correction.offset;
                if (glm::length(correction.offset) > 0.05f) {
                    MV_DEBUG("Server corrected us by {:.2f} m", glm::length(correction.offset));
                }
            }
        }
    }
    m_drawOffset *= std::exp(-deltaSeconds * kCorrectionEaseRate);

    m_net.SendMovement(now, m_predictor.Pending());
}

void MiravelleClient::MovePlayer(const MoveInput& input, float deltaSeconds)
{
    if (WorldPaused()) return;
    if ((input.jump || glm::length(input.direction) > 0.0f) && (m_choppingTree >= 0 || m_smelting || m_fishing || m_cooking)) {
        InterruptActivities(game::ActivityChange::Move);
    }
    if (PlayingOffline()) {
        StepCharacter(m_player, input, *m_scene->collision, deltaSeconds, m_motor);
        // Fell off the cliffs into the sea: back to the start.
        if (m_player.position.y < m_rules.killHeight) {
            MV_INFO("Fell into the sea; respawning");
            Respawn();
        }
        // Sent across the sea (the server does the same online).
        const glm::vec2 here(m_player.position.x, m_player.position.z);
        if (const std::optional<glm::vec2> to = game::WrongLand(m_character, here, {m_rules.spawn.x, m_rules.spawn.z})) {
            m_player = CharacterState{};
            m_player.position = glm::vec3(to->x, m_scene->collision->GroundHeight(to->x, to->y, 1000.0f, 0.0f), to->y);
            m_drawOffset = glm::vec3(0.0f);
            FaceSpawn();
        }
        return;
    }

    // Online: move now, and keep each step to send to the server and to replay when it answers.
    net::MoveCommand command;
    command.direction = input.direction;
    command.speed = input.speed;
    command.yaw = m_playerYaw;
    const glm::vec3 before = m_player.position;
    float remaining = deltaSeconds;
    bool first = true;
    while (remaining > 1e-6f) {
        command.deltaSeconds = std::min(remaining, net::kMaxCommandSeconds);
        command.jump = input.jump && first;
        m_predictor.Step(m_player, command, *m_scene->collision, m_rules, m_motor);
        remaining -= command.deltaSeconds;
        first = false;
    }
    if (glm::distance(before, m_player.position) > net::Predictor::kSnapDistance) {
        MV_INFO("Fell into the sea; respawning");
        m_drawOffset = glm::vec3(0.0f);
        FaceSpawn();
    }
}

void MiravelleClient::UpdateRemoteCharacters(float deltaSeconds)
{
    const auto& remotes = m_net.Remotes();
    for (auto it = m_remoteCharacters.begin(); it != m_remoteCharacters.end();) {
        it = remotes.contains(it->first) ? std::next(it) : m_remoteCharacters.erase(it);
    }
    const double renderTime = m_net.RenderTime(LocalClock());
    for (const auto& [id, remote] : remotes) {
        auto [it, added] = m_remoteCharacters.try_emplace(id);
        RemoteCharacter& character = it->second;
        if (added) {
            CharacterAppearance look;
            look.female = (remote.appearance & net::kAppearanceFemale) != 0;
            look.tunic = {0.20f, 0.16f, 0.10f, 1.0f}; // other travellers wear brown, so they stand apart from you
            character.model.emplace(look);
            character.name = remote.name;
            character.role = remote.role;
        }
        remote.snapshots.Sample(renderTime, character.shown);
        // What they're wearing and holding, as the server says.
        const game::ShownGear gear = game::UnpackGear(character.shown.gear);
        character.model->SetWearing(gear.helmet, gear.platebody, gear.platelegs);
        character.model->SetWearingCloak(gear.cloak);
        character.model->SetNecroGear(gear.robes, gear.hood, gear.boneStaff);
        character.model->SetHoldingAxe(gear.hand == game::GearHand::Axe);
        character.model->SetHoldingPickaxe(gear.hand == game::GearHand::Pickaxe);
        character.model->SetHoldingSword(gear.hand == game::GearHand::Sword);
        character.model->SetSwingingSword(character.shown.action == net::Action::Fighting && gear.hand == game::GearHand::Sword);
        character.model->SetSwingingPickaxe(character.shown.action == net::Action::Mining);
        character.model->SetChopping(character.shown.action != net::Action::None && character.shown.action != net::Action::Fishing &&
                                         character.shown.action != net::Action::Cooking);
        character.model->SetFishing(character.shown.action == net::Action::Fishing);
        character.model->SetCooking(character.shown.action == net::Action::Cooking);
        character.model->Animate(character.shown.speed, character.shown.grounded, deltaSeconds);
    }
}

void MiravelleClient::AppendRemoteDrawItems(std::vector<DrawItem>& items) const
{
    for (const auto& [id, character] : m_remoteCharacters) {
        character.model->AppendDrawItems(character.shown.position, character.shown.yaw, items);
    }
}

void MiravelleClient::DrawRemoteLabels(int screenWidth, int screenHeight)
{
    if (!m_hudFont || !m_settings.showNames || m_remoteCharacters.empty()) {
        return;
    }
    m_canvas->Begin(screenWidth, screenHeight);
    for (const auto& [id, character] : m_remoteCharacters) {
        const glm::vec3 head = character.shown.position + glm::vec3(0.0f, Npc::kHeight + 0.35f, 0.0f);
        if (glm::distance(character.shown.position, m_player.position) > kRemoteLabelDistance) {
            continue;
        }
        const glm::vec4 clip = m_lastViewProj * glm::vec4(head, 1.0f);
        if (clip.w <= 0.1f) {
            continue;
        }
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        // Players' names are pale blue; NPCs' are yellow. Staff carry their position in front: [Admin] in red, [Mod] in green.
        const std::string tag = character.role == game::Role::Player ? "" : std::string("[") + game::RoleName(character.role) + "] ";
        const float tw = m_hudFont->Measure(tag);
        const float w = tw + m_hudFont->Measure(character.name);
        const glm::vec2 at(p.x - w * 0.5f, p.y - m_hudFont->LineHeight());
        if (!tag.empty()) {
            const glm::vec4 tagColor = character.role == game::Role::Admin ? glm::vec4(1.0f, 0.45f, 0.35f, 1.0f) : glm::vec4(0.5f, 0.95f, 0.55f, 1.0f);
            m_canvas->TextHalo(*m_hudFont, at, tag, tagColor, {0.0f, 0.0f, 0.0f, 0.75f}, 1.6f);
        }
        m_canvas->TextHalo(*m_hudFont, at + glm::vec2(tw, 0.0f), character.name, {0.72f, 0.86f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.75f}, 1.6f);
    }
    m_canvas->End();
}

void MiravelleClient::Hear(const std::string& from, const std::string& text)
{
    m_chat->AddLine(from, text, ChatBox::Kind::Say, m_time);
    m_speech[from] = {text, m_time};
}

void MiravelleClient::DrawSpeechBubbles(int screenWidth, int screenHeight)
{
    if (!m_hudFont || (m_speech.empty() && m_creatureSpeech.empty())) return;
    // A bubble stays up long enough to read: a few seconds, longer for more words.
    auto seconds = [](const std::string& text) { return std::min(12.0f, 4.0f + static_cast<float>(text.size()) * 0.06f); };
    std::erase_if(m_speech, [&](const auto& entry) { return m_time - entry.second.time > seconds(entry.second.text); });
    std::erase_if(m_creatureSpeech, [&](const auto& entry) { return m_time - entry.second.time > seconds(entry.second.text) || !m_creatureViews.contains(entry.first); });

    // Who's where: us, and everyone we can see.
    std::vector<std::pair<const SpeechBubble*, glm::vec3>> shown;
    const std::string me = m_characterName.empty() ? "Traveller" : m_characterName;
    const glm::vec3 overHead(0.0f, Npc::kHeight + 0.35f, 0.0f);
    if (const auto it = m_speech.find(me); it != m_speech.end()) shown.push_back({&it->second, PlayerDrawPosition() + overHead});
    for (const auto& [id, character] : m_remoteCharacters) {
        if (const auto it = m_speech.find(character.name); it != m_speech.end() && character.name != me &&
            glm::distance(character.shown.position, m_player.position) <= kRemoteLabelDistance) {
            shown.push_back({&it->second, character.shown.position + overHead});
        }
    }
    for (const auto& [id, bubble] : m_creatureSpeech) {
        const CreatureView& v = m_creatureViews.at(id);
        // Over where it fell (its head is on the ground by now, so a little above its standing height's middle).
        shown.push_back({&bubble, CreatureFeet(v) + glm::vec3(0.0f, 0.6f * CreatureHeight(v) + 0.35f, 0.0f)});
    }
    if (shown.empty()) return;

    m_canvas->Begin(screenWidth, screenHeight);
    const Font& font = *m_hudFont;
    const float line = font.LineHeight() + 2.0f;
    const glm::vec4 fill{0.97f, 0.95f, 0.9f, 1.0f}, ink{0.12f, 0.1f, 0.08f, 1.0f};
    for (const auto& [bubble, feet] : shown) {
        const glm::vec4 clip = m_lastViewProj * glm::vec4(feet, 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 head((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float age = m_time - bubble->time, life = seconds(bubble->text);
        const float alpha = std::clamp(std::min(age / 0.15f, (life - age) / 0.5f), 0.0f, 1.0f);

        const std::vector<std::string> rows = ChatBox::WrapText(font, bubble->text, 240.0f);
        float width = 0.0f;
        for (const std::string& r : rows) width = std::max(width, font.Measure(r));
        const glm::vec2 pad(12.0f, 8.0f);
        const float height = static_cast<float>(rows.size()) * line - 2.0f;
        // Sits above their name, its tail pointing down at them.
        const glm::vec2 max(head.x + width * 0.5f + pad.x, head.y - font.LineHeight() - 14.0f);
        const glm::vec2 min(head.x - width * 0.5f - pad.x, max.y - height - pad.y * 2.0f);
        m_canvas->Shadow(min, max, ui::WithAlpha(ui::kShadow, 0.8f * alpha), 10.0f, 10.0f);
        m_canvas->Rect(min, max, ui::WithAlpha(fill, 0.95f * alpha), 10.0f, 1.0f, ui::WithAlpha(glm::vec4(0.0f, 0.0f, 0.0f, 0.25f), alpha));
        for (int k = 0; k < 4; ++k) { // the tail: a few narrowing steps
            const float hw = 6.0f - static_cast<float>(k) * 1.5f, ty = max.y + static_cast<float>(k) * 2.0f;
            m_canvas->Rect({head.x - hw, ty - 1.0f}, {head.x + hw, ty + 2.0f}, ui::WithAlpha(fill, 0.95f * alpha));
        }
        float y = min.y + pad.y;
        for (const std::string& r : rows) {
            m_canvas->Text(font, {head.x - font.Measure(r) * 0.5f, y}, r, ui::WithAlpha(ink, alpha));
            y += line;
        }
    }
    m_canvas->End();
}

void MiravelleClient::DrawConnectionStatus(int screenWidth, int screenHeight)
{
    if (!m_hudFont || PlayingOffline() || m_inAccountScreens) {
        return;
    }
    if (WorldPaused()) {
        const auto status = m_net.GetStatus();
        const std::string title = status == NetSession::Status::Refused ? "Unable to continue" :
            status == NetSession::Status::Synchronizing ? "Loading character..." :
            status == NetSession::Status::Reconnecting ? "Reconnecting..." : "Connecting to the world...";
        const std::string detail = status == NetSession::Status::Refused ? m_net.RefusedReason() :
            "Waiting for the server. Your controls are paused.";
        const glm::vec2 centre(screenWidth * 0.5f, screenHeight * 0.5f);
        const float width = std::min(480.0f, screenWidth - 24.0f);
        const auto lines = ChatBox::WrapText(*m_hudFont, detail, width - 40.0f);
        const float line = m_hudFont->LineHeight();
        const glm::vec2 half(width * 0.5f, 76.0f + lines.size() * line * 0.5f);
        m_canvas->Begin(screenWidth, screenHeight);
        m_canvas->Rect({0, 0}, centre * 2.0f, ui::kBackdrop);
        ui::Panel(*m_canvas, centre - half, centre + half);
        float y = centre.y - half.y + 34.0f;
        ui::TextCentred(*m_canvas, *m_hudFont, {centre.x, y}, title, ui::kGold);
        y += 32.0f;
        for (const auto& row : lines) {
            ui::TextCentred(*m_canvas, *m_hudFont, {centre.x, y}, row, ui::kText);
            y += line;
        }
        m_returnMin = {centre.x - 138.0f, centre.y + half.y - 62.0f};
        m_returnMax = m_returnMin + glm::vec2(276, 40);
        ui::Button(*m_canvas, *m_hudFont, m_returnMin, m_returnMax,
            m_login.Connected() ? "Character selection (Esc)" : "Return to login (Esc)", CursorPixels());
        m_canvas->End();
        return;
    }
    const auto text = std::format("Online  {} ms", m_net.PingMs());
    const glm::vec4 dot{0.45f, 0.85f, 0.4f, 1.0f};
    // Under the minimap, below where the waypoint line goes.
    m_canvas->Begin(screenWidth, screenHeight);
    const glm::vec2 mapMin = m_minimap->ScreenMin(screenWidth);
    const glm::vec2 mapMax = m_minimap->ScreenMax(screenWidth);
    const float width = m_hudFont->Measure(text) + 18.0f;
    const glm::vec2 at((mapMin.x + mapMax.x) * 0.5f - width * 0.5f, mapMax.y + ClockSpace() + 22.0f + m_hudFont->LineHeight());
    const float mid = at.y + m_hudFont->LineHeight() * 0.5f;
    const glm::vec2 pMin(at.x - 12.0f, at.y - 5.0f), pMax(at.x + width + 12.0f, at.y + m_hudFont->LineHeight() + 5.0f);
    m_canvas->Rect(pMin, pMax, ui::kPanel, (pMax.y - pMin.y) * 0.5f, 1.0f, ui::kBorder);
    m_canvas->Rect({at.x, mid - 4.0f}, {at.x + 8.0f, mid + 4.0f}, dot, 4.0f);
    m_canvas->Text(*m_hudFont, at + glm::vec2(18.0f, 0.0f), text, ui::kTextDim);
    m_canvas->End();
}

} // namespace mv
