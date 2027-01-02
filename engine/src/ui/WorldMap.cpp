#include "miravelle/engine/ClientProfile.h"
#include "miravelle/engine/ui/WorldMap.h"

#include "MapSymbols.h"
#include "WorldMapShader.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>

#include <algorithm>
#include <cmath>

// The world map: what it shows, and moving and zooming it.
namespace mv {

WorldMap::WorldMap(std::string assetsDirectory)
    : m_assets(std::move(assetsDirectory))
{
    m_shader = std::make_unique<Shader>(kVS, std::string(kFSHead) + kMapSymbolsGlsl + kFSMain, "world map");
    glCreateVertexArrays(1, &m_vao);
}

WorldMap::~WorldMap()
{
    for (auto& terrain : m_terrains) {
        if (terrain.job.valid()) terrain.job.wait();
        if (terrain.texture) glDeleteTextures(1, &terrain.texture);
    }
    glDeleteVertexArrays(1, &m_vao);
}

void WorldMap::SetImage(unsigned texture, const glm::mat4& imageViewProjection, glm::vec2 worldMin, glm::vec2 worldMax)
{
    m_terrain = nullptr;
    m_image = texture;
    m_imageViewProj = imageViewProjection;
    m_worldMin = worldMin;
    m_worldMax = worldMax;
}

void WorldMap::SetTerrain(HeightFunction height, float seaLevel)
{
    m_seaLevel = seaLevel;
    const int size = m_heightSize;
    const glm::vec2 lo = m_worldMin, hi = m_worldMax;
    for (auto& terrain : m_terrains) {
        if (terrain.lo == lo && terrain.hi == hi && terrain.height == height) {
            m_terrain = &terrain;
            return;
        }
    }
    m_terrain = &m_terrains.emplace_back(Terrain{lo, hi, height, {}});
    m_terrain->job = std::async(std::launch::async, [height, size, lo, hi]() {
        profile::Span sample("map_heights");
        std::vector<float> samples(static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
        for (int z = 0; z < size; ++z) {
            for (int x = 0; x < size; ++x) {
                const glm::vec2 t = (glm::vec2(static_cast<float>(x), static_cast<float>(z)) + 0.5f) / static_cast<float>(size);
                const glm::vec2 p = glm::mix(lo, hi, t);
                samples[static_cast<std::size_t>(z) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)] = height(p.x, p.y);
            }
        }
        return samples;
    });
}

void WorldMap::UpdateTerrainTexture()
{
    // Only the selected area can upload. Other jobs may finish in the background.
    if (!m_terrain || !m_terrain->job.valid() || m_terrain->job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }
    profile::Span upload("map_upload");
    const std::vector<float> samples = m_terrain->job.get();
    unsigned& texture = m_terrain->texture;
    const int levels = 1 + static_cast<int>(std::floor(std::log2(static_cast<float>(m_heightSize))));
    glCreateTextures(GL_TEXTURE_2D, 1, &texture);
    glTextureStorage2D(texture, levels, GL_R32F, m_heightSize, m_heightSize);
    glTextureSubImage2D(texture, 0, 0, 0, m_heightSize, m_heightSize, GL_RED, GL_FLOAT, samples.data());
    glGenerateTextureMipmap(texture);
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    MV_INFO("World map terrain ready ({}x{} heights)", m_heightSize, m_heightSize);
}

void WorldMap::SetLandmarks(std::vector<MapLandmark> landmarks)
{
    m_landmarks = std::move(landmarks);
    m_landmarkNames.clear();
    for (const MapLandmark& l : m_landmarks) {
        m_landmarkNames.push_back(l.name);
    }
    RefreshResults();
}

void WorldMap::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_fonts.title = Font::Load(dir + "Almendra.ttf", std::round(36.0f * scale));
    m_fonts.heading = Font::Load(dir + "AlegreyaSansBold.ttf", std::round(16.5f * scale));
    m_fonts.major = Font::Load(dir + "Almendra.ttf", std::round(24.0f * scale));
    m_fonts.label = Font::Load(dir + "AlegreyaSansMedium.ttf", std::round(19.0f * scale));
    m_fonts.ui = Font::Load(dir + "AlegreyaSansMedium.ttf", std::round(18.0f * scale));
    m_fonts.small = Font::Load(dir + "AlegreyaSans.ttf", std::round(15.5f * scale));
    m_fontScale = scale;
}

void WorldMap::Open(glm::vec2 playerXZ)
{
    m_open = true;
    m_player = playerXZ;
    m_center = m_targetCenter = playerXZ;
    m_needsInitialView = true; // zoom is set on the first draw, once the layout is known
    m_dragging = false;
    m_highlight = -1;
    FocusSearch(false);
}

void WorldMap::Close()
{
    m_open = false;
    m_dragging = false;
    FocusSearch(false);
}

WorldMap::Layout WorldMap::ComputeLayout(int screenWidth, int screenHeight) const
{
    Layout l;
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    l.scale = s;
    const float margin = 22.0f * s;
    l.panel = {{margin, margin}, {w - margin, h - margin}};
    const float frame = 9.0f * s;
    l.map = {l.panel.min + frame, l.panel.max - frame};

    const glm::vec2 pad(18.0f * s, 16.0f * s);
    const float searchWidth = std::min(330.0f * s, l.map.Size().x * 0.4f);
    l.search = {l.map.min + pad, l.map.min + pad + glm::vec2(searchWidth, 40.0f * s)};
    l.searchClear = {{l.search.max.x - 34.0f * s, l.search.min.y + 4.0f * s}, {l.search.max.x - 4.0f * s, l.search.max.y - 4.0f * s}};
    l.rowHeight = 38.0f * s;
    l.results = {{l.search.min.x, l.search.max.y + 6.0f * s}, {l.search.max.x, l.search.max.y + 6.0f * s}};

    const float b = 40.0f * s, gap = 8.0f * s;
    const glm::vec2 topRight(l.map.max.x - pad.x, l.map.min.y + pad.y);
    l.close = {{topRight.x - b, topRight.y}, {topRight.x, topRight.y + b}};
    l.zoomIn = {{topRight.x - b, l.close.max.y + gap * 2.0f}, {topRight.x, l.close.max.y + gap * 2.0f + b}};
    l.zoomOut = {{topRight.x - b, l.zoomIn.max.y + gap}, {topRight.x, l.zoomIn.max.y + gap + b}};
    l.recenter = {{topRight.x - b, l.zoomOut.max.y + gap}, {topRight.x, l.zoomOut.max.y + gap + b}};

    const float legendWidth = 190.0f * s;
    l.legend = {{l.map.min.x + pad.x, l.map.max.y - pad.y - (34.0f + 14.0f * 25.0f + 8.0f) * s}, {l.map.min.x + pad.x + legendWidth, l.map.max.y - pad.y}};
    return l;
}

glm::vec2 WorldMap::WorldToScreen(glm::vec2 world) const
{
    return m_layout.map.Center() - (world - m_center) * m_zoom;
}

glm::vec2 WorldMap::ScreenToWorld(glm::vec2 screen) const
{
    return m_center - (screen - m_layout.map.Center()) / m_zoom;
}

float WorldMap::MinZoom() const
{
    const glm::vec2 size = m_worldMax - m_worldMin;
    const glm::vec2 view = m_layout.map.Size();
    return std::max(view.x / size.x, view.y / size.y) * 0.6f; // zoomed out: the whole area with room around it
}

float WorldMap::MaxZoom() const { return 9.0f * m_layout.scale; }

void WorldMap::ClampTarget()
{
    m_targetZoom = std::clamp(m_targetZoom, MinZoom(), MaxZoom());
    // Keep the view over the area: no panning off into blank paper. When the whole area fits,
    // it stays centred on that axis.
    const glm::vec2 halfView = m_layout.map.Size() * 0.5f / m_targetZoom;
    const glm::vec2 mid = (m_worldMin + m_worldMax) * 0.5f;
    for (int axis = 0; axis < 2; ++axis) {
        const float lo = m_worldMin[axis] + halfView[axis];
        const float hi = m_worldMax[axis] - halfView[axis];
        m_targetCenter[axis] = lo < hi ? std::clamp(m_targetCenter[axis], lo, hi) : mid[axis];
    }
}

void WorldMap::ZoomAt(glm::vec2 screen, float factor)
{
    // Keep the point under the cursor still, judged against where the view is heading.
    const glm::vec2 mid = m_layout.map.Center();
    const glm::vec2 world = m_targetCenter - (screen - mid) / m_targetZoom;
    m_targetZoom = std::clamp(m_targetZoom * factor, MinZoom(), MaxZoom());
    m_targetCenter = world + (screen - mid) / m_targetZoom;
    ClampTarget();
}

void WorldMap::Update(float deltaSeconds, glm::vec2 playerXZ)
{
    m_player = playerXZ;
    UpdateTerrainTexture();
    if (!m_open) {
        return;
    }
    m_caretTime += deltaSeconds;
    m_highlightTime += deltaSeconds;

    // Arrow keys and WASD pan the map (while not typing).
    if (!m_searchFocused) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        glm::vec2 pan(0.0f); // screen direction
        if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) pan.x -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) pan.x += 1.0f;
        if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) pan.y -= 1.0f;
        if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) pan.y += 1.0f;
        if (pan != glm::vec2(0.0f)) {
            // Moving the view right means looking further east (world -X): screen and world are flipped.
            m_targetCenter -= glm::normalize(pan) * (700.0f * m_layout.scale / m_targetZoom) * deltaSeconds;
            ClampTarget();
        }
    }

    // Glide toward the target view; zoom eases in log space so it feels even at every scale.
    const float t = 1.0f - std::exp(-deltaSeconds * 14.0f);
    m_center += (m_targetCenter - m_center) * t;
    m_zoom = std::exp(std::log(m_zoom) + (std::log(m_targetZoom) - std::log(m_zoom)) * t);
}

} // namespace mv
