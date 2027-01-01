#include "miravelle/engine/render/Renderer.h"

#include "shaders/DrapeShaders.h"
#include "shaders/GrassShaders.h"
#include "shaders/ParticleShaders.h"
#include "shaders/PostShaders.h"
#include "shaders/SceneShaders.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <string>
#include <vector>

// Draws the scene: shadows, sky, ground, grass and everything in it.
namespace mv {

namespace {

std::string WithHeader(const char* body)
{
    return std::string("#version 460 core\n") + kCommonFS + body;
}

// A vertex shader for things that may be draped cloth.
std::string WithDrape(const char* body)
{
    return std::string("#version 460 core\n") + kDrapeVS + body;
}

// How the next item's cloth hangs, if it's draped. `current` is what the shader was last told.
void SetDrape(Shader& shader, const DrawItem& item, const Drape*& current)
{
    const Drape* drape = item.drape.get();
    if (drape == current) return;
    if (!drape || !current) shader.Set("uDraped", drape ? 1 : 0);
    current = drape;
    if (!drape) return;
    shader.Set("uDrapeLeft", drape->legs[0]);
    shader.Set("uDrapeRight", drape->legs[1]);
    shader.Set("uDrapeHang", glm::vec3(drape->drift, drape->floor));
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

    m_sceneShader = std::make_unique<Shader>(WithDrape(kSceneVS), WithHeader(kSceneFS), "scene");
    m_shadowShader = std::make_unique<Shader>(WithDrape(kShadowVS), kShadowFS, "shadow");
    m_skyShader = std::make_unique<Shader>(kSkyVS, WithHeader(kSkyFS), "sky");
    m_aoShader = std::make_unique<Shader>(kFullscreenVS, kAoFS, "ambient occlusion");
    m_bloomDownShader = std::make_unique<Shader>(kFullscreenVS, kBloomDownFS, "bloom down");
    m_bloomUpShader = std::make_unique<Shader>(kFullscreenVS, kBloomUpFS, "bloom up");
    m_compositeShader = std::make_unique<Shader>(kFullscreenVS, kCompositeFS, "composite");
    m_shaftShader = std::make_unique<Shader>(kFullscreenVS, kShaftFS, "light shafts");
    m_particleShader = std::make_unique<Shader>(kParticleVS, WithHeader(kParticleFS), "particles");
    m_grassShader = std::make_unique<Shader>(kGrassVS, WithHeader(kSceneFS), "grass");

    // Particle instances: position and size, colour, then glow and softness (see Particle).
    glCreateVertexArrays(1, &m_particleVao);
    glCreateBuffers(1, &m_particleBuffer);
    m_particleCapacity = 1024;
    glNamedBufferData(m_particleBuffer, static_cast<GLsizeiptr>(m_particleCapacity * sizeof(float) * 13), nullptr, GL_STREAM_DRAW);
    glVertexArrayVertexBuffer(m_particleVao, 0, m_particleBuffer, 0, sizeof(float) * 13);
    glVertexArrayBindingDivisor(m_particleVao, 0, 1);
    for (GLuint a = 0; a < 4; ++a) {
        const GLuint offsets[] = {0, 4, 8, 10};
        glEnableVertexArrayAttrib(m_particleVao, a);
        glVertexArrayAttribFormat(m_particleVao, a, a == 2 ? 2 : (a == 3 ? 3 : 4), GL_FLOAT, GL_FALSE, offsets[a] * sizeof(float));
        glVertexArrayAttribBinding(m_particleVao, a, 0);
    }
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
    glDeleteVertexArrays(1, &m_particleVao);
    glDeleteBuffers(1, &m_particleBuffer);
    if (m_groundHeights) glDeleteTextures(1, &m_groundHeights);
}

void Renderer::SetGroundHeights(const std::vector<float>& heights, int width, int depth, glm::vec2 min, glm::vec2 max)
{
    if (m_groundHeights) glDeleteTextures(1, &m_groundHeights);
    m_groundHeights = 0;
    if (width <= 0 || depth <= 0 || heights.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(depth)) return;
    glCreateTextures(GL_TEXTURE_2D, 1, &m_groundHeights);
    glTextureStorage2D(m_groundHeights, 1, GL_R32F, width, depth);
    glTextureSubImage2D(m_groundHeights, 0, 0, 0, width, depth, GL_RED, GL_FLOAT, heights.data());
    glTextureParameteri(m_groundHeights, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(m_groundHeights, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_groundHeights, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(m_groundHeights, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    m_groundMin = min;
    m_groundMax = max;
}

void Renderer::SetGrassMap(unsigned texture, const glm::mat4& worldToMap)
{
    m_grassMap = texture;
    m_grassMapViewProj = worldToMap;
}

void Renderer::Render(const RenderView& view, const SceneLighting& lighting, const std::vector<DrawItem>& items,
    std::span<const Particle> particles)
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
    m_shadowShader->Set("uDraped", 0);
    const Drape* shadowDrape = nullptr;
    for (const DrawItem& item : items) {
        if (item.castsShadow && item.alpha >= 1.0f) {
            m_shadowShader->Set("uModel", item.transform);
            SetDrape(*m_shadowShader, item, shadowDrape);
            item.mesh->Draw(lightViewProj * item.transform);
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
        shader.Set("uSkyAmbient", lighting.skyAmbient);
        shader.Set("uFogDensity", lighting.fogDensity);
        shader.Set("uTime", lighting.time);
        // Portraits and maps, which have no haze, have no horizon either.
        shader.Set("uOcean", lighting.ocean && lighting.fogDensity > 0.0f ? 1 : 0);
        shader.Set("uSeaLevel", lighting.seaLevel);
        shader.Set("uSeaColor", lighting.seaColor);
        shader.Set("uCoastMin", lighting.coastMin);
        shader.Set("uCoastMax", lighting.coastMax);
        const int seaRocks = std::min(static_cast<int>(lighting.seaRocks.size()), kMaxSeaRocks);
        shader.Set("uSeaRockCount", seaRocks);
        for (int i = 0; i < seaRocks; ++i) shader.Set("uSeaRocks[" + std::to_string(i) + "]", lighting.seaRocks[static_cast<std::size_t>(i)]);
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
    scene.Set("uWetness", std::clamp(lighting.wetness, 0.0f, 1.0f));
    scene.Set("uTime", lighting.time);
    scene.Set("uLightViewProj", lightViewProj);
    scene.Set("uShadowTexel", 1.0f / static_cast<float>(kShadowMapSize));
    scene.Set("uShadowMap", 0);
    glBindTextureUnit(0, m_shadowTexture);
    scene.Set("uGroundHeights", 1);
    scene.Set("uHasGround", m_groundHeights ? 1 : 0);
    scene.Set("uGroundMin", m_groundMin);
    scene.Set("uGroundSize", m_groundMax - m_groundMin);
    if (m_groundHeights) glBindTextureUnit(1, m_groundHeights);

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
    bool character = false, ghost = false;
    scene.Set("uCharacter", 0);
    scene.Set("uGhost", 0);
    scene.Set("uDraped", 0);
    const Drape* sceneDrape = nullptr;
    const auto setMaterial = [&](const DrawItem& item) {
        if (item.character != character) {
            character = item.character;
            scene.Set("uCharacter", character ? 1 : 0);
        }
        if (item.ghost != ghost) {
            ghost = item.ghost;
            scene.Set("uGhost", ghost ? 1 : 0);
        }
        if (ghost) scene.Set("uGhostFeet", item.ghostFeet);
        SetDrape(scene, item, sceneDrape);
    };
    for (const DrawItem& item : items) {
        if (!item.visible || item.alpha < 1.0f) {
            continue;
        }
        setMaterial(item);
        scene.Set("uModel", item.transform);
        item.mesh->Draw(viewProj * item.transform);
    }

    // See-through items last, blended over the scene. They don't write depth, and are pulled
    // slightly toward the camera so ground markers never flicker into the terrain.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-2.0f, -4.0f);
    for (const DrawItem& item : items) {
        if (!item.visible || item.ghost || item.alpha >= 1.0f) {
            continue;
        }
        setMaterial(item);
        scene.Set("uModel", item.transform);
        scene.Set("uAlpha", item.alpha);
        item.mesh->Draw(viewProj * item.transform);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // Grass, grown around the camera.
    if (view.grass && m_grassMap && m_groundHeights) {
        constexpr int kGrid = 150;
        Shader& g = *m_grassShader;
        g.Bind();
        setCommon(g);
        g.Set("uViewProj", viewProj);
        g.Set("uSkyAmbient", lighting.skyAmbient);
        g.Set("uGroundAmbient", lighting.groundAmbient);
        g.Set("uFogDensity", lighting.fogDensity);
        g.Set("uWetness", 0.0f);
        g.Set("uTime", lighting.time);
        g.Set("uTimeVS", lighting.time);
        g.Set("uAlpha", 1.0f);
        g.Set("uLightViewProj", lightViewProj);
        g.Set("uShadowTexel", 1.0f / static_cast<float>(kShadowMapSize));
        g.Set("uShadowMap", 0);
        g.Set("uHasGround", 0);
        g.Set("uPointCount", 0);
        g.Set("uSpacing", 0.3f);
        g.Set("uGrid", kGrid);
        g.Set("uGroundHeightsVS", 1);
        g.Set("uGroundHeights", 1);
        g.Set("uGroundMinVS", m_groundMin);
        g.Set("uGroundSizeVS", m_groundMax - m_groundMin);
        g.Set("uGrassMap", 2);
        g.Set("uMapViewProj", m_grassMapViewProj);
        g.Set("uPush", view.grassPush);
        glBindTextureUnit(0, m_shadowTexture);
        glBindTextureUnit(1, m_groundHeights);
        glBindTextureUnit(2, m_grassMap);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(m_emptyVao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 15, kGrid * kGrid);
        glEnable(GL_CULL_FACE);
    }
    // The depth the finish works from is taken before any ghosts are drawn: no outlines or shading in corners for them.
    glBlitNamedFramebuffer(targets.msaaFramebuffer, targets.framebuffer, 0, 0, view.width, view.height, 0, 0, view.width, view.height,
        GL_DEPTH_BUFFER_BIT, GL_NEAREST);

    // Ghosts: twice over, first only leaving their depth behind, so that only their nearest surface is then blended.
    if (std::any_of(items.begin(), items.end(), [](const DrawItem& item) { return item.ghost; })) {
        scene.Bind();
        const auto drawGhosts = [&] {
            for (const DrawItem& item : items) {
                if (!item.visible || !item.ghost) continue;
                setMaterial(item);
                scene.Set("uModel", item.transform);
                scene.Set("uAlpha", item.alpha);
                item.mesh->Draw(viewProj * item.transform);
            }
        };
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        drawGhosts();
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
        drawGhosts();
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    DrawParticles(view, lighting, particles);

    // --- 3. The finish ------------------------------------------------------------------------
    glBlitNamedFramebuffer(targets.msaaFramebuffer, targets.framebuffer, 0, 0, view.width, view.height, 0, 0, view.width, view.height,
        GL_COLOR_BUFFER_BIT, GL_NEAREST);
    PostProcess(view, lighting, targets);
}

} // namespace mv
