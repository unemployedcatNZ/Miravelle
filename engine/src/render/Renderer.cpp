#include "miravelle/engine/render/Renderer.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <string>

namespace mv {

namespace {

// ---------------------------------------------------------------------------------------------
// Shaders. Kept inline for now; they'll move to asset files once we have an asset pipeline.
// ---------------------------------------------------------------------------------------------

constexpr const char* kSceneVS = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vColor;

void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorldPos = world.xyz;
    vNormal = mat3(uModel) * aNormal;
    vColor = aColor;
    gl_Position = uViewProj * world;
}
)";

// Shared colour tools: tone mapping and fog colour (sky and scene must match exactly).
constexpr const char* kCommonFS = R"(
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform float uExposure;

vec3 ToneMap(vec3 c)
{
    // ACES filmic approximation (Narkowicz), then gamma for the display.
    c *= uExposure;
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    return pow(c, vec3(1.0 / 2.2));
}

vec3 FogColor(vec3 viewDir)
{
    // Haze glows warmer when looking toward the sun.
    float sunAmount = pow(max(dot(viewDir, uSunDir), 0.0), 6.0);
    return mix(uSkyHorizon, uSunColor * 0.6 + uSkyHorizon * 0.4, sunAmount);
}
)";

constexpr const char* kSceneFS = R"(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;

out vec4 oColor;

const int kMaxPointLights = 16;

uniform vec3 uCameraPos;
uniform vec3 uSkyAmbient;
uniform vec3 uGroundAmbient;
uniform float uFogDensity;
uniform float uTime;
uniform float uAlpha;

uniform mat4 uLightViewProj;
uniform sampler2DShadow uShadowMap;
uniform float uShadowTexel;

uniform int uPointCount;
uniform vec4 uPointPosRadius[kMaxPointLights];
uniform vec3 uPointColor[kMaxPointLights];

float Hash(vec3 p)
{
    return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}

float SunShadow(vec3 worldPos, vec3 n, float nDotL)
{
    // Push the lookup point slightly along the normal to avoid "shadow acne".
    vec3 offsetPos = worldPos + n * (0.06 + 0.12 * (1.0 - nDotL));
    vec4 ls = uLightViewProj * vec4(offsetPos, 1.0);
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) {
        return 1.0;
    }
    float sum = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            sum += texture(uShadowMap, vec3(p.xy + vec2(x, y) * uShadowTexel, p.z - 0.0005));
        }
    }
    return sum / 9.0;
}

void main()
{
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) {
        n = -n;
    }
    vec3 albedo = vColor.rgb;
    vec3 toCamera = uCameraPos - vWorldPos;
    float dist = length(toCamera);
    vec3 viewDir = -toCamera / max(dist, 0.0001);

    vec3 color;
    if (vColor.a > 0.25 && vColor.a < 0.75) {
        // Steady glow (markers): full brightness, no lighting.
        color = albedo;
    } else if (vColor.a <= 0.25) {
        // Self-glowing surface (fire, embers): flicker per spot, unaffected by lighting.
        float seed = Hash(floor(vWorldPos * 2.0));
        float flicker = 0.75 + 0.25 * sin(uTime * (7.0 + seed * 6.0) + seed * 40.0)
                             + 0.10 * sin(uTime * 23.0 + seed * 11.0);
        color = albedo * flicker;
    } else {
        float nDotL = max(dot(n, uSunDir), 0.0);
        float shadow = nDotL > 0.0 ? SunShadow(vWorldPos, n, nDotL) : 0.0;

        vec3 ambient = mix(uGroundAmbient, uSkyAmbient, n.y * 0.5 + 0.5);
        vec3 light = ambient + uSunColor * nDotL * shadow;

        for (int i = 0; i < uPointCount; ++i) {
            vec3 toLight = uPointPosRadius[i].xyz - vWorldPos;
            float d = length(toLight);
            float atten = clamp(1.0 - d / uPointPosRadius[i].w, 0.0, 1.0);
            atten *= atten;
            float diffuse = max(dot(n, toLight / max(d, 0.0001)), 0.0) * 0.8 + 0.2;
            light += uPointColor[i] * diffuse * atten;
        }
        color = albedo * light;
    }

    // Exponential-squared distance fog, thicker near the ground (smoke settles low).
    float heightFactor = exp(-max(vWorldPos.y, 0.0) * 0.02);
    float fogAmount = 1.0 - exp(-pow(dist * uFogDensity, 2.0) * (0.6 + 0.8 * heightFactor));
    color = mix(color, FogColor(viewDir), clamp(fogAmount, 0.0, 1.0));

    oColor = vec4(ToneMap(color), uAlpha);
}
)";

constexpr const char* kShadowVS = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
uniform mat4 uLightViewProj;
uniform mat4 uModel;
void main()
{
    gl_Position = uLightViewProj * uModel * vec4(aPosition, 1.0);
}
)";

constexpr const char* kShadowFS = R"(#version 460 core
void main() {}
)";

constexpr const char* kSkyVS = R"(#version 460 core
out vec2 vNdc;
void main()
{
    // One triangle that covers the whole screen.
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vNdc = p;
    gl_Position = vec4(p, 1.0, 1.0);
}
)";

constexpr const char* kSkyFS = R"(
in vec2 vNdc;
out vec4 oColor;
uniform mat4 uInvViewProj;
uniform vec3 uCameraPos;

void main()
{
    vec4 world = uInvViewProj * vec4(vNdc, 1.0, 1.0);
    vec3 dir = normalize(world.xyz / world.w - uCameraPos);

    float up = clamp(dir.y, 0.0, 1.0);
    vec3 sky = mix(FogColor(dir), uSkyZenith, pow(up, 0.55));

    // Sun: a soft disc dimmed by the smoky air, plus a wide glow.
    float s = max(dot(dir, uSunDir), 0.0);
    sky += uSunColor * (pow(s, 900.0) * 3.0 + pow(s, 40.0) * 0.25);

    oColor = vec4(ToneMap(sky), 1.0);
}
)";

std::string WithHeader(const char* body)
{
    return std::string("#version 460 core\n") + kCommonFS + body;
}

void APIENTRY GlDebugCallback(GLenum /*source*/, GLenum type, GLuint id, GLenum severity, GLsizei /*length*/,
    const GLchar* message, const void* /*user*/)
{
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
        return;
    }
    if (type == GL_DEBUG_TYPE_ERROR) {
        MV_ERROR("OpenGL error {}: {}", id, message);
    } else {
        MV_DEBUG("OpenGL {}: {}", id, message);
    }
}

} // namespace

Renderer::Renderer()
{
    GLint contextFlags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &contextFlags);
    if (contextFlags & GL_CONTEXT_FLAG_DEBUG_BIT) {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(GlDebugCallback, nullptr);
        MV_DEBUG("OpenGL debug output enabled");
    }

    m_sceneShader = std::make_unique<Shader>(kSceneVS, WithHeader(kSceneFS), "scene");
    m_shadowShader = std::make_unique<Shader>(kShadowVS, kShadowFS, "shadow");
    m_skyShader = std::make_unique<Shader>(kSkyVS, WithHeader(kSkyFS), "sky");

    // Shadow map: a depth texture the sun "sees", compared in hardware for soft edges.
    glCreateTextures(GL_TEXTURE_2D, 1, &m_shadowTexture);
    glTextureStorage2D(m_shadowTexture, 1, GL_DEPTH_COMPONENT32F, kShadowMapSize, kShadowMapSize);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTextureParameterfv(m_shadowTexture, GL_TEXTURE_BORDER_COLOR, border);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    glCreateFramebuffers(1, &m_shadowFramebuffer);
    glNamedFramebufferTexture(m_shadowFramebuffer, GL_DEPTH_ATTACHMENT, m_shadowTexture, 0);
    glNamedFramebufferDrawBuffer(m_shadowFramebuffer, GL_NONE);
    glNamedFramebufferReadBuffer(m_shadowFramebuffer, GL_NONE);
    if (glCheckNamedFramebufferStatus(m_shadowFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        MV_ERROR("Shadow framebuffer is incomplete; shadows will be wrong");
    }

    glCreateVertexArrays(1, &m_emptyVao);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_MULTISAMPLE);

    MV_INFO("Renderer ready ({}x{} shadow map)", kShadowMapSize, kShadowMapSize);
}

Renderer::~Renderer()
{
    glDeleteFramebuffers(1, &m_shadowFramebuffer);
    glDeleteTextures(1, &m_shadowTexture);
    glDeleteVertexArrays(1, &m_emptyVao);
}

void Renderer::Render(const RenderView& view, const SceneLighting& lighting, const std::vector<DrawItem>& items)
{
    const glm::vec3 sunDir = glm::normalize(lighting.sunDirection);

    // --- 1. Shadow pass: render depth from the sun's point of view ---------------------------
    // The light looks from a fixed direction; only its position follows shadowCenter. Depth range is
    // generous so tall cliffs and towers outside the square still cast into it.
    const float extent = lighting.shadowExtent;
    const float depthRange = 600.0f;
    const glm::vec3 lightUp = std::abs(sunDir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::mat4 lightView = glm::lookAt(lighting.shadowCenter + sunDir * (depthRange * 0.5f), lighting.shadowCenter, lightUp);
    glm::mat4 lightProj = glm::ortho(-extent, extent, -extent, extent, 0.1f, depthRange);

    // Snap the shadow map to whole texels so shadow edges don't shimmer as the player moves.
    {
        glm::vec4 origin = lightProj * lightView * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
        const float half = static_cast<float>(kShadowMapSize) * 0.5f;
        const glm::vec2 texel = glm::vec2(origin) * half;
        const glm::vec2 offset = (glm::round(texel) - texel) / half;
        lightProj[3][0] += offset.x;
        lightProj[3][1] += offset.y;
    }
    const glm::mat4 lightViewProj = lightProj * lightView;

    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFramebuffer);
    glViewport(0, 0, kShadowMapSize, kShadowMapSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE); // thin walls and planks must still cast shadows from both sides
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 3.0f);

    m_shadowShader->Bind();
    m_shadowShader->Set("uLightViewProj", lightViewProj);
    for (const DrawItem& item : items) {
        if (item.castsShadow && item.alpha >= 1.0f) {
            m_shadowShader->Set("uModel", item.transform);
            item.mesh->Draw();
        }
    }

    glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_CULL_FACE);

    // --- 2. Main pass -------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, view.framebuffer);
    glViewport(0, 0, view.width, view.height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const glm::mat4 viewProj = view.projection * view.view;

    auto setCommon = [&](Shader& shader) {
        shader.Set("uSunDir", sunDir);
        shader.Set("uSunColor", lighting.sunColor);
        shader.Set("uSkyZenith", lighting.skyZenith);
        shader.Set("uSkyHorizon", lighting.skyHorizon);
        shader.Set("uExposure", lighting.exposure);
        shader.Set("uCameraPos", view.cameraPosition);
    };

    // Sky: drawn first at maximum depth, without writing depth.
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    m_skyShader->Bind();
    setCommon(*m_skyShader);
    m_skyShader->Set("uInvViewProj", glm::inverse(viewProj));
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);

    // Scene
    Shader& scene = *m_sceneShader;
    scene.Bind();
    setCommon(scene);
    scene.Set("uViewProj", viewProj);
    scene.Set("uSkyAmbient", lighting.skyAmbient);
    scene.Set("uGroundAmbient", lighting.groundAmbient);
    scene.Set("uFogDensity", lighting.fogDensity);
    scene.Set("uTime", lighting.time);
    scene.Set("uLightViewProj", lightViewProj);
    scene.Set("uShadowTexel", 1.0f / static_cast<float>(kShadowMapSize));
    scene.Set("uShadowMap", 0);
    glBindTextureUnit(0, m_shadowTexture);

    const int count = std::min(static_cast<int>(lighting.pointLights.size()), kMaxPointLights);
    scene.Set("uPointCount", count);
    for (int i = 0; i < count; ++i) {
        const PointLight& light = lighting.pointLights[static_cast<size_t>(i)];
        const std::string index = "[" + std::to_string(i) + "]";
        scene.Set("uPointPosRadius" + index, glm::vec4(light.position, light.radius));
        scene.Set("uPointColor" + index, light.color);
    }

    scene.Set("uAlpha", 1.0f);
    for (const DrawItem& item : items) {
        if (!item.visible || item.alpha < 1.0f) {
            continue;
        }
        scene.Set("uModel", item.transform);
        item.mesh->Draw();
    }

    // See-through items last, blended over the scene. They don't write depth, and are pulled
    // slightly toward the camera so ground markers never flicker into the terrain.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-2.0f, -4.0f);
    for (const DrawItem& item : items) {
        if (!item.visible || item.alpha >= 1.0f) {
            continue;
        }
        scene.Set("uModel", item.transform);
        scene.Set("uAlpha", item.alpha);
        item.mesh->Draw();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace mv
