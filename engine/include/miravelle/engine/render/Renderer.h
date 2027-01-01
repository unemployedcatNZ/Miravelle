#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Shader.h"

#include <glm/glm.hpp>

#include <array>
#include <memory>
#include <span>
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
    // The ocean the land stands in, drawn out to the horizon in every direction (also past the last of the scene's own
    // water, which should lie at this height).
    bool ocean = false;
    float seaLevel = 0.0f;
    glm::vec3 seaColor{0.03f, 0.12f, 0.2f};
    // Where this scene's land lies (x, z). The ground heights may cover other lands that aren't drawn, and surf mustn't
    // break around those.
    glm::vec2 coastMin{-1e6f}, coastMax{1e6f};
    // Rocks standing in the sea that aren't part of the ground (x, z, radius), for surf to break round. Only the first
    // Renderer::kMaxSeaRocks are used.
    std::vector<glm::vec3> seaRocks;
    float wetness = 0.0f;                     // 0..1: rain darkens the ground and gives it a sheen

    // Shadows are rendered for a square area around this point (usually the player).
    glm::vec3 shadowCenter{0.0f};
    float shadowExtent = 120.0f;

    std::vector<PointLight> pointLights;      // up to Renderer::kMaxPointLights are used
    float time = 0.0f;                        // seconds, drives flicker of glowing surfaces

    // The painterly finish applied after the scene is drawn.
    struct Grade {
        float saturation = 1.12f;
        float contrast = 1.06f;
        glm::vec3 shadowTint{0.92f, 0.97f, 1.08f};    // shadows lean cool
        glm::vec3 highlightTint{1.05f, 1.0f, 0.93f};  // highlights lean warm
        float bloom = 0.22f;          // glow around bright things
        float bloomThreshold = 1.1f;  // how bright (before exposure) something must be to glow
        float ambientOcclusion = 0.75f;
        float lightShafts = 0.45f;    // rays of sunlight streaming past whatever stands in front of the sun
        float outline = 0.6f;         // soft dark edges where shapes meet the background
        float vignette = 0.28f;
    } grade;
};

// A soft, round, camera-facing speck: an ember, a wisp of mist, a leaf, a spark. Drawn after everything else,
// fogged like the scene, and never casting shadows.
struct Particle {
    glm::vec3 position{0.0f};
    float size = 0.2f;        // across, in metres
    glm::vec4 color{1.0f};    // linear rgb, and how opaque
    bool glow = false;        // true: added on as light (embers, sparks, fireflies); false: lit and blended (mist, dust, leaves)
    float softness = 0.5f;    // 0: a crisp dot; 1: a soft cloud that fades out from its middle
    glm::vec3 streak{0.0f};   // if not zero: drawn as a thin streak this long and this way (rain), `size` across
};

// How a skirt, coat or cloak hangs about the legs inside it, in the garment's own space (the origin between the hips, y
// up, +z forward): whatever of it is below the hips is pushed out to clear them, and everything above stays as it is.
struct Drape {
    std::array<glm::mat4, 2> legs{glm::mat4(0.0f), glm::mat4(0.0f)}; // columns: hip, knee, ankle, toes, each with the leg's thickness (radius) there
    glm::vec2 drift{0.0f};   // how far it's carried (x, z) for each metre it hangs: by a lean, or the wind of moving
    float floor = -1000.0f;  // it lies on this rather than sinking through
};

// One mesh placed in the world. Transforms must be rigid (rotation + translation) or uniformly scaled.
struct DrawItem {
    const Mesh* mesh = nullptr;
    glm::mat4 transform{1.0f};
    bool castsShadow = true;
    bool visible = true; // false = shadow only (e.g. your own body in first person)
    float alpha = 1.0f;  // below 1 = see-through, drawn after everything solid (no shadow)
    bool character = false;
    // A ghost: drawn with alpha below 1, as pale cold light, brightest round its edges, thinning away to nothing toward
    // the ground at `ghostFeet` (a height in the world). Only its nearest surface shows, never what's inside it.
    bool ghost = false;
    float ghostFeet = 0.0f;
    std::shared_ptr<const Drape> drape; // for cloth about a pair of legs; shared by everything one person has on
};

struct RenderView {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::vec3 cameraPosition{0.0f};
    int width = 1;
    int height = 1;
    unsigned framebuffer = 0; // 0 = the window; otherwise an offscreen target
    bool vignette = true;     // darken the corners (the main view only)
    bool outlines = true;
    bool ambientOcclusion = true;
    bool bloom = true;
    bool lightShafts = true;
    bool grass = false;          // grow grass around the camera (the main view only; see SetGrassMap)
    glm::vec3 grassPush{0.0f};   // where the player stands: the grass bends away from their feet
};

// Draws a lit 3D scene: a shadow pass, then sky and meshes (sun, ambient, point lights, fog) into a
// high-dynamic-range image, then the finish: ambient occlusion, bloom, soft outlines, colour grading,
// tone mapping and a vignette, into the view's framebuffer.
class Renderer {
public:
    static constexpr int kMaxPointLights = 16;
    static constexpr int kMaxSeaRocks = 12; // matches the shader
    static constexpr int kShadowMapSize = 2048;

    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void Render(const RenderView& view, const SceneLighting& lighting, const std::vector<DrawItem>& items,
        std::span<const Particle> particles = {});

    // The height of the ground over a rectangle of the world, row by row (x across, z down), so water can foam
    // where it runs shallow against a shore. Without it water shows no foam.
    void SetGroundHeights(const std::vector<float>& heights, int width, int depth, glm::vec2 min, glm::vec2 max);
    // Where grass grows and what colour it is: a picture of the land from straight above (the minimap's), and the
    // transform from the world onto it. Grass grows wherever that picture is green. Not owned; 0 for no grass.
    void SetGrassMap(unsigned texture, const glm::mat4& worldToMap);

private:
    // The images one view size needs. Kept per size, since the main view and the portrait differ.
    struct Targets {
        int width = 0, height = 0, samples = 0;
        unsigned msaaFramebuffer = 0, msaaColor = 0, msaaDepth = 0; // drawn into
        unsigned framebuffer = 0, color = 0, depth = 0;             // resolved, for the effects to read
        unsigned aoFramebuffer = 0, ao = 0;                         // half size
        unsigned shaftFramebuffer = 0, shafts = 0;                  // half size
        std::vector<unsigned> bloomFramebuffers, bloom;             // each half the size of the one before
        std::vector<glm::ivec2> bloomSizes;
    };
    Targets& TargetsFor(int width, int height);
    void Release(Targets& t);
    void PostProcess(const RenderView& view, const SceneLighting& lighting, Targets& t);

    std::vector<std::unique_ptr<Targets>> m_targets;
    int m_samples = 4;
    void DrawParticles(const RenderView& view, const SceneLighting& lighting, std::span<const Particle> particles);

    std::unique_ptr<Shader> m_particleShader, m_shaftShader, m_grassShader;
    unsigned m_grassMap = 0;
    glm::mat4 m_grassMapViewProj{1.0f};
    unsigned m_particleBuffer = 0, m_particleVao = 0;
    std::size_t m_particleCapacity = 0;
    unsigned m_groundHeights = 0;
    glm::vec2 m_groundMin{0.0f}, m_groundMax{1.0f};
    std::unique_ptr<Shader> m_aoShader, m_bloomDownShader, m_bloomUpShader, m_compositeShader;
    std::unique_ptr<Shader> m_sceneShader;
    std::unique_ptr<Shader> m_shadowShader;
    std::unique_ptr<Shader> m_skyShader;
    unsigned m_shadowTexture = 0;
    unsigned m_shadowFramebuffer = 0;
    unsigned m_emptyVao = 0; // for the full-screen sky triangle
};

} // namespace mv
