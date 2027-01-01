#pragma once

#include <optional>

#include "miravelle/engine/render/Renderer.h"
#include "miravelle/engine/render/Shader.h"

#include <glm/glm.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// Landmark symbols shown on the minimap. Values match the shader.
enum class MapIcon : int {
    Castle = 0,
    Village = 1,
    Chapel = 2,
    Graveyard = 3,
    Well = 4,
    Camp = 5,
    Market = 6,
    Mine = 11, // 7 to 10 are the world map's own symbols
    Tower = 12,
    Guild = 13,
    Tavern = 14,
    Bank = 15,
};

// A place the player has marked to head for. Shown on the world map and the minimap.
struct Waypoint {
    glm::vec2 position; // world XZ
    std::string name;
};

struct MapLandmark {
    glm::vec2 position; // world XZ
    MapIcon icon;
    std::string name;
    bool major = false; // shown with a larger label on the world map
};

// Someone with a quest for the player ("!") or waiting for them to hand one in ("?").
struct MapQuestMarker {
    glm::vec2 position; // world XZ
    bool turnIn = false; // false: a quest to pick up, true: a quest to hand in
    bool ready = true;   // for a hand-in: false while the quest isn't finished yet (a grey "?")
};

// Where a quest objective is done: drawn as a shaded patch of ground, as on the world map.
struct MapQuestArea {
    glm::vec2 center; // world XZ
    float radius = 10.0f;
};

// A round minimap in the top-right corner of the screen.
//
// The whole area is photographed from above once (Capture); each frame the part around the
// player is drawn with a player arrow and an optional destination marker.
// The map turns with the camera (upDirection); landmark icons stay upright.
class Minimap {
public:
    explicit Minimap(int textureSize = 2048);
    ~Minimap();

    Minimap(const Minimap&) = delete;
    Minimap& operator=(const Minimap&) = delete;

    // Renders the map image. `lighting` is used as given, minus fog.
    void Capture(Renderer& renderer, SceneLighting lighting, const std::vector<DrawItem>& items, glm::vec2 worldMin, glm::vec2 worldMax);

    // facingYaw: radians, 0 = facing +Z. destination: world XZ of where the player is heading.
    void Draw(int screenWidth, int screenHeight, glm::vec2 playerXZ, float facingYaw, std::optional<glm::vec2> destination, float time);

    // If the screen pixel (top-left origin) is on the minimap, gives the world XZ under it.
    std::optional<glm::vec2> ScreenToWorld(glm::vec2 pixel, int screenWidth, int screenHeight, glm::vec2 playerXZ) const;

    std::optional<glm::vec2> screenPosition;
    int sizePixels = 230;
    int marginPixels = 18;
    float viewRadius = 85.0f; // metres from the centre to the edge
    // True when the pixel (top-left origin) is on the red north marker on the frame.
    bool HitsNorthMarker(glm::vec2 pixel, int screenWidth, int screenHeight) const;

    static constexpr int kMaxLandmarks = 32;
    std::vector<MapLandmark> landmarks;
    std::optional<Waypoint> waypoint;
    std::vector<MapQuestMarker> questMarkers;
    static constexpr int kMaxQuestMarkers = 8;
    std::vector<MapQuestArea> questAreas;
    static constexpr int kMaxQuestAreas = 8;

    // Where the minimap sits on screen (pixels, top-left origin), for drawing beside it.
    glm::vec2 ScreenMin(int screenWidth) const { if (screenPosition) return *screenPosition; return {static_cast<float>(screenWidth - marginPixels - sizePixels), static_cast<float>(marginPixels)}; }
    glm::vec2 ScreenMax(int screenWidth) const { return ScreenMin(screenWidth) + float(sizePixels); }

    glm::vec2 upDirection{0.0f, 1.0f}; // world XZ direction shown at the top of the map (camera forward)

    // The captured top-down image, shared with the world map.
    unsigned MapTexture() const { return m_texture; }
    const glm::mat4& MapViewProjection() const { return m_mapViewProj; }

private:
    // Bottom-left corner in GL window coordinates.
    glm::vec2 Origin(int screenWidth, int screenHeight) const;

    int m_textureSize;
    unsigned m_texture = 0;
    unsigned m_depth = 0;
    unsigned m_framebuffer = 0;
    unsigned m_vao = 0;
    glm::mat4 m_mapViewProj{1.0f};
    std::unique_ptr<Shader> m_shader;
};

} // namespace mv
