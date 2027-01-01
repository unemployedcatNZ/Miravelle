#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <string>

// Which land is being shown, and Velthymyr as it is once burned.
namespace mv {

MiravelleClient::Land MiravelleClient::WantedLand() const
{
    if (m_inAccountScreens) return Land::Island;
    if (game::OnMainland(m_character)) return Land::Mainland;
    return game::WorldBurned(m_character) ? Land::Burned : Land::Island;
}

void MiravelleClient::ActivateLand(Land land)
{
    if (land == m_land) return;
    profile::Span change("land_setup");
    if (!m_smokePuff) {
        const auto puff = [](const glm::vec3& color) {
            MeshBuilder ball;
            ball.AddSphere(glm::mat4(1.0f), 5, 8, glm::vec4(color, 1.0f));
            return ball.Build();
        };
        m_smokePuff.emplace(puff({0.06f, 0.05f, 0.05f}));
        m_steamPuff.emplace(puff({0.72f, 0.74f, 0.76f}));
    }
    const bool burned = land == Land::Burned;
    if (burned && !m_burnedScene) {
        const Uint64 start = SDL_GetTicks();
        m_burnedScene = std::make_unique<TutorialCastleScene>(BuildTutorialCastle(true));
        // Its trees come out in the same order as the living ones: each gets its burnt shape.
        for (std::size_t i = 0; i < m_trees.size() && i < m_burnedScene->trees.size(); ++i) m_trees[i].SetBurnedShape(m_burnedScene->trees[i].mesh);
        m_burnedScene->trees.clear();
        MV_INFO("Velthymyr burned, in {} ms", SDL_GetTicks() - start);
    }
    // Sent across the sea while playing: wake slowly, in the light.
    if (land == Land::Mainland && m_land != Land::None) {
        m_wakeFade = 1.0f;
        ShowBanner("You wake in", "Miravelle", "The mainland");
    }
    m_land = land;
    m_showingBurned = burned;
    m_particles.Clear(); // nothing drifts across from the land left behind
    for (ChoppableTree& tree : m_trees) tree.ShowBurned(burned);
    // The map shows the land you're on, as it is now; and routes are planned across it.
    const bool across = land == Land::Mainland;
    const glm::vec2 mapMin = across ? mainland::kMapCenter - glm::vec2(mainland::kMapHalfSize) : glm::vec2(-tutorial::kWorldHalfSize);
    const glm::vec2 mapMax = across ? mainland::kMapCenter + glm::vec2(mainland::kMapHalfSize) : glm::vec2(tutorial::kWorldHalfSize);
    std::vector<DrawItem> mapItems{{&Shown().mesh, glm::mat4(1.0f)}};
    if (!across) {
        for (const ChoppableTree& tree : m_trees) tree.AppendDrawItems(mapItems);
        for (const MineableRock& rock : m_rocks) rock.AppendDrawItems(mapItems);
    }
    m_minimap->Capture(*m_renderer, Shown().lighting, mapItems, mapMin, mapMax);
    m_minimap->landmarks = Shown().landmarks;
    m_worldMap->SetImage(m_minimap->MapTexture(), m_minimap->MapViewProjection(), mapMin, mapMax);
    m_renderer->SetGrassMap(m_minimap->MapTexture(), m_minimap->MapViewProjection()); // grass grows where the map is green
    m_worldMap->SetTerrain(&tutorial::TerrainHeight, tutorial::kSeaLevel); // its coast and hills, over the new area
    m_worldMap->SetLandmarks(Shown().landmarks);
    m_worldMap->SetTitle(Shown().mapTitle);
    if (m_worldMap->IsOpen()) m_worldMap->Open({m_player.position.x, m_player.position.z});
    m_route.clear();
    m_planning = false;
    profile::Span navigation("navigation_init");
    m_pathfinder.reset(); // release the old grid before allocating the next one
    m_pathfinder = std::make_unique<Pathfinder>(*m_scene->collision, m_motor, mapMin, mapMax);
    navigation.Finish();
    if (m_destination) PlanRoute(); // somewhere to go already (set before the land was ready)
}

void MiravelleClient::DrawBurnLoading(int width, int height)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.02f, 0.01f, 0.01f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const glm::vec2 size(static_cast<float>(width), static_cast<float>(height));
    m_canvas->Begin(width, height);
    // Embers glowing up from the bottom of the dark.
    m_canvas->Rect({0.0f, 0.0f}, size, {0.025f, 0.012f, 0.01f, 1.0f});
    for (int i = 0; i < 14; ++i) {
        const float k = static_cast<float>(i) / 14.0f;
        m_canvas->Rect({0.0f, size.y * (0.55f + 0.45f * k)}, size, {0.32f, 0.07f, 0.02f, 0.06f});
    }
    if (m_bannerTitleFont && m_hudFont) {
        const std::string title = "Velthymyr Burns";
        const std::string line = "Smoke hangs over the island. The woods are still burning.";
        const float tw = m_bannerTitleFont->Measure(title), lw = m_hudFont->Measure(line);
        const float y = size.y * 0.42f;
        m_canvas->TextHalo(*m_bannerTitleFont, {(size.x - tw) * 0.5f, y}, title, {0.93f, 0.55f, 0.3f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.6f}, 2.0f);
        m_canvas->Text(*m_hudFont, {(size.x - lw) * 0.5f, y + m_bannerTitleFont->LineHeight() + 12.0f}, line, {0.75f, 0.6f, 0.52f, 1.0f});
        const std::string wait = "Loading\xE2\x80\xA6";
        const float ww = m_hudFont->Measure(wait);
        m_canvas->Text(*m_hudFont, {(size.x - ww) * 0.5f, size.y * 0.8f}, wait, {0.6f, 0.45f, 0.38f, 1.0f});
    }
    m_canvas->End();
}

void MiravelleClient::AppendSmokeDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_smokePuff) return;
    // Columns of smoke: puffs rising, swelling and thinning, leaning away on the wind.
    constexpr int kPuffs = 9;
    for (std::size_t s = 0; s < Shown().smoke.size(); ++s) {
        const glm::vec3 base = Shown().smoke[s];
        for (int k = 0; k < kPuffs; ++k) {
            const float t = std::fmod(m_time * 0.045f + static_cast<float>(k) / kPuffs + static_cast<float>(s) * 0.37f, 1.0f);
            const glm::vec3 at = base + glm::vec3(t * t * 14.0f, 1.5f + t * 34.0f, t * t * 5.0f) +
                                 glm::vec3(std::sin(static_cast<float>(k) * 2.1f + m_time * 0.3f), 0.0f, std::cos(static_cast<float>(k) * 1.7f)) * 1.2f;
            DrawItem puff{&*m_smokePuff, glm::scale(glm::translate(glm::mat4(1.0f), at), glm::vec3(2.5f + t * 9.0f))};
            puff.castsShadow = false;
            puff.alpha = 0.42f * (1.0f - t) * std::min(1.0f, t * 8.0f);
            items.push_back(puff);
        }
    }
    // Steam: a few pale puffs lifting off each hot spring nearby, soon gone.
    constexpr int kWisps = 4;
    constexpr float kSteamSeen = 160.0f;
    for (std::size_t s = 0; s < Shown().steam.size(); ++s) {
        const glm::vec3 base = Shown().steam[s];
        if (glm::distance(base, m_player.position) > kSteamSeen) continue;
        for (int k = 0; k < kWisps; ++k) {
            const float t = std::fmod(m_time * 0.09f + static_cast<float>(k) / kWisps + static_cast<float>(s) * 0.29f, 1.0f);
            const float turn = static_cast<float>(k) * 1.9f + static_cast<float>(s);
            const glm::vec3 at = base + glm::vec3(std::cos(turn) * 2.5f + t * 2.0f, 0.3f + t * 6.0f, std::sin(turn) * 2.5f);
            DrawItem puff{&*m_steamPuff, glm::scale(glm::translate(glm::mat4(1.0f), at), glm::vec3(1.6f + t * 3.4f))};
            puff.castsShadow = false;
            puff.alpha = 0.1f * (1.0f - t) * std::min(1.0f, t * 6.0f);
            items.push_back(puff);
        }
    }
}

} // namespace mv
