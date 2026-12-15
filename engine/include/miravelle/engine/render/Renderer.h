#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Shader.h"

#include <glm/glm.hpp>

#include <memory>
#include <vector>

namespace mv {

struct PointLight {
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f};   // linear colour multiplied by intensity
    float radius = 10.0f;    // light fades to zero at this distance
};

// Everything that sets the mood of an area: sun, sky, ambient light, fog and local lights.
struct SceneLighting {
    glm::vec3 sunDirection{0.3f, 0.6f, 0.2f}; // points TOWARD the sun
    glm::vec3 sunColor{1.0f};
    glm::vec3 skyAmbient{0.3f};               // light from above
    glm::vec3 groundAmbient{0.1f};            // light bounced from below
    glm::vec3 skyZenith{0.2f, 0.3f, 0.5f};
    glm::vec3 skyHorizon{0.6f, 0.6f, 0.6f};   // also used as the fog colour
    float fogDensity = 0.004f;
    float exposure = 1.0f;

    // Shadows are rendered for a square area around this point (usually the player).
    glm::vec3 shadowCenter{0.0f};
    float shadowExtent = 120.0f;

    std::vector<PointLight> pointLights;      // up to Renderer::kMaxPointLights are used
    float time = 0.0f;                        // seconds, drives flicker of glowing surfaces
};

// One mesh placed in the world. Transforms must be rigid (rotation + translation) or uniformly scaled.
struct DrawItem {
    const Mesh* mesh = nullptr;
    glm::mat4 transform{1.0f};
    bool castsShadow = true;
    bool visible = true; // false = shadow only (e.g. your own body in first person)
    float alpha = 1.0f;  // below 1 = see-through, drawn after everything solid (no shadow)
};

struct RenderView {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::vec3 cameraPosition{0.0f};
    int width = 1;
    int height = 1;
    unsigned framebuffer = 0; // 0 = the window; otherwise an offscreen target
};

// Draws a lit 3D scene: shadow pass, sky, then all meshes with sun, ambient, point lights and fog.
class Renderer {
public:
    static constexpr int kMaxPointLights = 16;
    static constexpr int kShadowMapSize = 2048;

    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void Render(const RenderView& view, const SceneLighting& lighting, const std::vector<DrawItem>& items);

private:
    std::unique_ptr<Shader> m_sceneShader;
    std::unique_ptr<Shader> m_shadowShader;
    std::unique_ptr<Shader> m_skyShader;
    unsigned m_shadowTexture = 0;
    unsigned m_shadowFramebuffer = 0;
    unsigned m_emptyVao = 0; // for the full-screen sky triangle
};

} // namespace mv
