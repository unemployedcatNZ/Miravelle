#include "miravelle/engine/ClientProfile.h"
#include "miravelle/engine/ui/Minimap.h"

#include "MapSymbols.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace mv {

namespace {

constexpr const char* kVS = R"(#version 460 core
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

constexpr const char* kFSHead = R"(#version 460 core
out vec4 oColor;

uniform vec3 uRect;      // bottom-left x, y and size, in window pixels
uniform vec2 uCenter;    // world XZ at the middle of the map
uniform float uRadius;   // world metres from middle to edge
uniform mat4 uMapViewProj;
uniform sampler2D uMap;
uniform vec2 uFacing;    // player facing, in map space (x right, y up)
uniform vec3 uTarget;    // destination in map space; z = 1 when there is one
uniform vec4 uWaypoint;  // waypoint in map space; z = 1 when there is one, w = 1 when pinned to the rim
uniform float uTime;
uniform vec2 uRight;     // world XZ direction of map right
uniform vec2 uUp;        // world XZ direction of map up
uniform int uIconCount;
uniform vec3 uIcons[32]; // map-space position and icon type
uniform int uQuestCount;
uniform int uAreaCount;
uniform vec3 uAreas[8];  // quest objective areas: world XZ and radius
uniform vec4 uQuests[8]; // map-space position, z: 0 "!", 1 "?" (hand in), 2 a grey "?" (not ready yet); w = 1 when pinned to the rim
)";

constexpr const char* kFSMain = R"(
float Capsule(vec2 p, vec2 a, vec2 b, float r)
{
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h) - r;
}

void main()
{
    float pixel = 2.0 / uRect.z; // one pixel in map units
    vec2 p = (gl_FragCoord.xy - (uRect.xy + uRect.z * 0.5)) / (uRect.z * 0.5);
    float r = length(p);
    if (r > 1.0) discard;

    // The map turns with the camera: map up is the camera's forward direction.
    vec2 world = uCenter + (uRight * p.x + uUp * p.y) * uRadius;
    vec4 clip = uMapViewProj * vec4(world.x, 0.0, world.y, 1.0);
    vec2 uv = clip.xy * 0.5 + 0.5;
    vec3 col = texture(uMap, clamp(uv, 0.0, 1.0)).rgb; // past the map's edge, more of the sea found there
    col *= mix(1.15, 0.75, smoothstep(0.55, 0.92, r)); // brighter middle, darker rim

    // Quest areas: a golden wash with faint stripes and a bright, slightly ragged edge.
    float metre = pixel * uRadius; // one pixel, in metres
    for (int i = 0; i < uAreaCount; ++i) {
        vec2 d = world - uAreas[i].xy;
        float a = atan(d.y, d.x);
        float edge = uAreas[i].z * (1.0 + 0.07 * sin(a * 5.0 + uAreas[i].x) + 0.04 * sin(a * 3.0 - uAreas[i].y));
        float dist = length(d) - edge;
        float inside = 1.0 - smoothstep(-metre, metre, dist);
        float stripe = smoothstep(0.35, 0.65, fract((world.x + world.y) * 0.3 + uTime * 0.15));
        col = mix(col, vec3(1.0, 0.76, 0.2), inside * (0.2 + 0.1 * stripe));
        col = mix(col, vec3(1.0, 0.84, 0.32), (1.0 - smoothstep(0.6 * metre, 1.8 * metre, abs(dist))) * 0.9);
    }

    // Landmarks: a dark badge with a symbol, kept upright while the map turns.
    const float badge = 0.095;
    for (int i = 0; i < uIconCount; ++i) {
        int type = int(uIcons[i].z + 0.5);
        float size = badge * (type == 0 ? 1.35 : 1.0); // the castle is the big landmark
        vec2 u = (p - uIcons[i].xy) / size;
        if (dot(u, u) > 1.6) continue;
        float bd = length(u) - 1.0;
        col = mix(col, vec3(0.0), (1.0 - smoothstep(0.0, 0.25, bd)) * 0.35); // soft shadow
        col = mix(col, vec3(0.08, 0.07, 0.06), 1.0 - smoothstep(0.0, pixel / size, bd));
        col = mix(col, vec3(0.5, 0.4, 0.25), (1.0 - smoothstep(0.0, pixel / size, abs(bd + 0.06) - 0.05)) * 0.9);
        vec3 iconColor;
        float sd = Symbol(type, u * 1.25, iconColor);
        col = mix(col, iconColor, 1.0 - smoothstep(0.0, 1.25 * pixel / size, sd));
    }

    // Destination: a pulsing blue dot with a ring.
    if (uTarget.z > 0.5) {
        float d = length(p - uTarget.xy);
        float pulse = 0.045 + 0.012 * sin(uTime * 6.0);
        col = mix(col, vec3(0.15, 0.5, 1.0), 1.0 - smoothstep(0.022, 0.022 + pixel, d));
        col = mix(col, vec3(0.35, 0.7, 1.0), (1.0 - smoothstep(pixel, 2.0 * pixel, abs(d - pulse))) * 0.9);
    }

    // Waypoint: a gold flag. Off the map it sits on the rim with a pointer toward it.
    if (uWaypoint.z > 0.5) {
        vec2 w = uWaypoint.xy;
        if (uWaypoint.w > 0.5) {
            vec2 dir = normalize(w);
            vec2 side = vec2(-dir.y, dir.x);
            float pointer = Triangle(p, dir * 0.9, dir * 0.83 + side * 0.04, dir * 0.83 - side * 0.04);
            col = mix(col, vec3(0.02), 1.0 - smoothstep(0.0, pixel, pointer - 1.2 * pixel));
            col = mix(col, vec3(1.0, 0.8, 0.2), 1.0 - smoothstep(0.0, pixel, pointer));
        }
        float size = 0.085;
        vec2 u = (p - w - vec2(0.0, 0.01 * sin(uTime * 3.0))) / size;
        vec3 flagColor;
        float sd = Symbol(10, u, flagColor) * size;
        col = mix(col, vec3(0.02), 1.0 - smoothstep(0.0, pixel, sd - 1.6 * pixel));
        col = mix(col, flagColor, 1.0 - smoothstep(0.0, pixel, sd));
    }

    // Quest markers: a gold "!" where a quest can be picked up, "?" where one is handed in.
    // Off the map they sit on the rim, so you can always see which way to go.
    for (int i = 0; i < uQuestCount; ++i) {
        float size = uQuests[i].w > 0.5 ? 0.075 : 0.09;
        vec2 u = (p - uQuests[i].xy - vec2(0.0, 0.012 * sin(uTime * 3.0 + float(i)))) / size;
        if (dot(u, u) > 2.0) continue;
        const float w = 0.13; // stroke half-width
        float d;
        if (uQuests[i].z > 0.5) {
            // "?": a hook (arc over the top and down the right side), a short stem and a dot.
            vec2 c = vec2(0.0, 0.33);
            const float R = 0.27;
            vec2 q = u - c;
            float a = atan(q.y, q.x);
            vec2 e1 = c + R * vec2(cos(2.7), sin(2.7));
            vec2 e2 = c + vec2(0.0, -R);
            d = (a >= -1.5708 && a <= 2.7) ? abs(length(q) - R) - w : min(length(u - e1), length(u - e2)) - w;
            d = min(d, Capsule(u, e2, vec2(0.0, -0.14), w));
            d = min(d, length(u - vec2(0.0, -0.5)) - 0.15);
        } else {
            // "!": a tapering bar and a dot.
            d = Capsule(u, vec2(0.0, 0.62), vec2(0.0, -0.12), w + 0.02);
            d = min(d, length(u - vec2(0.0, -0.5)) - 0.15);
        }
        d *= size;
        col = mix(col, vec3(0.02), 1.0 - smoothstep(0.0, pixel, d - 1.8 * pixel));
        col = mix(col, uQuests[i].z > 1.5 ? vec3(0.72, 0.72, 0.7) : vec3(1.0, 0.82, 0.2), 1.0 - smoothstep(0.0, pixel, d));
    }

    // Player arrow, with a dark outline.
    vec2 f = normalize(uFacing);
    vec2 s = vec2(f.y, -f.x);
    vec2 a = f * 0.075, b = -f * 0.05 + s * 0.05, c = -f * 0.05 - s * 0.05;
    float tri = Triangle(p, a, b, c);
    col = mix(col, vec3(0.02), 1.0 - smoothstep(0.0, pixel, tri - 1.5 * pixel));
    col = mix(col, vec3(1.0, 0.86, 0.45), 1.0 - smoothstep(0.0, pixel, tri));

    // Frame: a ring of coloured glass in lead, its colours running round the rainbow.
    col *= mix(1.0, 0.72, smoothstep(0.78, 0.9, r));
    if (r > 0.9) {
        float turn = atan(p.y, p.x) / 6.28318530718 * 36.0;
        float k = floor(turn);
        vec3 hue = clamp(abs(fract(k / 36.0 + vec3(0.02, 0.69, 0.36)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
        vec3 glass = mix(vec3(0.16), hue, 0.78) * (0.66 + 0.26 * fract(sin(k * 12.9898) * 43758.5453));
        glass *= mix(0.72, 1.3, smoothstep(0.93, 0.985, r)) * (0.85 + 0.25 * p.y);
        float side = abs(fract(turn) - 0.5);                       // 0.5 at the lead between two panes
        float seam = (0.5 - side) / 36.0 * 6.28318530718 * r;      // distance from it
        float leadLine = min(seam - 0.9 * pixel, min(r - 0.923, 0.981 - r));
        col = mix(vec3(0.04, 0.047, 0.063), glass, smoothstep(0.0, pixel, leadLine));
        float bright = min(abs(r - 0.911), abs(r - 0.991));
        col = mix(col, vec3(0.6, 0.65, 0.72), (1.0 - smoothstep(0.3 * pixel, 1.3 * pixel, bright)) * 0.85);
    }
    vec2 n = normalize(vec2(uRight.y, uUp.y)); // where world north (+Z) is on the map
    vec2 nSide = vec2(n.y, -n.x);
    float north = Triangle(p, n * 0.995, n * 0.885 - nSide * 0.055, n * 0.885 + nSide * 0.055);
    col = mix(col, vec3(0.04, 0.047, 0.063), 1.0 - smoothstep(0.0, pixel, north - 2.0 * pixel));
    col = mix(col, vec3(1.0, 0.97, 0.88), 1.0 - smoothstep(0.0, pixel, north));

    float alpha = 1.0 - smoothstep(1.0 - pixel, 1.0, r);
    oColor = vec4(col, alpha);
}
)";

} // namespace

Minimap::Minimap(int textureSize)
    : m_textureSize(textureSize)
{
    glCreateTextures(GL_TEXTURE_2D, 1, &m_texture);
    // Mipmapped: the world map shows the image at many zoom levels.
    const int levels = 1 + static_cast<int>(std::floor(std::log2(static_cast<float>(textureSize))));
    glTextureStorage2D(m_texture, levels, GL_RGBA8, textureSize, textureSize);
    glTextureParameteri(m_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(m_texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(m_texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glCreateRenderbuffers(1, &m_depth);
    glNamedRenderbufferStorage(m_depth, GL_DEPTH_COMPONENT24, textureSize, textureSize);

    glCreateFramebuffers(1, &m_framebuffer);
    glNamedFramebufferTexture(m_framebuffer, GL_COLOR_ATTACHMENT0, m_texture, 0);
    glNamedFramebufferRenderbuffer(m_framebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
    if (glCheckNamedFramebufferStatus(m_framebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        MV_ERROR("Minimap framebuffer is incomplete");
    }

    glCreateVertexArrays(1, &m_vao);
    m_shader = std::make_unique<Shader>(kVS, std::string(kFSHead) + kMapSymbolsGlsl + kFSMain, "minimap");
}

Minimap::~Minimap()
{
    glDeleteFramebuffers(1, &m_framebuffer);
    glDeleteRenderbuffers(1, &m_depth);
    glDeleteTextures(1, &m_texture);
    glDeleteVertexArrays(1, &m_vao);
}

void Minimap::Capture(Renderer& renderer, SceneLighting lighting, const std::vector<DrawItem>& items, glm::vec2 worldMin, glm::vec2 worldMax)
{
    profile::Span capture("minimap_capture");
    const glm::vec2 center = (worldMin + worldMax) * 0.5f;
    const glm::vec2 half = (worldMax - worldMin) * 0.5f;

    // Looking straight down with north (+Z) at the top of the image.
    RenderView view;
    view.cameraPosition = glm::vec3(center.x, 600.0f, center.y);
    view.view = glm::lookAt(view.cameraPosition, glm::vec3(center.x, 0.0f, center.y), glm::vec3(0, 0, 1));
    view.projection = glm::ortho(-half.x, half.x, -half.y, half.y, 1.0f, 1200.0f);
    view.width = m_textureSize;
    view.height = m_textureSize;
    view.framebuffer = m_framebuffer;
    view.vignette = false; // a map, not a view: no darkened corners or inked edges
    view.outlines = false;
    m_mapViewProj = view.projection * view.view;

    // Clear air, and shadows across the whole map.
    lighting.fogDensity = 0.0f;
    lighting.exposure *= 1.25f;
    lighting.shadowCenter = glm::vec3(center.x, 0.0f, center.y);
    lighting.shadowExtent = std::max(half.x, half.y);

    glDisable(GL_MULTISAMPLE);
    renderer.Render(view, lighting, items);
    glEnable(GL_MULTISAMPLE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenerateTextureMipmap(m_texture);
    MV_INFO("Minimap captured ({}x{} covering {:.0f} m)", m_textureSize, m_textureSize, half.x * 2.0f);
}

glm::vec2 Minimap::Origin(int screenWidth, int screenHeight) const
{
    const auto p = ScreenMin(screenWidth);
    return {p.x, float(screenHeight - sizePixels) - p.y};
}

void Minimap::Draw(int screenWidth, int screenHeight, glm::vec2 playerXZ, float facingYaw, std::optional<glm::vec2> destination, float time)
{
    const glm::vec2 origin = Origin(screenWidth, screenHeight);

    // World XZ offset -> map space (y up = camera forward), in units of the radius.
    const glm::vec2 up = glm::normalize(upDirection);
    const glm::vec2 right(-up.y, up.x);
    auto toMap = [&](glm::vec2 worldOffset) { return glm::vec2(glm::dot(worldOffset, right), glm::dot(worldOffset, up)) / viewRadius; };

    glm::vec3 target(0.0f);
    if (destination) {
        glm::vec2 t = toMap(*destination - playerXZ);
        if (glm::length(t) > 0.86f) {
            t = glm::normalize(t) * 0.86f; // pin to the edge when it's off the map
        }
        target = glm::vec3(t, 1.0f);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(static_cast<int>(origin.x), static_cast<int>(origin.y), sizePixels, sizePixels);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->Bind();
    m_shader->Set("uRect", glm::vec3(origin, static_cast<float>(sizePixels)));
    m_shader->Set("uCenter", playerXZ);
    m_shader->Set("uRadius", viewRadius);
    m_shader->Set("uMapViewProj", m_mapViewProj);
    m_shader->Set("uMap", 0);
    m_shader->Set("uFacing", toMap(glm::vec2(std::sin(facingYaw), std::cos(facingYaw))));
    m_shader->Set("uTarget", target);
    if (waypoint) {
        glm::vec2 w = toMap(waypoint->position - playerXZ);
        const bool pinned = glm::length(w) > 0.72f;
        if (pinned) {
            w = glm::normalize(w) * 0.72f;
        }
        m_shader->Set("uWaypoint", glm::vec4(w, 1.0f, pinned ? 1.0f : 0.0f));
    } else {
        m_shader->Set("uWaypoint", glm::vec4(0.0f));
    }
    m_shader->Set("uTime", time);
    m_shader->Set("uRight", right);
    // Only landmarks within the map circle (with room for the badge) are drawn.
    int iconCount = 0;
    for (const MapLandmark& landmark : landmarks) {
        const glm::vec2 m = toMap(landmark.position - playerXZ);
        if (glm::length(m) > 0.83f || iconCount >= kMaxLandmarks) {
            continue;
        }
        const std::string name = "uIcons[" + std::to_string(iconCount) + "]";
        m_shader->Set(name.c_str(), glm::vec3(m, static_cast<float>(landmark.icon)));
        ++iconCount;
    }
    m_shader->Set("uIconCount", iconCount);
    int questCount = 0;
    for (const MapQuestMarker& marker : questMarkers) {
        if (questCount >= kMaxQuestMarkers) {
            break;
        }
        glm::vec2 m = toMap(marker.position - playerXZ);
        const bool pinned = glm::length(m) > 0.8f;
        if (pinned) {
            m = glm::normalize(m) * 0.8f;
        }
        const std::string name = "uQuests[" + std::to_string(questCount++) + "]";
        m_shader->Set(name.c_str(), glm::vec4(m, marker.turnIn ? (marker.ready ? 1.0f : 2.0f) : 0.0f, pinned ? 1.0f : 0.0f));
    }
    m_shader->Set("uQuestCount", questCount);
    int areaCount = 0;
    for (const MapQuestArea& area : questAreas) {
        if (areaCount >= kMaxQuestAreas) break;
        m_shader->Set(("uAreas[" + std::to_string(areaCount++) + "]").c_str(), glm::vec3(area.center, area.radius));
    }
    m_shader->Set("uAreaCount", areaCount);
    m_shader->Set("uUp", up);
    glBindTextureUnit(0, m_texture);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, screenWidth, screenHeight);
}

bool Minimap::HitsNorthMarker(glm::vec2 pixel, int screenWidth, int screenHeight) const
{
    const glm::vec2 origin = Origin(screenWidth, screenHeight);
    const glm::vec2 gl(pixel.x, static_cast<float>(screenHeight) - pixel.y);
    const glm::vec2 p = (gl - (origin + glm::vec2(static_cast<float>(sizePixels) * 0.5f))) / (static_cast<float>(sizePixels) * 0.5f);

    // Same placement as the shader: north on the ring, as seen from the current map rotation.
    const glm::vec2 up = glm::normalize(upDirection);
    const glm::vec2 right(-up.y, up.x);
    const glm::vec2 north = glm::normalize(glm::vec2(right.y, up.y));
    return glm::distance(p, north * 0.955f) < 0.11f; // a little generous, it's a small target
}

std::optional<glm::vec2> Minimap::ScreenToWorld(glm::vec2 pixel, int screenWidth, int screenHeight, glm::vec2 playerXZ) const
{
    const glm::vec2 origin = Origin(screenWidth, screenHeight);
    const glm::vec2 gl(pixel.x, static_cast<float>(screenHeight) - pixel.y);
    const glm::vec2 p = (gl - (origin + glm::vec2(static_cast<float>(sizePixels) * 0.5f))) / (static_cast<float>(sizePixels) * 0.5f);
    if (glm::length(p) > 1.0f) {
        return std::nullopt;
    }
    if (glm::length(p) > 0.9f) {
        return playerXZ; // the frame: swallow the click without moving
    }
    const glm::vec2 up = glm::normalize(upDirection);
    const glm::vec2 right(-up.y, up.x);
    return playerXZ + (right * p.x + up * p.y) * viewRadius;
}

} // namespace mv
