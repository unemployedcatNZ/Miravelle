#include "miravelle/engine/ui/WorldMap.h"

#include "MapSymbols.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/text/TextSearch.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

namespace {

constexpr int kSymbolSearch = 7;
constexpr int kSymbolPlayer = 8;
constexpr int kSymbolDestination = 9;
constexpr int kSymbolWaypoint = 10;
constexpr int kMaxIcons = 48;
constexpr int kMaxResults = 7;

// Ink and paper.
constexpr glm::vec4 kInk{0.24f, 0.15f, 0.08f, 1.0f};
constexpr glm::vec4 kInkFaded{0.24f, 0.15f, 0.08f, 0.55f};
constexpr glm::vec4 kRedInk{0.55f, 0.13f, 0.08f, 1.0f};
constexpr glm::vec4 kPaperLight{0.97f, 0.92f, 0.8f, 1.0f};
// The controls over the map: light frosted chips in the interface's minimal style.
constexpr glm::vec4 kChip{0.975f, 0.97f, 0.96f, 0.94f};
constexpr glm::vec4 kChipHover{0.92f, 0.91f, 0.89f, 0.97f};
constexpr glm::vec4 kChipText{0.11f, 0.12f, 0.15f, 1.0f};
constexpr glm::vec4 kChipDim{0.11f, 0.12f, 0.15f, 0.55f};
constexpr glm::vec4 kChipBorder{0.0f, 0.0f, 0.0f, 0.1f};
constexpr glm::vec4 kChipShadow{0.1f, 0.06f, 0.02f, 0.18f};
constexpr glm::vec4 kAccentGold{0.78f, 0.58f, 0.2f, 1.0f};
constexpr glm::vec4 kFrame{0.06f, 0.068f, 0.09f, 0.97f};
constexpr glm::vec4 kFrameBorder{1.0f, 1.0f, 1.0f, 0.08f};

constexpr const char* kVS = R"(#version 460 core
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

constexpr const char* kFSHead = R"(#version 460 core
out vec4 oColor;

uniform vec2 uScreen;
uniform int uIconsOnly;     // 1: draw only the icon list (for interface icons)
uniform vec4 uMapRect;      // min x, min y, max x, max y (pixels, top-left origin)
uniform vec2 uCenter;       // world XZ at the middle of the map
uniform float uZoom;        // pixels per metre
uniform float uScale;       // interface scale
uniform float uTime;
uniform mat4 uImageViewProj;
uniform sampler2D uImage;
uniform sampler2D uHeight;
uniform int uHasHeight;
uniform vec4 uHeightRect;   // world min x, min z, max x, max z
uniform float uSeaLevel;
uniform vec4 uPlayer;       // screen x, y, facing direction on screen
uniform vec3 uDestination;  // screen x, y, 1 when there is one
uniform vec3 uWaypoint;     // screen x, y, 1 when there is one
uniform vec4 uHighlight;    // screen x, y, radius, strength
uniform vec2 uCompass;      // screen position of the compass rose
uniform int uAreaCount;
uniform vec3 uAreas[8];     // quest objective areas: world XZ and radius
uniform int uIconCount;
uniform vec4 uIcons[48];    // screen x, y, symbol, radius (negative radius = hovered)
)";

constexpr const char* kFSMain = R"(
float Hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float Noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1, 0)), u.x), mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), u.x), u.y);
}

float Fbm(vec2 p)
{
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * Noise(p);
        p = p * 2.03 + 17.1;
        a *= 0.5;
    }
    return v;
}

// Anti-aliased line through value v at every `spacing`, about `width` pixels wide.
// dv is fwidth(v), taken by the caller outside any branch.
float Lines(float v, float spacing, float width, float dv)
{
    float f = v / spacing;
    float d = abs(fract(f - 0.5) - 0.5) / max(dv / spacing, 1e-5);
    return 1.0 - smoothstep(width * 0.5, width * 0.5 + 1.0, d);
}

vec3 DrawIcon(vec3 col, vec2 px, vec4 icon)
{
    bool hovered = icon.w < 0.0;
    float radius = abs(icon.w) * (hovered ? 1.15 : 1.0);
    int type = int(icon.z + 0.5);
    vec2 u = (px - icon.xy) / radius;
    u.y = -u.y; // symbols are drawn y-up
    float pixel = 1.0 / radius;
    float r = length(u);
    if (r > 1.6) return col;

    vec3 symbolColor;
    float sd = Symbol(type, u * 1.25, symbolColor);
    bool bare = type >= 7 && type <= 10; // interface symbols (7 to 10) have no badge; places do

    if (!bare) {
        col = mix(col, vec3(0.25, 0.15, 0.07), (1.0 - smoothstep(0.85, 1.35, r)) * 0.35); // shadow
        col = mix(col, vec3(0.96, 0.9, 0.76), 1.0 - smoothstep(1.0 - pixel, 1.0, r));
        col = mix(col, vec3(0.24, 0.15, 0.08), 1.0 - smoothstep(pixel, 2.0 * pixel, abs(r - 0.94) - 0.04));
        if (hovered) {
            col = mix(col, vec3(0.62, 0.47, 0.24), 1.0 - smoothstep(pixel, 2.0 * pixel, abs(r - 1.12) - 0.06));
        }
        // Inked symbols: the castle in red, everything else in brown.
        symbolColor = type == 0 ? vec3(0.55, 0.13, 0.08) : vec3(0.24, 0.15, 0.08);
    }
    col = mix(col, symbolColor, 1.0 - smoothstep(0.0, 1.25 * pixel, sd));
    return col;
}

void main()
{
    vec2 px = vec2(gl_FragCoord.x, uScreen.y - gl_FragCoord.y);

    if (uIconsOnly == 1) {
        vec3 col = vec3(0.0);
        float alpha = 0.0;
        for (int i = 0; i < uIconCount; ++i) {
            float radius = abs(uIcons[i].w);
            vec2 u = (px - uIcons[i].xy) / radius;
            u.y = -u.y;
            vec3 symbolColor;
            float sd = Symbol(int(uIcons[i].z + 0.5), u * 1.25, symbolColor);
            float a = 1.0 - smoothstep(0.0, 1.25 / radius, sd);
            int t = int(uIcons[i].z + 0.5);
            if (t < 7 || t > 10) symbolColor = int(uIcons[i].z + 0.5) == 0 ? vec3(0.55, 0.13, 0.08) : vec3(0.24, 0.15, 0.08);
            col = mix(col, symbolColor, a);
            alpha = max(alpha, a);
        }
        if (alpha <= 0.0) discard;
        oColor = vec4(col, alpha);
        return;
    }

    if (px.x < uMapRect.x || px.y < uMapRect.y || px.x > uMapRect.z || px.y > uMapRect.w) discard;
    vec2 mid = (uMapRect.xy + uMapRect.zw) * 0.5;
    // North is up and east is to the right (world -X), matching the minimap.
    vec2 world = uCenter - (px - mid) / uZoom;

    // Paper: a warm base with large stains and fine grain.
    vec3 paper = vec3(0.9, 0.81, 0.63);
    paper = mix(paper, vec3(0.8, 0.68, 0.48), smoothstep(0.45, 0.85, Fbm(world * 0.012)) * 0.6);
    paper *= 0.96 + 0.06 * Noise(px * 0.6) + 0.03 * Noise(px * 0.08);
    vec3 col = paper;

    // The surveyed image, turned into sepia ink washes.
    vec4 clip = uImageViewProj * vec4(world.x, 0.0, world.y, 1.0);
    vec2 uv = clip.xy * 0.5 + 0.5;
    bool inside = all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)));
    float height = uSeaLevel + 10.0;
    bool water = false;
    if (uHasHeight == 1) {
        vec2 huv = (world - uHeightRect.xy) / (uHeightRect.zw - uHeightRect.xy);
        height = texture(uHeight, huv).r;
        water = height < uSeaLevel;
    }

    // Screen-space rates of change, taken here where every pixel runs the same code.
    float dHeight = fwidth(height);
    vec2 dWorld = fwidth(world);
    float wave = world.y + sin(world.x * 0.09) * 2.5 + Fbm(world * 0.03) * 6.0;
    float dWave = fwidth(wave);

    if (inside && !water) {
        vec3 img = texture(uImage, uv).rgb;
        float lum = clamp(dot(img, vec3(0.3, 0.55, 0.15)) * 2.2, 0.0, 1.0);
        vec3 ink = mix(vec3(0.36, 0.22, 0.11), vec3(1.0), lum);
        col = paper * mix(vec3(1.0), ink, 0.62);
        // Keep a hint of the original colour (forests, fields, roofs) under the ink.
        vec3 hue = img / max(dot(img, vec3(0.333)), 0.02);
        col = mix(col, col * clamp(hue, 0.6, 1.5), 0.22);
    }

    if (uHasHeight == 1) {
        vec2 huv = (world - uHeightRect.xy) / (uHeightRect.zw - uHeightRect.xy);
        if (water) {
            // Sea: a muted blue-green wash, darker near the shore, with engraved wave lines.
            float nearShore = smoothstep(uSeaLevel - 25.0, uSeaLevel, textureLod(uHeight, huv, 4.0).r);
            col = paper * mix(vec3(0.66, 0.75, 0.74), vec3(0.52, 0.63, 0.64), nearShore);
            float hatch = Lines(wave, 7.0, 1.0, dWave) * smoothstep(0.35, 0.6, Noise(world * vec2(0.05, 0.2)));
            col = mix(col, vec3(0.3, 0.38, 0.4), hatch * 0.35);
        } else {
            // Hill shading from the height slope (light from the north-west).
            float e = (uHeightRect.z - uHeightRect.x) / float(textureSize(uHeight, 0).x);
            float hx = texture(uHeight, huv + vec2(1.0 / float(textureSize(uHeight, 0).x), 0.0)).r - height;
            float hz = texture(uHeight, huv + vec2(0.0, 1.0 / float(textureSize(uHeight, 0).y))).r - height;
            vec3 n = normalize(vec3(-hx, e, -hz));
            float light = dot(n, normalize(vec3(-0.5, 0.75, 0.45)));
            col *= mix(0.78, 1.08, clamp(light, 0.0, 1.0));

            // Contour lines every 5 m, stronger every 25 m; faded where they would crowd together.
            float density = dHeight / 5.0;
            float fade = 1.0 - smoothstep(0.25, 0.6, density);
            col = mix(col, vec3(0.45, 0.3, 0.16), Lines(height, 5.0, 0.8, dHeight) * 0.22 * fade);
            col = mix(col, vec3(0.4, 0.25, 0.12), Lines(height, 25.0, 1.2, dHeight) * 0.38 * (1.0 - smoothstep(0.5, 1.5, density)));
        }
        // Coastline: a firm ink line where land meets the sea.
        col = mix(col, vec3(0.2, 0.13, 0.07), Lines(height - uSeaLevel, 100000.0, 1.8, dHeight) * 0.9);
    }

    // A faint survey grid every 100 m.
    col = mix(col, vec3(0.35, 0.22, 0.12), max(Lines(world.x, 100.0, 1.0, dWorld.x), Lines(world.y, 100.0, 1.0, dWorld.y)) * 0.1);

    // Quest areas: an amber wash, hatched like a surveyor's mark, with an inked, slightly ragged edge.
    float metre = 1.0 / uZoom; // one pixel, in metres
    for (int i = 0; i < uAreaCount; ++i) {
        vec2 d = world - uAreas[i].xy;
        float a = atan(d.y, d.x);
        float edge = uAreas[i].z * (1.0 + 0.07 * sin(a * 5.0 + uAreas[i].x) + 0.04 * sin(a * 3.0 - uAreas[i].y));
        float dist = length(d) - edge;
        float inside = 1.0 - smoothstep(-metre, metre, dist);
        float hatch = 1.0 - smoothstep(0.0, 1.2, abs(mod(px.x + px.y, 9.0 * uScale) - 4.5 * uScale) - 0.6 * uScale);
        col = mix(col, vec3(0.95, 0.62, 0.16), inside * (0.28 + 0.22 * hatch));
        col = mix(col, vec3(0.62, 0.3, 0.06), (1.0 - smoothstep(1.0 * uScale, 2.4 * uScale, abs(dist / metre))) * 0.9);
    }

    // Landmarks, the destination and the player.
    if (uHighlight.w > 0.0) {
        float d = length(px - uHighlight.xy);
        float ring = 1.0 - smoothstep(1.0, 2.5, abs(d - uHighlight.z) - 1.5 * uScale);
        col = mix(col, vec3(0.75, 0.16, 0.1), ring * uHighlight.w);
    }
    for (int i = 0; i < uIconCount; ++i) {
        col = DrawIcon(col, px, uIcons[i]);
    }
    if (uDestination.z > 0.5) {
        float d = length(px - uDestination.xy);
        float pulse = (9.0 + 2.0 * sin(uTime * 5.0)) * uScale;
        col = mix(col, vec3(0.12, 0.35, 0.8), 1.0 - smoothstep(3.0 * uScale, 3.0 * uScale + 1.0, d));
        col = mix(col, vec3(0.12, 0.35, 0.8), (1.0 - smoothstep(0.8 * uScale, 0.8 * uScale + 1.0, abs(d - pulse))) * 0.9);
    }
    if (uWaypoint.z > 0.5) {
        float size = 15.0 * uScale;
        vec2 u = (px - uWaypoint.xy) / size;
        u.y = -u.y;
        vec3 unused;
        float sd = Symbol(10, u, unused) * size;
        col = mix(col, vec3(0.96, 0.9, 0.76), (1.0 - smoothstep(0.0, 1.0, sd - 2.6 * uScale)) * 0.9);
        col = mix(col, vec3(0.2, 0.12, 0.06), 1.0 - smoothstep(0.0, 1.0, sd - 1.2 * uScale));
        col = mix(col, vec3(0.88, 0.62, 0.12), 1.0 - smoothstep(0.0, 1.0, sd));
    }
    {
        vec2 f = uPlayer.zw;
        vec2 s = vec2(-f.y, f.x);
        vec2 q = px - uPlayer.xy;
        vec2 local = vec2(dot(q, s), dot(q, f)) / (13.0 * uScale); // symbol space: +y along the facing
        vec3 unused;
        float sd = Symbol(8, local, unused) * 13.0 * uScale;
        col = mix(col, vec3(0.96, 0.9, 0.76), (1.0 - smoothstep(0.0, 1.0, sd - 2.2 * uScale)) * 0.95); // paper halo
        col = mix(col, vec3(0.2, 0.12, 0.06), 1.0 - smoothstep(0.0, 1.0, sd - 1.1 * uScale));
        col = mix(col, vec3(0.78, 0.17, 0.1), 1.0 - smoothstep(0.0, 1.0, sd));
    }

    // Compass rose.
    {
        vec2 q = (px - uCompass) / (46.0 * uScale);
        q.y = -q.y;
        float r = length(q);
        if (r < 1.25) {
            float a = atan(q.y, q.x);
            float sector = 3.14159265 / 4.0;
            float k = floor(a / sector + 0.5);
            float ang = k * sector;
            vec2 dir = vec2(cos(ang), sin(ang));
            bool cardinal = mod(k, 2.0) < 0.5;
            float len = cardinal ? 1.0 : 0.62;
            vec2 side = vec2(-dir.y, dir.x);
            float star = Triangle(q, dir * len, side * 0.13, -side * 0.13);
            float rim = abs(r - 0.42) - 0.025;
            col = mix(col, vec3(0.24, 0.15, 0.08), (1.0 - smoothstep(0.0, 0.03, rim)) * 0.8);
            bool north = cardinal && abs(ang - 1.5708) < 0.1;
            // Each point is split into a light and a dark half, as on an engraved rose.
            bool darkHalf = dot(q, side) > 0.0;
            vec3 pointColor = north ? vec3(0.62, 0.14, 0.08) : (darkHalf ? vec3(0.24, 0.15, 0.08) : vec3(0.93, 0.86, 0.7));
            float edge = 1.0 - smoothstep(0.0, 0.03, star);
            float outline = 1.0 - smoothstep(0.0, 0.03, abs(star) - 0.012);
            col = mix(col, pointColor, edge);
            col = mix(col, vec3(0.24, 0.15, 0.08), outline * 0.9);
        }
    }

    // Burnt, darkened edges.
    vec2 toEdge = min(px - uMapRect.xy, uMapRect.zw - px);
    float edge = min(toEdge.x, toEdge.y) + (Fbm(px * 0.03) - 0.5) * 30.0 * uScale;
    float burn = 1.0 - smoothstep(0.0, 70.0 * uScale, edge);
    col = mix(col, vec3(0.45, 0.29, 0.14), burn * 0.55);
    col = mix(col, vec3(0.22, 0.13, 0.06), (1.0 - smoothstep(0.0, 10.0 * uScale, edge)) * 0.7);

    oColor = vec4(col, 1.0);
}
)";

glm::vec4 WithAlpha(glm::vec4 c, float a) { return {c.r, c.g, c.b, c.a * a}; }

// A pleasant round length for the scale bar, about `targetMetres` long.
float NiceLength(float targetMetres)
{
    static constexpr float kSteps[] = {1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000};
    float best = kSteps[0];
    for (float s : kSteps) {
        if (s <= targetMetres) {
            best = s;
        }
    }
    return best;
}

} // namespace

WorldMap::WorldMap(std::string assetsDirectory)
    : m_assets(std::move(assetsDirectory))
{
    m_shader = std::make_unique<Shader>(kVS, std::string(kFSHead) + kMapSymbolsGlsl + kFSMain, "world map");
    glCreateVertexArrays(1, &m_vao);
}

WorldMap::~WorldMap()
{
    if (m_heightJob.valid()) {
        m_heightJob.wait(); // the job reads the height function; don't let it outlive us
    }
    glDeleteVertexArrays(1, &m_vao);
    if (m_heightTexture) {
        glDeleteTextures(1, &m_heightTexture);
    }
}

void WorldMap::SetImage(unsigned texture, const glm::mat4& imageViewProjection, glm::vec2 worldMin, glm::vec2 worldMax)
{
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
    m_heightJob = std::async(std::launch::async, [height = std::move(height), size, lo, hi]() {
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
    if (!m_heightJob.valid() || m_heightJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }
    const std::vector<float> samples = m_heightJob.get();
    if (m_heightTexture != 0) glDeleteTextures(1, &m_heightTexture); // an older area's
    const int levels = 1 + static_cast<int>(std::floor(std::log2(static_cast<float>(m_heightSize))));
    glCreateTextures(GL_TEXTURE_2D, 1, &m_heightTexture);
    glTextureStorage2D(m_heightTexture, levels, GL_R32F, m_heightSize, m_heightSize);
    glTextureSubImage2D(m_heightTexture, 0, 0, 0, m_heightSize, m_heightSize, GL_RED, GL_FLOAT, samples.data());
    glGenerateTextureMipmap(m_heightTexture);
    glTextureParameteri(m_heightTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(m_heightTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_heightTexture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(m_heightTexture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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
    m_fonts.title = Font::Load(dir + "Cinzel.ttf", std::round(30.0f * scale));
    m_fonts.heading = Font::Load(dir + "InterSemiBold.ttf", std::round(13.5f * scale));
    m_fonts.major = Font::Load(dir + "Cinzel.ttf", std::round(19.0f * scale));
    m_fonts.label = Font::Load(dir + "EBGaramond.ttf", std::round(18.0f * scale));
    m_fonts.ui = Font::Load(dir + "InterMedium.ttf", std::round(15.0f * scale));
    m_fonts.small = Font::Load(dir + "Inter.ttf", std::round(12.5f * scale));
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

WorldMap::Button WorldMap::ButtonAt(glm::vec2 p) const
{
    if (m_layout.close.Contains(p)) return Button::Close;
    if (m_layout.zoomIn.Contains(p)) return Button::ZoomIn;
    if (m_layout.zoomOut.Contains(p)) return Button::ZoomOut;
    if (m_layout.recenter.Contains(p)) return Button::Recenter;
    if (!m_search.Empty() && m_layout.searchClear.Contains(p)) return Button::ClearSearch;
    return Button::None;
}

int WorldMap::ResultAt(glm::vec2 p, bool* onWaypointButton) const
{
    if (!m_showResults || m_results.empty()) {
        return -1;
    }
    const int rows = std::min(static_cast<int>(m_results.size()), kMaxResults);
    const Box list{m_layout.results.min, {m_layout.results.max.x, m_layout.results.min.y + m_layout.rowHeight * static_cast<float>(rows)}};
    if (!list.Contains(p)) {
        return -1;
    }
    const int row = static_cast<int>((p.y - list.min.y) / m_layout.rowHeight);
    if (onWaypointButton) {
        *onWaypointButton = p.x > list.max.x - 92.0f * m_layout.scale;
    }
    return std::clamp(row, 0, rows - 1);
}

int WorldMap::LandmarkAt(glm::vec2 p) const
{
    int best = -1;
    float bestDistance = 1e30f;
    for (int i = 0; i < static_cast<int>(m_landmarks.size()); ++i) {
        const MapLandmark& l = m_landmarks[static_cast<std::size_t>(i)];
        const float radius = (l.major ? 17.0f : 13.0f) * m_layout.scale;
        const float d = glm::distance(WorldToScreen(l.position), p);
        if (d < radius && d < bestDistance) {
            best = i;
            bestDistance = d;
        }
    }
    return best;
}

void WorldMap::RefreshResults()
{
    m_results = SearchRank(m_search.Text(), m_landmarkNames);
    m_selectedResult = 0;
}

void WorldMap::FocusSearch(bool focus)
{
    m_searchFocused = focus;
    m_showResults = focus && !m_search.Empty();
    m_caretTime = 0.0f;
}

bool WorldMap::IsWaypoint(const MapLandmark& landmark) const
{
    return m_waypoint && m_waypoint->name == landmark.name && glm::distance(m_waypoint->position, landmark.position) < 0.5f;
}

void WorldMap::PlaceWaypointAt(glm::vec2 screen)
{
    // Right-clicking the current waypoint removes it.
    if (m_waypoint && glm::distance(WorldToScreen(m_waypoint->position) - glm::vec2(0.0f, 9.0f * m_layout.scale), screen) < 16.0f * m_layout.scale) {
        m_waypoint.reset();
        return;
    }
    // On a landmark, the waypoint takes its name; anywhere else it's just a marked spot.
    const int landmark = LandmarkAt(screen);
    if (landmark >= 0) {
        const MapLandmark& l = m_landmarks[static_cast<std::size_t>(landmark)];
        m_waypoint = Waypoint{l.position, l.name};
    } else {
        const glm::vec2 world = ScreenToWorld(screen);
        if (world.x >= m_worldMin.x && world.y >= m_worldMin.y && world.x <= m_worldMax.x && world.y <= m_worldMax.y) {
            m_waypoint = Waypoint{world, "Marked spot"};
        }
    }
}

void WorldMap::ChooseResult(int resultIndex, bool toggleWaypoint)
{
    if (resultIndex < 0 || resultIndex >= static_cast<int>(m_results.size())) {
        return;
    }
    const int index = m_results[static_cast<std::size_t>(resultIndex)];
    const MapLandmark& landmark = m_landmarks[static_cast<std::size_t>(index)];
    m_targetCenter = landmark.position;
    m_targetZoom = std::max(m_targetZoom, 3.0f * m_layout.scale);
    ClampTarget();
    m_highlight = index;
    m_highlightTime = 0.0f;
    if (toggleWaypoint) {
        if (IsWaypoint(landmark)) {
            m_waypoint.reset();
        } else {
            m_waypoint = Waypoint{landmark.position, landmark.name};
        }
    }
    m_searchFocused = false;
    m_showResults = false;
}

bool WorldMap::HandleSearchKey(const SDL_Event& event)
{
    const SDL_Keycode key = event.key.key;
    const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
    bool edited = false;
    switch (key) {
    case SDLK_ESCAPE:
        if (!m_search.Empty()) {
            m_search.Clear();
            edited = true;
        } else {
            FocusSearch(false);
        }
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (!m_results.empty() && m_showResults) {
            ChooseResult(m_selectedResult, (event.key.mod & SDL_KMOD_SHIFT) != 0);
        }
        break;
    case SDLK_DOWN:
        if (!m_results.empty()) {
            m_selectedResult = (m_selectedResult + 1) % std::min(static_cast<int>(m_results.size()), kMaxResults);
        }
        break;
    case SDLK_UP:
        if (!m_results.empty()) {
            const int rows = std::min(static_cast<int>(m_results.size()), kMaxResults);
            m_selectedResult = (m_selectedResult + rows - 1) % rows;
        }
        break;
    case SDLK_BACKSPACE: edited = ctrl ? m_search.BackspaceWord() : m_search.Backspace(); break;
    case SDLK_DELETE: edited = m_search.Delete(); break;
    case SDLK_LEFT: ctrl ? m_search.MoveWordLeft() : m_search.MoveLeft(); break;
    case SDLK_RIGHT: ctrl ? m_search.MoveWordRight() : m_search.MoveRight(); break;
    case SDLK_HOME: m_search.MoveHome(); break;
    case SDLK_END: m_search.MoveEnd(); break;
    case SDLK_V:
        if (ctrl) {
            if (char* clip = SDL_GetClipboardText()) {
                edited = m_search.Insert(clip);
                SDL_free(clip);
            }
        }
        break;
    default:
        break;
    }
    if (edited) {
        RefreshResults();
        m_showResults = !m_search.Empty();
    }
    m_caretTime = 0.0f;
    return true;
}

bool WorldMap::HandleEvent(const SDL_Event& event, float pixelScale)
{
    if (!m_open) {
        return false;
    }
    switch (event.type) {
    case SDL_EVENT_TEXT_INPUT:
        if (m_searchFocused && m_search.Insert(event.text.text)) {
            RefreshResults();
            m_showResults = true;
            m_caretTime = 0.0f;
        }
        return true;

    case SDL_EVENT_KEY_DOWN: {
        if (m_searchFocused) {
            return HandleSearchKey(event);
        }
        const SDL_Keycode key = event.key.key;
        const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
        if ((key == SDLK_M || key == SDLK_ESCAPE) && !event.key.repeat) {
            Close();
        } else if ((key == SDLK_F && ctrl) || key == SDLK_SLASH) {
            FocusSearch(true);
        } else if (key == SDLK_EQUALS || key == SDLK_PLUS || key == SDLK_KP_PLUS) {
            ZoomAt(m_layout.map.Center(), 1.4f);
        } else if (key == SDLK_MINUS || key == SDLK_KP_MINUS) {
            ZoomAt(m_layout.map.Center(), 1.0f / 1.4f);
        } else if (key == SDLK_C || key == SDLK_HOME) {
            m_targetCenter = m_player;
            ClampTarget();
        }
        return true;
    }
    case SDL_EVENT_KEY_UP:
        return true;

    case SDL_EVENT_MOUSE_MOTION: {
        const glm::vec2 p = glm::vec2(event.motion.x, event.motion.y) * pixelScale;
        if (m_dragging) {
            const glm::vec2 delta = p - m_mouse;
            if (glm::distance(p, m_dragStart) > 5.0f * m_layout.scale) {
                m_dragMoved = true;
            }
            if (m_dragMoved) {
                m_center += delta / m_zoom;
                m_targetCenter = m_center;
                ClampTarget();
                m_center = m_targetCenter;
            }
        }
        m_mouse = p;
        if (m_showResults) {
            if (const int row = ResultAt(p, nullptr); row >= 0) {
                m_selectedResult = row;
            }
        }
        return true;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        const glm::vec2 p = glm::vec2(event.wheel.mouse_x, event.wheel.mouse_y) * pixelScale;
        if (!(m_showResults && ResultAt(p, nullptr) >= 0)) {
            ZoomAt(m_layout.map.Contains(p) ? p : m_layout.map.Center(), std::pow(1.2f, event.wheel.y));
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const glm::vec2 p = glm::vec2(event.button.x, event.button.y) * pixelScale;
        m_mouse = p;
        if (event.button.button == SDL_BUTTON_RIGHT) {
            m_rightDown = m_layout.map.Contains(p) && ResultAt(p, nullptr) < 0 && ButtonAt(p) == Button::None && !m_layout.search.Contains(p) &&
                !m_layout.legend.Contains(p);
            m_rightDownAt = p;
            return true;
        }
        if (event.button.button != SDL_BUTTON_LEFT) {
            return true;
        }
        bool onWaypointButton = false;
        if (const int row = ResultAt(p, &onWaypointButton); row >= 0) {
            ChooseResult(row, onWaypointButton);
            return true;
        }
        if (m_waypoint && m_waypointBarClear.Contains(p)) {
            m_waypoint.reset();
            return true;
        }
        if (m_waypoint && m_waypointBar.Contains(p)) {
            m_targetCenter = m_waypoint->position; // show where it is
            ClampTarget();
            return true;
        }
        switch (ButtonAt(p)) {
        case Button::Close: Close(); return true;
        case Button::ZoomIn: ZoomAt(m_layout.map.Center(), 1.4f); return true;
        case Button::ZoomOut: ZoomAt(m_layout.map.Center(), 1.0f / 1.4f); return true;
        case Button::Recenter: m_targetCenter = m_player; ClampTarget(); return true;
        case Button::ClearSearch:
            m_search.Clear();
            RefreshResults();
            FocusSearch(true);
            return true;
        case Button::None: break;
        }
        if (m_layout.search.Contains(p)) {
            FocusSearch(true);
            m_showResults = !m_search.Empty();
            // Put the caret where the box was clicked.
            if (m_fonts.ui) {
                const float textX = m_layout.search.min.x + 40.0f * m_layout.scale;
                const std::size_t at = m_fonts.ui->OffsetAt(m_search.Text(), p.x - textX);
                m_search.MoveHome();
                while (m_search.Caret() < at) {
                    m_search.MoveRight();
                }
            }
            return true;
        }
        FocusSearch(false);
        if (m_layout.legend.Contains(p)) {
            return true;
        }
        if (m_layout.map.Contains(p)) {
            m_dragging = true;
            m_dragMoved = false;
            m_dragStart = p;
        } else if (!m_layout.panel.Contains(p)) {
            Close(); // clicked the dimmed game around the map
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const glm::vec2 p = glm::vec2(event.button.x, event.button.y) * pixelScale;
        if (event.button.button == SDL_BUTTON_RIGHT && m_rightDown) {
            m_rightDown = false;
            if (glm::distance(p, m_rightDownAt) < 6.0f * m_layout.scale) {
                PlaceWaypointAt(p);
            }
        }
        if (event.button.button == SDL_BUTTON_LEFT) {
            m_dragging = false; // left-click only pans the map
        }
        return true;
    }
    default:
        return false;
    }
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

void WorldMap::Draw(Canvas& canvas, int screenWidth, int screenHeight, float playerYaw, std::optional<glm::vec2> destination, float time)
{
    if (!m_open) {
        return;
    }
    const bool resized = screenWidth != m_screenWidth || screenHeight != m_screenHeight;
    m_screenWidth = screenWidth;
    m_screenHeight = screenHeight;
    m_layout = ComputeLayout(screenWidth, screenHeight);
    if (std::abs(m_layout.scale - m_fontScale) > 0.04f) {
        LoadFonts(m_layout.scale);
    }
    if (m_needsInitialView) {
        m_needsInitialView = false;
        m_zoom = m_targetZoom = 2.2f * m_layout.scale;
        m_targetCenter = m_player;
        ClampTarget();
        m_center = m_targetCenter;
        m_zoom = m_targetZoom;
    } else if (resized) {
        ClampTarget();
    }

    // Dim the game and draw the leather frame.
    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {static_cast<float>(screenWidth), static_cast<float>(screenHeight)}, {0.0f, 0.0f, 0.0f, 0.55f});
    canvas.Shadow(m_layout.panel.min + glm::vec2(0.0f, 6.0f), m_layout.panel.max + glm::vec2(0.0f, 6.0f), {0.0f, 0.0f, 0.0f, 0.45f},
        14.0f * m_layout.scale, 18.0f * m_layout.scale);
    canvas.Rect(m_layout.panel.min, m_layout.panel.max, kFrame, 14.0f * m_layout.scale, 1.0f * m_layout.scale, kFrameBorder);
    canvas.End();

    DrawParchment(screenWidth, screenHeight, playerYaw, destination, time);

    std::vector<Icon> uiIcons;
    canvas.Begin(screenWidth, screenHeight);
    DrawOverlay(canvas, uiIcons);
    canvas.End();
    DrawIcons(screenWidth, screenHeight, uiIcons, time);
}

void WorldMap::DrawParchment(int screenWidth, int screenHeight, float playerYaw, std::optional<glm::vec2> destination, float time)
{
    const float s = m_layout.scale;
    m_shader->Bind();
    m_shader->Set("uScreen", glm::vec2(static_cast<float>(screenWidth), static_cast<float>(screenHeight)));
    m_shader->Set("uIconsOnly", 0);
    m_shader->Set("uMapRect", glm::vec4(m_layout.map.min, m_layout.map.max));
    m_shader->Set("uCenter", m_center);
    m_shader->Set("uZoom", m_zoom);
    m_shader->Set("uScale", s);
    m_shader->Set("uTime", time);
    m_shader->Set("uImageViewProj", m_imageViewProj);
    m_shader->Set("uImage", 0);
    m_shader->Set("uHeight", 1);
    m_shader->Set("uHasHeight", m_heightTexture ? 1 : 0);
    m_shader->Set("uHeightRect", glm::vec4(m_worldMin, m_worldMax));
    m_shader->Set("uSeaLevel", m_seaLevel);

    // Player arrow: character yaw 0 faces +Z (north = screen up); +X is screen left.
    const glm::vec2 facingWorld(std::sin(playerYaw), std::cos(playerYaw));
    const glm::vec2 facingScreen(-facingWorld.x, -facingWorld.y);
    m_shader->Set("uPlayer", glm::vec4(WorldToScreen(m_player), facingScreen));
    m_shader->Set("uDestination", destination ? glm::vec3(WorldToScreen(*destination), 1.0f) : glm::vec3(0.0f));
    // The flag stands on its foot, so lift it to sit just above the spot.
    m_shader->Set("uWaypoint", m_waypoint ? glm::vec3(WorldToScreen(m_waypoint->position) - glm::vec2(0.0f, 9.0f * s), 1.0f) : glm::vec3(0.0f));

    if (m_highlight >= 0 && m_highlightTime < 4.0f) {
        const float fade = 1.0f - glm::smoothstep(2.5f, 4.0f, m_highlightTime);
        const float radius = (24.0f + 6.0f * std::sin(m_highlightTime * 6.0f)) * s;
        m_shader->Set("uHighlight", glm::vec4(WorldToScreen(m_landmarks[static_cast<std::size_t>(m_highlight)].position), radius, fade));
    } else {
        m_shader->Set("uHighlight", glm::vec4(0.0f));
    }
    m_shader->Set("uCompass", glm::vec2(m_layout.map.max.x - 78.0f * s, m_layout.map.max.y - 92.0f * s));
    int areaCount = 0;
    for (const MapQuestArea& area : m_questAreas) {
        if (areaCount >= Minimap::kMaxQuestAreas) break;
        m_shader->Set(std::format("uAreas[{}]", areaCount++), glm::vec3(area.center, area.radius));
    }
    m_shader->Set("uAreaCount", areaCount);

    const int hovered = (m_dragging && m_dragMoved) ? -1 : LandmarkAt(m_mouse);
    int count = 0;
    for (int i = 0; i < static_cast<int>(m_landmarks.size()) && count < kMaxIcons; ++i) {
        const MapLandmark& l = m_landmarks[static_cast<std::size_t>(i)];
        const glm::vec2 p = WorldToScreen(l.position);
        const float radius = (l.major ? 17.0f : 13.0f) * s;
        if (p.x < m_layout.map.min.x - radius || p.y < m_layout.map.min.y - radius || p.x > m_layout.map.max.x + radius ||
            p.y > m_layout.map.max.y + radius) {
            continue;
        }
        m_shader->Set(std::format("uIcons[{}]", count), glm::vec4(p, static_cast<float>(l.icon), i == hovered ? -radius : radius));
        ++count;
    }
    m_shader->Set("uIconCount", count);

    glBindTextureUnit(0, m_image);
    glBindTextureUnit(1, m_heightTexture);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenWidth, screenHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void WorldMap::DrawIcons(int screenWidth, int screenHeight, const std::vector<Icon>& icons, float time)
{
    if (icons.empty()) {
        return;
    }
    m_shader->Bind();
    m_shader->Set("uScreen", glm::vec2(static_cast<float>(screenWidth), static_cast<float>(screenHeight)));
    m_shader->Set("uIconsOnly", 1);
    m_shader->Set("uTime", time);
    const int count = std::min(static_cast<int>(icons.size()), kMaxIcons);
    for (int i = 0; i < count; ++i) {
        const Icon& icon = icons[static_cast<std::size_t>(i)];
        m_shader->Set(std::format("uIcons[{}]", i), glm::vec4(icon.position, static_cast<float>(icon.symbol), icon.radius));
    }
    m_shader->Set("uIconCount", count);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenWidth, screenHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void WorldMap::DrawOverlay(Canvas& canvas, std::vector<Icon>& uiIcons)
{
    const Layout& l = m_layout;
    const float s = l.scale;
    const Fonts& f = m_fonts;
    const bool haveFonts = f.title && f.heading && f.major && f.label && f.ui && f.small;
    const Button hoveredButton = m_dragging ? Button::None : ButtonAt(m_mouse);

    // Landmark labels: major places first; a label that would overlap one already placed is skipped.
    if (haveFonts) {
        canvas.PushClip(l.map.min, l.map.max);
        std::vector<Box> placed;
        const glm::vec4 halo = kPaperLight;
        for (int pass = 0; pass < 2; ++pass) {
            for (const MapLandmark& landmark : m_landmarks) {
                if (landmark.major != (pass == 0)) {
                    continue;
                }
                if (!landmark.major && m_zoom < 1.1f * s) {
                    continue; // too far out for small places
                }
                const Font& font = landmark.major ? *f.major : *f.label;
                const glm::vec2 p = WorldToScreen(landmark.position);
                const float radius = (landmark.major ? 17.0f : 13.0f) * s;
                const float width = font.Measure(landmark.name);
                const Box box{{p.x - width * 0.5f - 3.0f * s, p.y + radius + 2.0f * s},
                    {p.x + width * 0.5f + 3.0f * s, p.y + radius + 2.0f * s + font.LineHeight()}};
                const bool overlaps = std::any_of(placed.begin(), placed.end(),
                    [&](const Box& o) { return box.min.x < o.max.x && box.max.x > o.min.x && box.min.y < o.max.y && box.max.y > o.min.y; });
                if (overlaps || !Box{l.map.min - 200.0f, l.map.max + 200.0f}.Contains(p)) {
                    continue;
                }
                placed.push_back(box);
                canvas.TextHalo(font, {box.min.x + 3.0f * s, box.min.y}, landmark.name, landmark.major ? kRedInk : kInk, halo, 1.6f * s);
            }
        }
        // Quest markers over everything else on the paper: a gold "!" to pick one up, a gold "?" to hand one in,
        // a grey "?" where one will be handed in once it's done.
        for (const MapQuestMarker& q : m_questMarkers) {
            const glm::vec2 p = WorldToScreen(q.position) - glm::vec2(0.0f, 16.0f * s); // above the spot, clear of labels
            const float r = 13.0f * s;
            const glm::vec4 fill = q.turnIn && !q.ready ? glm::vec4(0.62f, 0.6f, 0.56f, 1.0f) : glm::vec4(0.98f, 0.78f, 0.2f, 1.0f);
            canvas.Shadow(p - r, p + r + glm::vec2(0.0f, 2.0f * s), {0.0f, 0.0f, 0.0f, 0.35f}, r, 4.0f * s);
            canvas.Rect(p - r, p + r, fill, r, 1.5f * s, {0.18f, 0.1f, 0.03f, 1.0f});
            const std::string mark = q.turnIn ? "?" : "!";
            const float mw = f.heading->Measure(mark);
            canvas.Text(*f.heading, {p.x - mw * 0.5f, p.y - f.heading->LineHeight() * 0.5f}, mark, {0.18f, 0.1f, 0.03f, 1.0f});
        }
        canvas.PopClip();
    }

    // Title cartouche.
    if (haveFonts && !m_title.empty()) {
        const float width = f.title->Measure(m_title) + 90.0f * s;
        const float height = 50.0f * s;
        const glm::vec2 mid(l.map.Center().x, l.map.min.y + 14.0f * s + height * 0.5f);
        // Keep clear of the search box on narrow windows.
        if (mid.x - width * 0.5f > l.search.max.x + 10.0f * s) {
            canvas.Rect(mid - glm::vec2(width, height) * 0.5f + 3.0f * s, mid + glm::vec2(width, height) * 0.5f + 3.0f * s, {0.2f, 0.12f, 0.05f, 0.25f},
                8.0f * s);
            canvas.Rect(mid - glm::vec2(width, height) * 0.5f, mid + glm::vec2(width, height) * 0.5f, kPaperLight, 8.0f * s, 2.0f * s, kInk);
            canvas.Rect(mid - glm::vec2(width, height) * 0.5f + 5.0f * s, mid + glm::vec2(width, height) * 0.5f - 5.0f * s, {0, 0, 0, 0}, 5.0f * s,
                1.0f * s, kInkFaded);
            const float tw = f.title->Measure(m_title);
            canvas.Text(*f.title, {mid.x - tw * 0.5f, mid.y - f.title->LineHeight() * 0.5f - 1.0f * s}, m_title, kInk);
        }
    }

    // Current waypoint: a bar under the title (click to show it on the map, x to remove it),
    // and a label beside the flag when it isn't on a named landmark (those are labelled already).
    m_waypointBar = {};
    m_waypointBarClear = {};
    if (m_waypoint && haveFonts) {
        const float distance = glm::distance(m_waypoint->position, m_player);
        const std::string text = std::format("{}  \xC2\xB7  {:.0f} m", m_waypoint->name, distance);
        const float height = 32.0f * s;
        const float width = 30.0f * s + f.ui->Measure(text) + 40.0f * s;
        const glm::vec2 min(l.map.Center().x - width * 0.5f, l.map.min.y + 14.0f * s + 50.0f * s + 8.0f * s);
        m_waypointBar = {min, min + glm::vec2(width, height)};
        m_waypointBarClear = {{m_waypointBar.max.x - 30.0f * s, min.y + 3.0f * s}, {m_waypointBar.max.x - 3.0f * s, m_waypointBar.max.y - 3.0f * s}};
        const bool barHovered = m_waypointBar.Contains(m_mouse) && !m_waypointBarClear.Contains(m_mouse);
        canvas.Rect(m_waypointBar.min + 2.0f * s, m_waypointBar.max + 2.0f * s, kChipShadow, 16.0f * s);
        canvas.Rect(m_waypointBar.min, m_waypointBar.max, barHovered ? kChipHover : kChip, 16.0f * s, 1.0f * s, kChipBorder);
        uiIcons.push_back({{min.x + 17.0f * s, m_waypointBar.Center().y}, kSymbolWaypoint, 10.0f * s, false});
        canvas.Text(*f.ui, {min.x + 30.0f * s, m_waypointBar.Center().y - f.ui->LineHeight() * 0.5f}, text, kChipText);
        if (m_waypointBarClear.Contains(m_mouse)) {
            canvas.Rect(m_waypointBarClear.min, m_waypointBarClear.max, kChipHover, 12.0f * s);
        }
        const float xw = f.ui->Measure("\xC3\x97");
        canvas.Text(*f.ui, {m_waypointBarClear.Center().x - xw * 0.5f, m_waypointBarClear.Center().y - f.ui->LineHeight() * 0.5f}, "\xC3\x97", kChipText);

        const bool onLandmark = std::any_of(m_landmarks.begin(), m_landmarks.end(), [&](const MapLandmark& lm) { return IsWaypoint(lm); });
        if (!onLandmark) {
            const glm::vec2 p = WorldToScreen(m_waypoint->position);
            canvas.PushClip(l.map.min, l.map.max);
            canvas.TextHalo(*f.label, {p.x + 12.0f * s, p.y - 18.0f * s - f.label->LineHeight() * 0.5f}, m_waypoint->name, kInk, kPaperLight, 1.6f * s);
            canvas.PopClip();
        }
    }

    // Search box.
    {
        const Box& b = l.search;
        canvas.Rect(b.min + 2.0f * s, b.max + 2.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(b.min, b.max, kChip, 9.0f * s, (m_searchFocused ? 1.5f : 1.0f) * s, m_searchFocused ? kAccentGold : kChipBorder);
        uiIcons.push_back({{b.min.x + 21.0f * s, b.Center().y}, kSymbolSearch, 11.0f * s, false});
        if (haveFonts) {
            const glm::vec2 textPos(b.min.x + 40.0f * s, b.Center().y - f.ui->LineHeight() * 0.5f);
            const float room = b.Size().x - 40.0f * s - 40.0f * s;
            canvas.PushClip(b.min, {b.max.x - 36.0f * s, b.max.y});
            if (m_search.Empty()) {
                canvas.Text(*f.ui, textPos, "Search places\xE2\x80\xA6", kChipDim);
            } else {
                // Scroll long text so the caret stays visible.
                const float caretX = f.ui->Measure(std::string_view(m_search.Text()).substr(0, m_search.Caret()));
                const float scroll = std::max(0.0f, caretX - room);
                canvas.Text(*f.ui, textPos - glm::vec2(scroll, 0.0f), m_search.Text(), kChipText);
                if (m_searchFocused && std::fmod(m_caretTime, 1.0f) < 0.55f) {
                    const float x = textPos.x + caretX - scroll;
                    canvas.Rect({x, b.min.y + 9.0f * s}, {x + 1.5f * s, b.max.y - 9.0f * s}, kChipText);
                }
            }
            if (m_searchFocused && m_search.Empty() && std::fmod(m_caretTime, 1.0f) < 0.55f) {
                canvas.Rect({textPos.x, b.min.y + 9.0f * s}, {textPos.x + 1.5f * s, b.max.y - 9.0f * s}, kChipText);
            }
            canvas.PopClip();
            if (!m_search.Empty()) {
                const Box& c = l.searchClear;
                if (hoveredButton == Button::ClearSearch) {
                    canvas.Rect(c.min, c.max, kChipHover, 5.0f * s);
                }
                const float w = f.ui->Measure("\xC3\x97");
                canvas.Text(*f.ui, {c.Center().x - w * 0.5f, c.Center().y - f.ui->LineHeight() * 0.5f}, "\xC3\x97", kChipText);
            } else if (!m_searchFocused) {
                const float w = f.small->Measure("Ctrl+F");
                canvas.Text(*f.small, {b.max.x - 12.0f * s - w, b.Center().y - f.small->LineHeight() * 0.5f}, "Ctrl+F", kChipDim);
            }
        }
    }

    // Search results.
    if (m_showResults && haveFonts) {
        const int rows = std::min(static_cast<int>(m_results.size()), kMaxResults);
        const float height = l.rowHeight * static_cast<float>(std::max(rows, 1));
        const Box list{l.results.min, {l.results.max.x, l.results.min.y + height}};
        canvas.Rect(list.min + 3.0f * s, list.max + 3.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(list.min, list.max, kChip, 9.0f * s, 1.0f * s, kChipBorder);
        if (rows == 0) {
            canvas.TextFit(*f.ui, {list.min.x + 14.0f * s, list.Center().y - f.ui->LineHeight() * 0.5f},
                std::format("No places match \xE2\x80\x9C{}\xE2\x80\x9D", m_search.Text()), kChipDim, list.Size().x - 28.0f * s);
        }
        for (int row = 0; row < rows; ++row) {
            const MapLandmark& landmark = m_landmarks[static_cast<std::size_t>(m_results[static_cast<std::size_t>(row)])];
            const float y0 = list.min.y + l.rowHeight * static_cast<float>(row);
            const Box r{{list.min.x + 3.0f * s, y0 + 2.0f * s}, {list.max.x - 3.0f * s, y0 + l.rowHeight - 2.0f * s}};
            const bool selected = row == m_selectedResult;
            if (selected) {
                canvas.Rect(r.min, r.max, kChipHover, 5.0f * s);
            }
            uiIcons.push_back({{r.min.x + 17.0f * s, r.Center().y}, static_cast<int>(landmark.icon), 11.0f * s, false});
            const float distance = glm::distance(landmark.position, m_player);
            const std::string distanceText = distance < 1000.0f ? std::format("{:.0f} m", distance) : std::format("{:.1f} km", distance / 1000.0f);
            const float walkWidth = 84.0f * s;
            const float distanceWidth = f.small->Measure(distanceText);
            const float nameRoom = r.Size().x - 36.0f * s - walkWidth - distanceWidth - 18.0f * s;
            canvas.TextFit(*f.ui, {r.min.x + 34.0f * s, r.Center().y - f.ui->LineHeight() * 0.5f}, landmark.name, kChipText, nameRoom);
            canvas.Text(*f.small, {r.max.x - walkWidth - 10.0f * s - distanceWidth, r.Center().y - f.small->LineHeight() * 0.5f}, distanceText,
                kChipDim);
            // Waypoint button (Remove when this place is already the waypoint).
            const Box button{{r.max.x - walkWidth, r.min.y + 4.0f * s}, {r.max.x - 4.0f * s, r.max.y - 4.0f * s}};
            const bool buttonHovered = selected && button.Contains(m_mouse);
            const std::string_view buttonText = IsWaypoint(landmark) ? "Remove" : "Waypoint";
            canvas.Rect(button.min, button.max, buttonHovered ? kAccentGold : glm::vec4(0.0f), 6.0f * s, 1.0f * s,
                selected ? kAccentGold : kChipBorder);
            const float bw = f.small->Measure(buttonText);
            canvas.Text(*f.small, {button.Center().x - bw * 0.5f, button.Center().y - f.small->LineHeight() * 0.5f}, buttonText,
                buttonHovered ? kChip : (selected ? kChipText : kChipDim));
        }
    }

    // Buttons with tooltips.
    const auto button = [&](const Box& b, Button id, std::string_view label, int symbol, std::string_view tooltip) {
        const bool hovered = hoveredButton == id;
        canvas.Rect(b.min + 2.0f * s, b.max + 2.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(b.min, b.max, hovered ? kChipHover : kChip, 9.0f * s, 1.0f * s, kChipBorder);
        if (symbol >= 0) {
            uiIcons.push_back({b.Center(), symbol, 12.0f * s, false});
        } else if (haveFonts) {
            const float w = f.ui->Measure(label);
            canvas.Text(*f.ui, {b.Center().x - w * 0.5f, b.Center().y - f.ui->LineHeight() * 0.5f}, label, kChipText);
        }
        if (hovered && haveFonts) {
            const float w = f.small->Measure(tooltip) + 16.0f * s;
            const glm::vec2 tip(b.min.x - 8.0f * s - w, b.Center().y - 14.0f * s);
            canvas.Rect(tip, tip + glm::vec2(w, 28.0f * s), kFrame, 7.0f * s);
            canvas.Text(*f.small, {tip.x + 8.0f * s, tip.y + 14.0f * s - f.small->LineHeight() * 0.5f}, tooltip, {0.925f, 0.91f, 0.882f, 1.0f});
        }
    };
    button(l.close, Button::Close, "\xC3\x97", -1, "Close map (M)");
    button(l.zoomIn, Button::ZoomIn, "+", -1, "Zoom in (+)");
    button(l.zoomOut, Button::ZoomOut, "\xE2\x88\x92", -1, "Zoom out (\xE2\x88\x92)");
    button(l.recenter, Button::Recenter, "", kSymbolPlayer, "Centre on you (C)");

    // Compass letter.
    if (haveFonts) {
        const glm::vec2 compass(l.map.max.x - 78.0f * s, l.map.max.y - 92.0f * s);
        const float w = f.heading->Measure("N");
        canvas.TextHalo(*f.heading, {compass.x - w * 0.5f, compass.y - 50.0f * s - f.heading->LineHeight()}, "N", kRedInk, kPaperLight,
            1.4f * s);
    }

    // Legend.
    if (haveFonts) {
        const Box& b = l.legend;
        canvas.Rect(b.min + 3.0f * s, b.max + 3.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(b.min, b.max, kChip, 10.0f * s, 1.0f * s, kChipBorder);
        canvas.Text(*f.heading, {b.min.x + 14.0f * s, b.min.y + 9.0f * s}, "LEGEND", kChipDim);
        struct Entry {
            int symbol;
            const char* name;
        };
        static constexpr Entry kEntries[] = {
            {kSymbolPlayer, "You"},
            {kSymbolDestination, "Destination"},
            {kSymbolWaypoint, "Waypoint"},
            {static_cast<int>(MapIcon::Castle), "Castle"},
            {static_cast<int>(MapIcon::Village), "Village"},
            {static_cast<int>(MapIcon::Market), "Market"},
            {static_cast<int>(MapIcon::Chapel), "Chapel"},
            {static_cast<int>(MapIcon::Graveyard), "Graveyard"},
            {static_cast<int>(MapIcon::Camp), "Camp"},
            {static_cast<int>(MapIcon::Mine), "Mine"},
            {static_cast<int>(MapIcon::Tower), "Tower"},
            {static_cast<int>(MapIcon::Guild), "Guild"},
            {static_cast<int>(MapIcon::Tavern), "Tavern"},
            {static_cast<int>(MapIcon::Bank), "Bank"},
        };
        float y = b.min.y + 34.0f * s;
        for (const Entry& e : kEntries) {
            uiIcons.push_back({{b.min.x + 24.0f * s, y + 12.0f * s}, e.symbol, 10.0f * s, false});
            canvas.Text(*f.small, {b.min.x + 44.0f * s, y + 12.0f * s - f.small->LineHeight() * 0.5f}, e.name, kChipText);
            y += 25.0f * s;
        }
    }

    // Scale bar.
    if (haveFonts) {
        const float metres = NiceLength(150.0f * s / m_zoom);
        const float length = metres * m_zoom;
        const glm::vec2 start(l.legend.max.x + 26.0f * s, l.map.max.y - 30.0f * s);
        const float h = 6.0f * s;
        canvas.Rect(start - glm::vec2(1.5f * s), start + glm::vec2(length, h) + 1.5f * s, kInk);
        for (int i = 0; i < 4; ++i) {
            const float x0 = start.x + length * static_cast<float>(i) / 4.0f;
            canvas.Rect({x0, start.y}, {x0 + length / 4.0f, start.y + h}, i % 2 == 0 ? kInk : kPaperLight);
        }
        canvas.Text(*f.small, {start.x, start.y - f.small->LineHeight() - 3.0f * s}, "0", kInk);
        const std::string label = metres >= 1000.0f ? std::format("{:g} km", metres / 1000.0f) : std::format("{:g} m", metres);
        canvas.Text(*f.small, {start.x + length - f.small->Measure(label) * 0.5f, start.y - f.small->LineHeight() - 3.0f * s}, label, kInk);
    }

    // Controls hint.
    if (haveFonts) {
        const std::string_view hint = "Drag to move  \xC2\xB7  Scroll to zoom  \xC2\xB7  M to close  \xC2\xB7  Right-click to set a waypoint";
        const float w = f.small->Measure(hint);
        const glm::vec2 p(l.map.Center().x - w * 0.5f, l.map.max.y - 24.0f * s - f.small->LineHeight() * 0.5f);
        if (p.x > l.legend.max.x + 190.0f * s && p.x + w < l.map.max.x - 150.0f * s) {
            canvas.Rect(p - glm::vec2(12.0f * s, 4.0f * s), p + glm::vec2(w + 12.0f * s, f.small->LineHeight() + 4.0f * s), kChip,
                (f.small->LineHeight() + 8.0f * s) * 0.5f);
            canvas.Text(*f.small, p, hint, kChipDim);
        }
    }
}

} // namespace mv
