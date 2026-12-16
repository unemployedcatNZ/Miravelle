#include "miravelle/engine/render/Renderer.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <string>
#include <vector>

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

// Shared colour tools: fog colour (sky and scene must match exactly). Both write linear, unclamped colour;
// the composite pass tone maps it for the display.
constexpr const char* kCommonFS = R"(
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;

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

// Smooth 3D value noise, 0..1: the slow wash of colour a painter's brush leaves.
float Noise(vec3 p)
{
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = mix(mix(Hash(i), Hash(i + vec3(1, 0, 0)), f.x), mix(Hash(i + vec3(0, 1, 0)), Hash(i + vec3(1, 1, 0)), f.x), f.y);
    float b = mix(mix(Hash(i + vec3(0, 0, 1)), Hash(i + vec3(1, 0, 1)), f.x), mix(Hash(i + vec3(0, 1, 1)), Hash(i + vec3(1, 1, 1)), f.x), f.y);
    return mix(a, b, f.z);
}

const vec2 kPoisson[12] = vec2[](
    vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), vec2(-0.203, 0.621),
    vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), vec2(0.185, -0.893),
    vec2(0.507, 0.064), vec2(0.896, 0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

float SunShadow(vec3 worldPos, vec3 n, float nDotL)
{
    // Push the lookup point slightly along the normal to avoid "shadow acne".
    vec3 offsetPos = worldPos + n * (0.06 + 0.12 * (1.0 - nDotL));
    vec4 ls = uLightViewProj * vec4(offsetPos, 1.0);
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) {
        return 1.0;
    }
    // Soft edges: a disc of samples, turned a different way at every pixel so there's no banding.
    float angle = Hash(floor(gl_FragCoord.xyz)) * 6.2831853;
    mat2 turn = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
    float sum = 0.0;
    for (int i = 0; i < 12; ++i) {
        sum += texture(uShadowMap, vec3(p.xy + turn * kPoisson[i] * uShadowTexel * 2.2, p.z - 0.0005));
    }
    return sum / 12.0;
}

void main()
{
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) {
        n = -n;
    }
    vec3 albedo = vColor.rgb;
    // Painted, not printed: colour drifts a little across every surface, in broad and fine strokes.
    float wash = Noise(vWorldPos * 0.35) * 0.6 + Noise(vWorldPos * 1.8 + 7.0) * 0.4;
    albedo *= 0.82 + 0.36 * wash;
    albedo = mix(albedo, albedo * vec3(1.12, 1.0, 0.82), (wash - 0.5) * 1.2);
    vec3 toCamera = uCameraPos - vWorldPos;
    float dist = length(toCamera);
    vec3 viewDir = -toCamera / max(dist, 0.0001);

    vec3 color;
    if (vColor.a > 0.25 && vColor.a < 0.75) {
        // Steady glow (markers): full brightness, no lighting.
        color = albedo * 1.3;
    } else if (vColor.a <= 0.25) {
        // Self-glowing surface (fire, embers): flicker per spot, unaffected by lighting.
        float seed = Hash(floor(vWorldPos * 2.0));
        float flicker = 0.75 + 0.25 * sin(uTime * (7.0 + seed * 6.0) + seed * 40.0)
                             + 0.10 * sin(uTime * 23.0 + seed * 11.0);
        color = albedo * flicker * 2.2; // bright enough to bloom
    } else {
        float rawNDotL = dot(n, uSunDir);
        float nDotL = max(rawNDotL, 0.0);
        float shadow = nDotL > 0.0 ? SunShadow(vWorldPos, n, nDotL) : 0.0;
        // Light wraps softly round forms, as in a painting, instead of stopping hard at the terminator.
        float wrapped = clamp((rawNDotL + 0.3) / 1.3, 0.0, 1.0);
        float sun = wrapped * wrapped * mix(0.35, 1.0, shadow) * (nDotL > 0.0 ? 1.0 : 0.6);

        vec3 ambient = mix(uGroundAmbient, uSkyAmbient, n.y * 0.5 + 0.5);
        vec3 light = ambient + uSunColor * sun * mix(0.25, 1.0, shadow);
        // A soft rim of sky light on edges turned away from us.
        float rim = pow(1.0 - clamp(dot(n, -viewDir), 0.0, 1.0), 3.0);
        light += uSkyHorizon * rim * 0.35;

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

    oColor = vec4(color, uAlpha);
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

    oColor = vec4(sky, 1.0);
}
)";

// ---- The finish ----------------------------------------------------------------------------

constexpr const char* kFullscreenVS = R"(#version 460 core
out vec2 vUV;
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Ambient occlusion from the depth image: how much nearby geometry hides each point from the sky.
constexpr const char* kAoFS = R"(#version 460 core
in vec2 vUV;
out float oAo;
uniform sampler2D uDepth;
uniform mat4 uInvProj;
uniform float uProjScale; // pixels per metre at 1 m away
uniform vec2 uTexel;
uniform float uRadius;

vec3 ViewPos(vec2 uv)
{
    float d = texture(uDepth, uv).r;
    vec4 p = uInvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

void main()
{
    float d = texture(uDepth, vUV).r;
    if (d >= 1.0) { oAo = 1.0; return; }
    vec3 p = ViewPos(vUV);
    vec3 n = normalize(cross(ViewPos(vUV + vec2(uTexel.x, 0.0)) - p, ViewPos(vUV + vec2(0.0, uTexel.y)) - p));
    float spin = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
    float screenRadius = uRadius * uProjScale / max(-p.z, 0.1);
    screenRadius = min(screenRadius, 80.0);
    float occlusion = 0.0;
    const int kSamples = 12;
    for (int i = 0; i < kSamples; ++i) {
        float t = (float(i) + 0.5) / float(kSamples);
        float a = spin + t * 6.2831853 * 3.0;
        vec2 offset = vec2(cos(a), sin(a)) * t * screenRadius * uTexel;
        vec3 v = ViewPos(vUV + offset) - p;
        float vv = dot(v, v);
        float falloff = max(0.0, 1.0 - vv / (uRadius * uRadius * 4.0));
        occlusion += max(0.0, dot(v, n) - 0.02 * -p.z) / (vv + 0.01) * falloff;
    }
    oAo = clamp(1.0 - 1.6 * occlusion / float(kSamples), 0.0, 1.0);
}
)";

// Bloom, shrinking: four soft taps per pixel. The first step keeps only what's bright.
constexpr const char* kBloomDownFS = R"(#version 460 core
in vec2 vUV;
out vec3 oColor;
uniform sampler2D uSource;
uniform vec2 uTexel; // of the source
uniform float uThreshold; // < 0: no threshold
vec3 Bright(vec3 c)
{
    if (uThreshold < 0.0) return c;
    float b = max(c.r, max(c.g, c.b));
    float knee = uThreshold * 0.5;
    float soft = clamp(b - uThreshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 1e-4);
    return c * max(soft, b - uThreshold) / max(b, 1e-4);
}
void main()
{
    vec3 c = texture(uSource, vUV + uTexel * vec2(-1.0, -1.0)).rgb + texture(uSource, vUV + uTexel * vec2(1.0, -1.0)).rgb
           + texture(uSource, vUV + uTexel * vec2(-1.0, 1.0)).rgb + texture(uSource, vUV + uTexel * vec2(1.0, 1.0)).rgb;
    oColor = Bright(min(c * 0.25, vec3(60.0)));
}
)";

// Bloom, growing back: a soft tent of the smaller image, added on.
constexpr const char* kBloomUpFS = R"(#version 460 core
in vec2 vUV;
out vec3 oColor;
uniform sampler2D uSource;
uniform vec2 uTexel;
void main()
{
    vec3 c = texture(uSource, vUV).rgb * 4.0;
    c += (texture(uSource, vUV + vec2(uTexel.x, 0)).rgb + texture(uSource, vUV - vec2(uTexel.x, 0)).rgb
        + texture(uSource, vUV + vec2(0, uTexel.y)).rgb + texture(uSource, vUV - vec2(0, uTexel.y)).rgb) * 2.0;
    c += texture(uSource, vUV + uTexel).rgb + texture(uSource, vUV - uTexel).rgb
       + texture(uSource, vUV + vec2(uTexel.x, -uTexel.y)).rgb + texture(uSource, vUV + vec2(-uTexel.x, uTexel.y)).rgb;
    oColor = c / 16.0;
}
)";

// Everything together, for the display.
constexpr const char* kCompositeFS = R"(#version 460 core
in vec2 vUV;
out vec4 oColor;
uniform sampler2D uScene;
uniform sampler2D uDepth;
uniform sampler2D uAo;
uniform sampler2D uBloom;
uniform vec2 uTexel;
uniform float uExposure;
uniform float uProjA, uProjB; // to turn depth into distance
uniform int uOrtho;
uniform float uAoStrength, uBloomStrength, uOutline, uVignette, uSaturation, uContrast;
uniform vec3 uShadowTint, uHighlightTint;
uniform float uPixelScale; // outline width follows the screen size

float Distance(vec2 uv)
{
    float z = texture(uDepth, uv).r * 2.0 - 1.0;
    return uOrtho == 1 ? -(z - uProjB) / uProjA : uProjB / (z + uProjA);
}

void main()
{
    vec3 c = texture(uScene, vUV).rgb;
    float depth = texture(uDepth, vUV).r;
    float dist = Distance(vUV);

    if (uAoStrength > 0.0 && depth < 1.0) {
        // A small blur that doesn't spread across edges.
        float sum = 0.0, weight = 0.0;
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec2 o = vec2(x, y) * uTexel * 2.0;
                float w = 1.0 / (1.0 + abs(Distance(vUV + o) - dist) * 4.0);
                sum += texture(uAo, vUV + o).r * w;
                weight += w;
            }
        }
        float ao = sum / weight;
        c *= mix(1.0, ao, uAoStrength);
    }

    if (uOutline > 0.0 && depth < 1.0 && uOrtho == 0) {
        // Where something much further away is next door, this is the edge of a shape: ink it in softly.
        float edge = 0.0;
        vec2 o = uTexel * uPixelScale;
        float n0 = Distance(vUV + vec2(o.x, 0)), n1 = Distance(vUV - vec2(o.x, 0));
        float n2 = Distance(vUV + vec2(0, o.y)), n3 = Distance(vUV - vec2(0, o.y));
        float far = max(max(n0, n1), max(n2, n3));
        edge = smoothstep(0.025, 0.12, (far - dist) / dist);
        edge *= 1.0 - smoothstep(40.0, 140.0, dist); // the far distance stays soft
        c = mix(c, c * vec3(0.32, 0.27, 0.3), edge * uOutline);
    }

    c += texture(uBloom, vUV).rgb * uBloomStrength;
    c *= uExposure;

    // Grade: cool shadows, warm highlights, a little more colour.
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c *= mix(uShadowTint, uHighlightTint, smoothstep(0.05, 0.7, lum));
    c = max(mix(vec3(lum), c, uSaturation), 0.0);

    // ACES filmic tone mapping (Narkowicz), then gamma for the display.
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    c = pow(c, vec3(1.0 / 2.2));
    c = clamp((c - 0.5) * uContrast + 0.5, 0.0, 1.0);

    if (uVignette > 0.0) {
        vec2 q = vUV - 0.5;
        c *= 1.0 - uVignette * smoothstep(0.35, 0.95, length(q * vec2(1.1, 1.0)) * 1.25);
    }
    // A touch of noise so smooth gradients (the sky) don't band.
    c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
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
    m_aoShader = std::make_unique<Shader>(kFullscreenVS, kAoFS, "ambient occlusion");
    m_bloomDownShader = std::make_unique<Shader>(kFullscreenVS, kBloomDownFS, "bloom down");
    m_bloomUpShader = std::make_unique<Shader>(kFullscreenVS, kBloomUpFS, "bloom up");
    m_compositeShader = std::make_unique<Shader>(kFullscreenVS, kCompositeFS, "composite");
    GLint maxSamples = 4;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    m_samples = std::clamp(maxSamples, 1, 4);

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
    for (auto& t : m_targets) Release(*t);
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
    Targets& targets = TargetsFor(view.width, view.height);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.msaaFramebuffer);
    glViewport(0, 0, view.width, view.height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const glm::mat4 viewProj = view.projection * view.view;

    auto setCommon = [&](Shader& shader) {
        shader.Set("uSunDir", sunDir);
        shader.Set("uSunColor", lighting.sunColor);
        shader.Set("uSkyZenith", lighting.skyZenith);
        shader.Set("uSkyHorizon", lighting.skyHorizon);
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

    // The lights that reach nearest the camera (a light does nothing beyond its radius).
    std::vector<const PointLight*> lights;
    lights.reserve(lighting.pointLights.size());
    for (const PointLight& light : lighting.pointLights) lights.push_back(&light);
    const auto reach = [&](const PointLight* l) { return glm::distance(l->position, view.cameraPosition) - l->radius; };
    if (lights.size() > static_cast<std::size_t>(kMaxPointLights)) {
        std::partial_sort(lights.begin(), lights.begin() + kMaxPointLights, lights.end(),
            [&](const PointLight* a, const PointLight* b) { return reach(a) < reach(b); });
    }
    const int count = std::min(static_cast<int>(lights.size()), kMaxPointLights);
    scene.Set("uPointCount", count);
    for (int i = 0; i < count; ++i) {
        const PointLight& light = *lights[static_cast<size_t>(i)];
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

    // --- 3. The finish ------------------------------------------------------------------------
    glBlitNamedFramebuffer(targets.msaaFramebuffer, targets.framebuffer, 0, 0, view.width, view.height, 0, 0, view.width, view.height,
        GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    PostProcess(view, lighting, targets);
}

Renderer::Targets& Renderer::TargetsFor(int width, int height)
{
    for (auto& t : m_targets) {
        if (t->width == width && t->height == height) return *t;
    }
    if (m_targets.size() >= 4) { // sizes that are no longer used (the window was resized)
        Release(*m_targets.front());
        m_targets.erase(m_targets.begin());
    }
    auto t = std::make_unique<Targets>();
    t->width = width;
    t->height = height;
    t->samples = m_samples;

    glCreateRenderbuffers(1, &t->msaaColor);
    glNamedRenderbufferStorageMultisample(t->msaaColor, t->samples, GL_RGBA16F, width, height);
    glCreateRenderbuffers(1, &t->msaaDepth);
    glNamedRenderbufferStorageMultisample(t->msaaDepth, t->samples, GL_DEPTH_COMPONENT32F, width, height);
    glCreateFramebuffers(1, &t->msaaFramebuffer);
    glNamedFramebufferRenderbuffer(t->msaaFramebuffer, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t->msaaColor);
    glNamedFramebufferRenderbuffer(t->msaaFramebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t->msaaDepth);

    const auto texture = [](unsigned& id, GLenum format, int w, int h) {
        glCreateTextures(GL_TEXTURE_2D, 1, &id);
        glTextureStorage2D(id, 1, format, w, h);
        glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    texture(t->color, GL_RGBA16F, width, height);
    texture(t->depth, GL_DEPTH_COMPONENT32F, width, height);
    glTextureParameteri(t->depth, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(t->depth, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glCreateFramebuffers(1, &t->framebuffer);
    glNamedFramebufferTexture(t->framebuffer, GL_COLOR_ATTACHMENT0, t->color, 0);
    glNamedFramebufferTexture(t->framebuffer, GL_DEPTH_ATTACHMENT, t->depth, 0);

    texture(t->ao, GL_R8, std::max(1, width / 2), std::max(1, height / 2));
    glCreateFramebuffers(1, &t->aoFramebuffer);
    glNamedFramebufferTexture(t->aoFramebuffer, GL_COLOR_ATTACHMENT0, t->ao, 0);

    // Bloom: each level half the last, down to about 16 pixels.
    glm::ivec2 size(width / 2, height / 2);
    for (int level = 0; level < 6 && size.x >= 16 && size.y >= 16; ++level) {
        unsigned tex = 0, fb = 0;
        texture(tex, GL_R11F_G11F_B10F, size.x, size.y);
        glCreateFramebuffers(1, &fb);
        glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT0, tex, 0);
        t->bloom.push_back(tex);
        t->bloomFramebuffers.push_back(fb);
        t->bloomSizes.push_back(size);
        size /= 2;
    }
    if (glCheckNamedFramebufferStatus(t->msaaFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE ||
        glCheckNamedFramebufferStatus(t->framebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        MV_ERROR("Render images for {}x{} are incomplete", width, height);
    }
    MV_DEBUG("Render images for {}x{} ({}x anti-aliasing, {} bloom levels)", width, height, t->samples, t->bloom.size());
    m_targets.push_back(std::move(t));
    return *m_targets.back();
}

void Renderer::Release(Targets& t)
{
    const unsigned fbs[] = {t.msaaFramebuffer, t.framebuffer, t.aoFramebuffer};
    glDeleteFramebuffers(3, fbs);
    const unsigned rbs[] = {t.msaaColor, t.msaaDepth};
    glDeleteRenderbuffers(2, rbs);
    const unsigned texs[] = {t.color, t.depth, t.ao};
    glDeleteTextures(3, texs);
    if (!t.bloom.empty()) {
        glDeleteTextures(static_cast<GLsizei>(t.bloom.size()), t.bloom.data());
        glDeleteFramebuffers(static_cast<GLsizei>(t.bloomFramebuffers.size()), t.bloomFramebuffers.data());
    }
    t = {};
}

void Renderer::PostProcess(const RenderView& view, const SceneLighting& lighting, Targets& t)
{
    const SceneLighting::Grade& grade = lighting.grade;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindVertexArray(m_emptyVao);
    const glm::vec2 texel(1.0f / static_cast<float>(t.width), 1.0f / static_cast<float>(t.height));
    const bool ortho = view.projection[3][3] > 0.5f;

    // Ambient occlusion, at half size.
    const bool ao = view.ambientOcclusion && grade.ambientOcclusion > 0.0f && !ortho;
    if (ao) {
        glBindFramebuffer(GL_FRAMEBUFFER, t.aoFramebuffer);
        glViewport(0, 0, std::max(1, t.width / 2), std::max(1, t.height / 2));
        m_aoShader->Bind();
        m_aoShader->Set("uDepth", 0);
        m_aoShader->Set("uInvProj", glm::inverse(view.projection));
        m_aoShader->Set("uProjScale", view.projection[1][1] * 0.5f * static_cast<float>(t.height / 2));
        m_aoShader->Set("uTexel", texel * 2.0f);
        m_aoShader->Set("uRadius", 0.9f);
        glBindTextureUnit(0, t.depth);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    // Bloom: shrink, keeping the bright parts, then grow back adding each level on.
    const bool bloom = view.bloom && grade.bloom > 0.0f && !t.bloom.empty();
    if (bloom) {
        m_bloomDownShader->Bind();
        m_bloomDownShader->Set("uSource", 0);
        for (std::size_t i = 0; i < t.bloom.size(); ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, t.bloomFramebuffers[i]);
            glViewport(0, 0, t.bloomSizes[i].x, t.bloomSizes[i].y);
            const glm::ivec2 source = i == 0 ? glm::ivec2(t.width, t.height) : t.bloomSizes[i - 1];
            m_bloomDownShader->Set("uTexel", glm::vec2(1.0f) / glm::vec2(source));
            m_bloomDownShader->Set("uThreshold", i == 0 ? grade.bloomThreshold : -1.0f);
            glBindTextureUnit(0, i == 0 ? t.color : t.bloom[i - 1]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        m_bloomUpShader->Bind();
        m_bloomUpShader->Set("uSource", 0);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (std::size_t i = t.bloom.size() - 1; i > 0; --i) {
            glBindFramebuffer(GL_FRAMEBUFFER, t.bloomFramebuffers[i - 1]);
            glViewport(0, 0, t.bloomSizes[i - 1].x, t.bloomSizes[i - 1].y);
            m_bloomUpShader->Set("uTexel", glm::vec2(1.0f) / glm::vec2(t.bloomSizes[i]));
            glBindTextureUnit(0, t.bloom[i]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glDisable(GL_BLEND);
    }

    // Everything together, into the view's own framebuffer.
    glBindFramebuffer(GL_FRAMEBUFFER, view.framebuffer);
    glViewport(0, 0, view.width, view.height);
    Shader& c = *m_compositeShader;
    c.Bind();
    c.Set("uScene", 0);
    c.Set("uDepth", 1);
    c.Set("uAo", 2);
    c.Set("uBloom", 3);
    glBindTextureUnit(0, t.color);
    glBindTextureUnit(1, t.depth);
    glBindTextureUnit(2, t.ao);
    glBindTextureUnit(3, t.bloom.empty() ? t.color : t.bloom[0]);
    c.Set("uTexel", texel);
    c.Set("uExposure", lighting.exposure);
    c.Set("uProjA", view.projection[2][2]);
    c.Set("uProjB", view.projection[3][2]);
    c.Set("uOrtho", ortho ? 1 : 0);
    c.Set("uAoStrength", ao ? grade.ambientOcclusion : 0.0f);
    c.Set("uBloomStrength", bloom ? grade.bloom : 0.0f);
    c.Set("uOutline", view.outlines ? grade.outline : 0.0f);
    c.Set("uVignette", view.vignette ? grade.vignette : 0.0f);
    c.Set("uSaturation", grade.saturation);
    c.Set("uContrast", grade.contrast);
    c.Set("uShadowTint", grade.shadowTint);
    c.Set("uHighlightTint", grade.highlightTint);
    c.Set("uPixelScale", std::max(1.0f, static_cast<float>(t.height) / 1080.0f) * 1.5f);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

} // namespace mv
