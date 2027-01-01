#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "ui/Theme.h"
#include "world/DayNight.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/MainlandTerrain.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>

// Draws a frame: the world, everyone in it, and the interface over the top.
namespace mv {

void MiravelleClient::OnRender()
{
    Window& window = GetWindow();
    RenderView view;
    view.width = window.PixelWidth();
    view.height = window.PixelHeight();
    view.ambientOcclusion = m_settings.ambientOcclusion;
    view.bloom = m_settings.bloom;
    view.outlines = m_settings.outlines;
    view.lightShafts = m_settings.lightShafts;

    // The first time this character sees Velthymyr burned, it has to be built: a few seconds behind a loading screen.
    const Land land = WantedLand();
    if (land == Land::Burned && !m_burnedScene) {
        if (++m_burnLoadingFrames > 2) {
            ActivateLand(land); // once the loading screen is up
            m_burnLoadingFrames = 0;
        }
        profile::Frame("loading", view.width, view.height);
        DrawBurnLoading(view.width, view.height);
        SaveShotIfDue(view.width, view.height);
        return;
    }
    ActivateLand(land);
    {
        // Near Thornfield's burning farm, its own music takes over.
        const bool thornfield = m_land == Land::Mainland &&
                                glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kFarm) < mainland::kFarmRadius + 70.0f;
        // In the Dreadwood, and Dreadmere at its heart, the haunted waltz.
        const bool dreadwood = m_land == Land::Mainland &&
                               glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kDreadwood) < mainland::kDreadwoodRadius;
        // Round Castle Vesperrath too.
        const bool castle = m_land == Land::Mainland &&
                            glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kVampireCastle) < 130.0f;
        const bool hospital = m_land == Land::Mainland && // and Greymarsh Hospital
                              glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kHospital) < 90.0f;
        m_music.SetPiece(m_land == Land::Burned ? Music::Piece::Burned
                         : dreadwood || castle || hospital ? Music::Piece::Dreadwood
                         : thornfield           ? Music::Piece::Thornfield
                         : m_land == Land::Mainland ? Music::Piece::Mainland
                                                    : Music::Piece::Velthymyr);
    }
    TutorialCastleScene& scene = Shown();
    std::vector<DrawItem> items;
    items.push_back({&scene.mesh, glm::mat4(1.0f)});
    if (m_land == Land::Mainland && glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kVampireCastle) < 260.0f) {
        if (!m_bats) m_bats.emplace();
        m_bats->Append(m_time, items);
    }

    if (m_mode == CameraMode::Fly) {
        view.view = m_flyCamera.View();
        view.projection = m_flyCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_flyCamera.Position();
    } else {
        view.view = m_orbitCamera.View();
        view.projection = m_orbitCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_orbitCamera.Position();
    }
    // A portrait lens and an off-centre projection leave room for the character list
    // without changing the player's camera or zoom when they enter the world.
    const bool preview = m_inAccountScreens && m_accountScreen->HasPreview();
    if (preview) {
        const glm::vec2 f = m_orbitCamera.FlatForward();
        const glm::vec3 focus = PlayerDrawPosition() + glm::vec3(0, 0.88f, 0);
        view.cameraPosition = focus + glm::vec3(-f.x * 3.6f, 0.38f, -f.y * 3.6f);
        view.view = glm::lookAt(view.cameraPosition, focus, glm::vec3(0, 1, 0));
        view.projection = glm::perspective(glm::radians(48.0f), window.AspectRatio(), 0.08f, 1500.0f);
        view.projection[2][0] = -0.36f;
    }
    m_lastViewProj = view.projection * view.view;
    m_lastView = view.view;
    m_lastProjection = view.projection;

    // In first person, hide the body so it doesn't block the view (it still casts a shadow).
    const bool firstPerson = !preview && m_mode == CameraMode::Player && m_orbitCamera.IsFirstPerson();
    const std::size_t firstCharacterItem = items.size();
    if (!m_inAccountScreens || m_accountScreen->HasPreview()) {
        m_playerModel.AppendDrawItems(PlayerDrawPosition(), m_playerYaw, items);
    }
    for (std::size_t i = firstCharacterItem; i < items.size(); ++i) {
        items[i].visible = !firstPerson;
    }
    m_clickMarker.AppendDrawItems(items);
    m_waypointMarker.AppendDrawItems(items, m_player.position);
    for (const Npc& npc : m_npcs) {
        if (npc.dead) {
            // Lying on their back where they stood.
            const std::size_t first = items.size();
            npc.model->AppendDrawItems(glm::vec3(0.0f), npc.restingYaw, items);
            const glm::vec3 right(std::cos(npc.restingYaw), 0.0f, -std::sin(npc.restingYaw));
            const glm::mat4 place = glm::rotate(glm::translate(glm::mat4(1.0f), npc.position + glm::vec3(0.0f, 0.14f, 0.0f)), -1.52f, right);
            for (std::size_t i = first; i < items.size(); ++i) items[i].transform = place * items[i].transform;
            continue;
        }
        if (!NpcShown(npc) || glm::distance(npc.position, view.cameraPosition) > 170.0f) continue; // a speck from there
        if (npc.scale == 1.0f) {
            npc.model->AppendDrawItems(npc.position, npc.yaw, items);
            continue;
        }
        const std::size_t first = items.size();
        npc.model->AppendDrawItems(glm::vec3(0.0f), npc.yaw, items);
        const glm::mat4 place = glm::scale(glm::translate(glm::mat4(1.0f), npc.position), glm::vec3(npc.scale));
        for (std::size_t i = first; i < items.size(); ++i) items[i].transform = place * items[i].transform;
    }
    AppendCreatureDrawItems(items);
    AppendSpellDrawItems(items);
    if (m_ringRed) AppendSelectionRing(items);
    AppendRemoteDrawItems(items);
    if (m_land != Land::Mainland) { // the island's trees, rocks and gates are far out of sight from there
        for (const GateModel& gate : m_gateModels) gate.AppendDrawItems(items);
        for (const ChoppableTree& tree : m_trees) {
            tree.AppendDrawItems(items);
        }
        for (const MineableRock& rock : m_rocks) {
            rock.AppendDrawItems(items);
        }
    }
    AppendGroundDrawItems(items);
    AppendSmokeDrawItems(items);

    // Shadows follow whatever we're looking at.
    scene.lighting.shadowCenter = m_mode == CameraMode::Fly ? m_flyCamera.Position() + m_flyCamera.Forward() * 40.0f : m_player.position;

    // Under a roof the sky's light fades, so the candles carry the room.
    const glm::vec3 eye = m_mode == CameraMode::Fly ? m_flyCamera.Position() : m_player.position;
    bool inside = false;
    for (const auto& room : scene.indoors) {
        const glm::vec2 d = glm::abs(glm::vec2(eye.x, eye.z) - room.center);
        inside = inside || (d.x < room.halfSize.x && d.y < room.halfSize.y);
    }
    m_indoors += ((inside ? 1.0f : 0.0f) - m_indoors) * 0.06f;
    SceneLighting lighting = scene.lighting;
    if (preview) {
        lighting.pointLights.insert(lighting.pointLights.begin(),
            PointLight{glm::mix(view.cameraPosition, PlayerDrawPosition(), 0.5f) + glm::vec3(0.7f, 1.9f, 0.0f),
                       {3.8f, 3.1f, 2.5f}, 4.5f});
    }
    if (m_land == Land::Mainland) { // the island keeps its own fixed sky, for the story told there
        lighting = daynight::Apply(lighting, TimeOfDay());
        // The Dreadwood keeps its own dusk whatever the hour: the sun weak and far off, a cold grey-blue fog closing
        // in, the colour drained out of everything.
        const float fromWood = glm::distance(glm::vec2(eye.x, eye.z), mainland::kDreadwood);
        // Castle Vesperrath has a dusk of its own: redder, and clear enough to see the towers by.
        const float fromCastle = glm::distance(glm::vec2(eye.x, eye.z), mainland::kVampireCastle);
        // And Greymarsh Hospital one drowned in thin, greenish mist.
        const float fromHospital = glm::distance(glm::vec2(eye.x, eye.z), mainland::kHospital);
        const bool castle = fromCastle < fromWood, hospital = fromHospital < std::min(fromCastle, fromWood);
        const float target = hospital                     ? 1.0f - glm::smoothstep(65.0f, 140.0f, fromHospital)
                             : castle                       ? 1.0f - glm::smoothstep(105.0f, 210.0f, fromCastle)
                             : m_options.shotPath.empty() ? 1.0f - glm::smoothstep(mainland::kDreadwoodRadius - 30.0f, mainland::kDreadwoodRadius + 50.0f, fromWood)
                                                          : (fromWood < mainland::kDreadwoodRadius ? 1.0f : 0.0f);
        m_gloom += (target - m_gloom) * (m_options.shotPath.empty() ? 0.02f : 1.0f);
        if (m_gloom > 0.001f) {
            const float g = m_gloom;
            lighting.sunColor = glm::mix(lighting.sunColor, glm::min(lighting.sunColor, glm::vec3(0.45f, 0.42f, 0.5f)), g);
            lighting.skyAmbient = glm::mix(lighting.skyAmbient, glm::min(lighting.skyAmbient, glm::vec3(0.12f, 0.13f, 0.18f)), g);
            lighting.groundAmbient = glm::mix(lighting.groundAmbient, glm::min(lighting.groundAmbient, glm::vec3(0.04f, 0.04f, 0.05f)), g);
            lighting.skyZenith = glm::mix(lighting.skyZenith, glm::min(lighting.skyZenith, glm::vec3(0.06f, 0.065f, 0.09f)), g);
            lighting.skyHorizon = glm::mix(lighting.skyHorizon, glm::min(lighting.skyHorizon, hospital ? glm::vec3(0.12f, 0.19f, 0.18f) : castle ? glm::vec3(0.27f, 0.12f, 0.13f) : glm::vec3(0.15f, 0.16f, 0.2f)), g);
            lighting.fogDensity = glm::mix(lighting.fogDensity, hospital ? 0.0085f : castle ? 0.0045f : 0.013f, g);
            lighting.grade.saturation = glm::mix(lighting.grade.saturation, castle ? 0.9f : 0.72f, g);
            lighting.grade.shadowTint = glm::mix(lighting.grade.shadowTint, glm::vec3(0.9f, 0.92f, 1.15f), g);
            lighting.exposure *= 1.0f + 0.25f * g;
        }
    }
    if (m_land == Land::Mainland) {
        // The weather over it all: cloud dims the sun and greys the sky, rain wets the ground, fog closes in, and a
        // storm's lightning lights everything for a moment.
        const weather::State& w = m_weather;
        const float c = w.cloud;
        const glm::vec3 grey(glm::dot(lighting.skyHorizon, glm::vec3(0.3f, 0.5f, 0.2f)));
        lighting.sunColor *= 1.0f - 0.8f * c - 0.15f * w.storm;
        const float dark = 1.0f - 0.3f * w.rain - 0.3f * w.storm; // rain clouds are heavy and dark
        lighting.skyAmbient *= (1.0f + 0.15f * c) * dark;
        lighting.skyZenith = glm::mix(lighting.skyZenith, grey * 0.8f, c) * dark;
        lighting.skyHorizon = glm::mix(lighting.skyHorizon, grey * 0.9f, c * 0.8f) * dark;
        lighting.fogDensity = glm::mix(lighting.fogDensity, std::max(lighting.fogDensity, 0.008f), w.rain * 0.6f);
        lighting.fogDensity = glm::mix(lighting.fogDensity, std::max(lighting.fogDensity, 0.015f), w.fog);
        lighting.skyHorizon = glm::mix(lighting.skyHorizon, glm::max(lighting.skyHorizon, glm::vec3(0.45f, 0.47f, 0.5f) * (0.25f + 0.75f * glm::smoothstep(-0.1f, 0.2f, lighting.sunDirection.y))), w.fog * 0.7f);
        lighting.grade.saturation *= 1.0f - 0.25f * c;
        lighting.grade.lightShafts *= 1.0f - c;
        lighting.wetness = w.rain;
        if (m_lightning > 0.0f) {
            const float f = m_lightning * m_lightning;
            lighting.skyAmbient += glm::vec3(1.4f, 1.5f, 1.8f) * f;
            lighting.skyZenith += glm::vec3(0.9f, 0.95f, 1.2f) * f;
            lighting.skyHorizon += glm::vec3(0.7f, 0.75f, 0.9f) * f;
        }
    }
    const float dim = 1.0f - 0.65f * m_indoors;
    lighting.skyAmbient *= dim;
    lighting.groundAmbient *= dim;
    view.grass = m_settings.grass;
    view.grassPush = m_player.position;
    m_renderer->Render(view, lighting, items, m_particles.Shown());
    // Waking in Miravelle: out of a white glare.
    if (m_wakeFade > 0.0f) {
        m_canvas->Begin(view.width, view.height);
        m_canvas->Rect({0.0f, 0.0f}, {static_cast<float>(view.width), static_cast<float>(view.height)}, {1.0f, 0.97f, 0.9f, std::pow(m_wakeFade, 0.6f)});
        m_canvas->End();
    }

    std::optional<glm::vec2> destination;
    if (m_destination) {
        destination = glm::vec2(m_destination->x, m_destination->z);
    }
    if (m_mode == CameraMode::Player) {
        // The map turns with the camera, unless the player wants north always up.
        m_minimap->upDirection = m_settings.rotateMinimap ? m_orbitCamera.FlatForward() : glm::vec2(0.0f, 1.0f);
    }
    if (m_inAccountScreens) {
        RenderCharacterFaces();
        m_accountScreen->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
    } else if (WorldPaused()) {
        DrawConnectionStatus(view.width, view.height);
    } else if (m_worldMap->IsOpen()) {
        m_worldMap->Draw(*m_canvas, view.width, view.height, m_playerYaw, destination, m_time);
    } else {
        const glm::vec2 screen(view.width, view.height);
        m_minimap->sizePixels = view.width < 860 ? 164 : 230;
        if (m_options.editHud) {
            m_options.editHud = false;
            EditHud();
        }
        m_hud.Arrange(m_editLayout ? *m_editLayout : m_settings.layout, screen, m_menuBar->Size(),
            float(m_minimap->sizePixels), m_hudFont ? m_chat->Size(*m_hudFont) : glm::vec2(440, 220), {320, 74});
        m_minimap->screenPosition = m_hud[ui::Widget::Map].min;
        m_minimap->Draw(view.width, view.height, {m_player.position.x, m_player.position.z}, m_playerYaw, destination, m_time);
        DrawWaypointHud(view.width);
        DrawRemoteLabels(view.width, view.height);
        DrawSpeechBubbles(view.width, view.height);
        DrawNpcLabels(view.width, view.height);
        DrawConnectionStatus(view.width, view.height);
        DrawQuestHud(view.width, view.height);
        DrawCreaturePlates(view.width, view.height);
        DrawFloaters(view.width, view.height);
        DrawUnitFrames(view.width, view.height);
        DrawExperienceBar(view.width, view.height);
        DrawActionBar(view.width, view.height);
        m_canvas->Begin(view.width, view.height);
        DrawClock(view.width);
        m_canvas->End();
        DrawMessages(view.width, view.height);
        if (CanOpenChat() && m_hudFont && (!m_dialogue->IsOpen() || m_chat->IsTyping())) {
            m_canvas->Begin(view.width, view.height);
            const auto chat = m_hud[ui::Widget::Chat];
            m_chat->Draw(*m_canvas, *m_hudFont, {chat.min.x, chat.max.y}, m_time);
            m_canvas->End();
        }
        m_menuBar->Find("quests")->active = m_journal->IsOpen();
        if (m_options.openLogoutMenu && m_time > 0.5f) {
            m_options.openLogoutMenu = false; // once the bar has been laid out
            if (glm::vec2 bMin, bMax; m_menuBar->ButtonRect("logout", bMin, bMax)) m_logoutMenu->Open(bMin, bMax);
        }
        if (MenuBar::Button* b = m_menuBar->Find("logout")) b->active = m_logoutMenu->IsOpen();
        m_menuBar->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time, m_hud[ui::Widget::Menu].min);
        m_logoutMenu->Draw(*m_canvas, view.width, view.height, CursorPixels());
        if (!m_editLayout) DrawSidePanels(view.width, view.height);
        m_lootWindow->Draw(*m_canvas, view.width, view.height, CursorPixels());
        DrawQuestLogHint(view.width, view.height);
        m_journal->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_character);
        m_menuBar->Find("settings")->active = m_settingsWindow->IsOpen();
        m_settingsWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_settings);
        RenderDialoguePortrait();
        m_dialogue->Draw(*m_canvas, view.width, view.height, CursorPixels(),
            m_dialogue->IsOpen() && m_talkingTo >= 0 ? m_dialoguePortrait.Texture() : 0u);
        m_reportWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
        m_staffWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
        if (m_editLayout) DrawHudEdit(view.width, view.height);
    }
    if (profile::Enabled()) {
        const char* screen = m_land == Land::Mainland ? "mainland" : m_land == Land::Burned ? "burned" : "island";
        if (m_inAccountScreens) screen = m_accountScreen->CurrentPage() == AccountScreen::Page::Characters ? "characters" : "menu";
        else if (WorldPaused()) screen = "connecting";
        if (m_minimap->waypoint && !m_route.empty() && m_routeReachesGoal) profile::Mark("waypoint_route");
        profile::Frame(screen, view.width, view.height);
    }
    SaveShotIfDue(view.width, view.height);
}

void MiravelleClient::SaveShotIfDue(int width, int height)
{
    RenderView view;
    view.width = width;
    view.height = height;
    // --shot: the finished frame, read straight back, then quit.
    if (!m_options.shotPath.empty() && m_time >= m_options.shotSeconds) {
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height) * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, view.width, view.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        stbi_flip_vertically_on_write(1);
        for (std::size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
        if (stbi_write_png(m_options.shotPath.c_str(), view.width, view.height, 4, pixels.data(), view.width * 4)) {
            MV_INFO("Screenshot saved to {}", m_options.shotPath);
        } else {
            MV_ERROR("Couldn't save a screenshot to {}", m_options.shotPath);
        }
        m_options.shotPath.clear();
        RequestQuit();
    }
}

} // namespace mv
