#include "miravelle/engine/ui/Minimap.h"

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

constexpr const char* kFS = R"(#version 460 core
out vec4 oColor;

uniform vec3 uRect;      // bottom-left x, y and size, in window pixels
uniform vec2 uCenter;    // world XZ at the middle of the map
uniform float uRadius;   // world metres from middle to edge
uniform mat4 uMapViewProj;
uniform sampler2D uMap;
uniform vec2 uFacing;    // player facing, in map space (x right, y up)
uniform vec3 uTarget;    // destination in map space; z = 1 when there is one
uniform float uTime;
uniform vec2 uRight;     // world XZ direction of map right
uniform vec2 uUp;        // world XZ direction of map up
uniform int uIconCount;
uniform vec3 uIcons[32]; // map-space position and icon type

// Signed distance to a triangle (for the player arrow).
float Triangle(vec2 p, vec2 a, vec2 b, vec2 c)
{
    vec2 e0 = b - a, e1 = c - b, e2 = a - c;
    vec2 v0 = p - a, v1 = p - b, v2 = p - c;
    vec2 pq0 = v0 - e0 * clamp(dot(v0, e0) / dot(e0, e0), 0.0, 1.0);
    vec2 pq1 = v1 - e1 * clamp(dot(v1, e1) / dot(e1, e1), 0.0, 1.0);
    vec2 pq2 = v2 - e2 * clamp(dot(v2, e2) / dot(e2, e2), 0.0, 1.0);
    float s = sign(e0.x * e2.y - e0.y * e2.x);
    vec2 d = min(min(vec2(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
                     vec2(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
                     vec2(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}

float Box(vec2 p, vec2 halfSize)
{
    vec2 d = abs(p) - halfSize;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

// Signed distance to an icon's symbol, in badge units (badge radius = 1). Also gives its colour.
float Symbol(int type, vec2 u, out vec3 color)
{
    if (type == 0) { // castle: a tower with battlements
        color = vec3(0.95, 0.78, 0.35);
        float d = Box(u - vec2(0.0, -0.2), vec2(0.5, 0.32));
        d = min(d, Box(u - vec2(-0.4, 0.25), vec2(0.1, 0.16)));
        d = min(d, Box(u - vec2(0.0, 0.25), vec2(0.1, 0.16)));
        d = min(d, Box(u - vec2(0.4, 0.25), vec2(0.1, 0.16)));
        return max(d, -Box(u - vec2(0.0, -0.36), vec2(0.13, 0.17))); // gate
    }
    if (type == 1) { // village: a house
        color = vec3(0.92, 0.72, 0.5);
        float d = Box(u - vec2(0.0, -0.22), vec2(0.36, 0.28));
        return min(d, Triangle(u, vec2(0.0, 0.55), vec2(-0.55, 0.05), vec2(0.55, 0.05)));
    }
    if (type == 2) { // chapel: a cross
        color = vec3(0.95, 0.95, 0.9);
        return min(Box(u, vec2(0.11, 0.55)), Box(u - vec2(0.0, 0.17), vec2(0.38, 0.11)));
    }
    if (type == 3) { // graveyard: a headstone
        color = vec3(0.72, 0.74, 0.78);
        float d = min(Box(u - vec2(0.0, -0.15), vec2(0.32, 0.35)), length(u - vec2(0.0, 0.2)) - 0.32);
        return max(d, -u.y - 0.5);
    }
    if (type == 4) { // well: a ring of water
        color = vec3(0.35, 0.7, 1.0);
        return min(abs(length(u) - 0.38) - 0.11, length(u) - 0.12);
    }
    if (type == 5) { // camp: a tent
        color = vec3(0.9, 0.45, 0.35);
        float d = Triangle(u, vec2(0.0, 0.5), vec2(-0.55, -0.42), vec2(0.55, -0.42));
        return max(d, -Triangle(u, vec2(0.0, 0.02), vec2(-0.16, -0.43), vec2(0.16, -0.43)));
    }
    // market: a coin
    color = vec3(1.0, 0.85, 0.3);
    return max(length(u) - 0.45, -(abs(length(u) - 0.25) - 0.05));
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
    vec3 col = (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) ? vec3(0.02, 0.03, 0.04) : texture(uMap, uv).rgb;
    col *= mix(1.15, 0.75, smoothstep(0.55, 0.92, r)); // brighter middle, darker rim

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

    // Player arrow, with a dark outline.
    vec2 f = normalize(uFacing);
    vec2 s = vec2(f.y, -f.x);
    vec2 a = f * 0.075, b = -f * 0.05 + s * 0.05, c = -f * 0.05 - s * 0.05;
    float tri = Triangle(p, a, b, c);
    col = mix(col, vec3(0.02), 1.0 - smoothstep(0.0, pixel, tri - 1.5 * pixel));
    col = mix(col, vec3(1.0, 0.86, 0.45), 1.0 - smoothstep(0.0, pixel, tri));

    // Frame: a bronze ring with a dark inner line, and a north marker at the top.
    float ring = smoothstep(0.915, 0.915 + pixel, r);
    col = mix(col, vec3(0.30, 0.22, 0.12) * (0.8 + 0.4 * p.y), ring);
    col = mix(col, vec3(0.03), (1.0 - smoothstep(pixel, 2.0 * pixel, abs(r - 0.915))) * 0.8);
    vec2 n = normalize(vec2(uRight.y, uUp.y)); // where world north (+Z) is on the map
    vec2 nSide = vec2(n.y, -n.x);
    float north = Triangle(p, n * 0.995, n * 0.925 - nSide * 0.045, n * 0.925 + nSide * 0.045);
    col = mix(col, vec3(0.75, 0.15, 0.1), 1.0 - smoothstep(0.0, pixel, north));

    float alpha = 1.0 - smoothstep(1.0 - pixel, 1.0, r);
    oColor = vec4(col, alpha);
}
)";

} // namespace

Minimap::Minimap(int textureSize)
    : m_textureSize(textureSize)
{
    glCreateTextures(GL_TEXTURE_2D, 1, &m_texture);
    glTextureStorage2D(m_texture, 1, GL_RGBA8, textureSize, textureSize);
    glTextureParameteri(m_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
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
    m_shader = std::make_unique<Shader>(kVS, kFS, "minimap");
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
    MV_INFO("Minimap captured ({}x{} covering {:.0f} m)", m_textureSize, m_textureSize, half.x * 2.0f);
}

glm::vec2 Minimap::Origin(int screenWidth, int screenHeight) const
{
    return {static_cast<float>(screenWidth - marginPixels - sizePixels), static_cast<float>(screenHeight - marginPixels - sizePixels)};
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
