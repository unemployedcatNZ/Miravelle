#pragma once

#include "miravelle/engine/render/Shader.h"
#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/shared/text/TextField.h"

#include <glm/glm.hpp>

#include <deque>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

union SDL_Event;

namespace mv {

// The full-screen parchment map (opened with M).
//
// Draws the area's top-down image as an inked parchment chart with coastlines, contour lines
// and hill shading, plus landmarks with labels, the player, their destination and their waypoint.
// The view can be dragged and zoomed and landmarks can be searched for by name. Right-clicking
// (or a search result's Waypoint button) marks a waypoint, which the minimap then points toward.
class WorldMap {
public:
    using HeightFunction = float (*)(float x, float z);

    // `assetsDirectory` holds fonts/ (with a trailing slash). Text is skipped if fonts are missing.
    explicit WorldMap(std::string assetsDirectory);
    ~WorldMap();

    WorldMap(const WorldMap&) = delete;
    WorldMap& operator=(const WorldMap&) = delete;

    // The top-down image (from Minimap) and the world area it covers.
    void SetImage(unsigned texture, const glm::mat4& imageViewProjection, glm::vec2 worldMin, glm::vec2 worldMax);
    // Samples terrain heights on a background thread for coastlines, contours and hill shading.
    // Cached by bounds and function. The sampler must be immutable and thread-safe.
    void SetTerrain(HeightFunction height, float seaLevel);
    void SetLandmarks(std::vector<MapLandmark> landmarks);
    // Quest givers ("!") and hand-ins ("?"), as on the minimap.
    void SetQuestMarkers(std::vector<MapQuestMarker> markers) { m_questMarkers = std::move(markers); }
    // Where the quests under way are to be done, shaded on the map.
    void SetQuestAreas(std::vector<MapQuestArea> areas) { m_questAreas = std::move(areas); }
    void SetTitle(std::string title) { m_title = std::move(title); }

    void Open(glm::vec2 playerXZ);
    void Close();
    bool IsOpen() const { return m_open; }

    // Gives the map an input event while it is open. Returns true if the map used it, in which
    // case the game should ignore it.
    bool HandleEvent(const SDL_Event& event, float pixelScale);
    // True while the search box is being typed in (the game should turn on text input).
    bool WantsTextInput() const { return m_open && m_searchFocused; }
    const std::optional<Waypoint>& GetWaypoint() const { return m_waypoint; }
    void SetWaypoint(Waypoint waypoint) { m_waypoint = std::move(waypoint); }
    void ClearWaypoint() { m_waypoint.reset(); }

    void Update(float deltaSeconds, glm::vec2 playerXZ);
    void Draw(Canvas& canvas, int screenWidth, int screenHeight, float playerYaw, std::optional<glm::vec2> destination, float time);

private:
    struct Box {
        glm::vec2 min{0.0f}, max{0.0f};
        bool Contains(glm::vec2 p) const { return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y; }
        glm::vec2 Center() const { return (min + max) * 0.5f; }
        glm::vec2 Size() const { return max - min; }
    };
    enum class Button { None, Close, ZoomIn, ZoomOut, Recenter, ClearSearch };
    struct Layout {
        float scale = 1.0f;
        Box panel, map, search, searchClear, results, close, zoomIn, zoomOut, recenter, legend;
        float rowHeight = 0.0f;
    };
    struct Fonts {
        std::unique_ptr<Font> title, heading, major, label, ui, small;
    };
    struct Icon {
        glm::vec2 position; // screen pixels, top-left origin
        int symbol;
        float radius;
        bool hovered;
    };

    Layout ComputeLayout(int screenWidth, int screenHeight) const;
    void LoadFonts(float scale);
    void UpdateTerrainTexture();

    glm::vec2 WorldToScreen(glm::vec2 world) const;
    glm::vec2 ScreenToWorld(glm::vec2 screen) const;
    float MinZoom() const;
    float MaxZoom() const;
    void ZoomAt(glm::vec2 screen, float factor);
    void ClampTarget();

    Button ButtonAt(glm::vec2 p) const;
    int ResultAt(glm::vec2 p, bool* onWaypointButton) const;
    int LandmarkAt(glm::vec2 p) const;
    void RefreshResults();
    void ChooseResult(int resultIndex, bool toggleWaypoint);
    void PlaceWaypointAt(glm::vec2 screen);
    bool IsWaypoint(const MapLandmark& landmark) const;
    void FocusSearch(bool focus);
    bool HandleSearchKey(const SDL_Event& event);

    void DrawParchment(int screenWidth, int screenHeight, float playerYaw, std::optional<glm::vec2> destination, float time);
    void DrawIcons(int screenWidth, int screenHeight, const std::vector<Icon>& icons, float time);
    void DrawOverlay(Canvas& canvas, std::vector<Icon>& uiIcons);

    std::string m_assets;
    Fonts m_fonts;
    float m_fontScale = 0.0f;
    std::unique_ptr<Shader> m_shader;
    unsigned m_vao = 0;

    unsigned m_image = 0;
    glm::mat4 m_imageViewProj{1.0f};
    glm::vec2 m_worldMin{-100.0f}, m_worldMax{100.0f};

    struct Terrain {
        glm::vec2 lo, hi;
        HeightFunction height;
        std::future<std::vector<float>> job;
        unsigned texture = 0;
    };
    std::deque<Terrain> m_terrains; // stable addresses, one per distinct terrain (island and mainland)
    Terrain* m_terrain = nullptr;
    int m_heightSize = 640;
    float m_seaLevel = 0.0f;

    std::vector<MapLandmark> m_landmarks;
    std::vector<MapQuestMarker> m_questMarkers;
    std::vector<MapQuestArea> m_questAreas;
    std::vector<std::string> m_landmarkNames;
    std::string m_title;

    bool m_open = false;
    bool m_needsInitialView = false;
    glm::vec2 m_player{0.0f};
    glm::vec2 m_center{0.0f}, m_targetCenter{0.0f};
    float m_zoom = 2.0f, m_targetZoom = 2.0f; // screen pixels per metre
    Layout m_layout;
    int m_screenWidth = 1, m_screenHeight = 1;

    glm::vec2 m_mouse{-1.0f};
    bool m_dragging = false;
    bool m_dragMoved = false;
    glm::vec2 m_dragStart{0.0f};

    TextField m_search{40};
    bool m_searchFocused = false;
    bool m_showResults = false;
    std::vector<int> m_results; // landmark indices
    int m_selectedResult = 0;
    float m_caretTime = 0.0f;

    int m_highlight = -1; // landmark picked from search, pulsing
    float m_highlightTime = 0.0f;
    std::optional<Waypoint> m_waypoint;
    bool m_rightDown = false;
    glm::vec2 m_rightDownAt{0.0f};
    Box m_waypointBar, m_waypointBarClear; // placed while drawing, used for clicks
};

} // namespace mv
