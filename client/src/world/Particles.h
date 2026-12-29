#pragma once

#include "miravelle/engine/render/Renderer.h"

#include <glm/glm.hpp>

#include <random>
#include <vector>

namespace mv {

// Small things that drift about the world for a moment: embers off a fire, mist through the Dreadwood, fireflies at
// night, falling leaves, sparks from a spell, dust kicked up by running feet. Only for looks: nothing here is ever sent
// to the server or touches the game's rules, and every player sees their own.
class Particles {
public:
    // How one particle moves and changes over its life. Colour, size and opacity ease from their start to their end.
    struct Spec {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float life = 1.0f;          // seconds
        float startSize = 0.2f, endSize = 0.2f;
        glm::vec4 startColor{1.0f}, endColor{1.0f, 1.0f, 1.0f, 0.0f};
        float gravity = 0.0f;       // m/s^2 downward (negative rises, as heat does)
        float drag = 0.0f;          // how quickly it slows (per second)
        float flutter = 0.0f;       // a wandering sideways sway, in m/s (leaves, fireflies)
        float blink = 0.0f;         // how strongly it twinkles (fireflies)
        float fadeIn = 0.1f;        // share of its life spent appearing
        bool glow = false;
        float softness = 0.5f;
        float streak = 0.0f;        // if above 0: drawn stretched along its motion, this many seconds of it (rain)
    };

    void Emit(const Spec& spec);
    // Moves everything on, and forgets what has had its time. `wind` pushes what floats (in m/s).
    void Update(float dt, glm::vec3 wind);
    void Clear() { m_live.clear(); }

    // What to draw this frame.
    const std::vector<Particle>& Shown() const { return m_shown; }
    std::size_t Count() const { return m_live.size(); }

    // Random numbers for the emitters, so each call site needn't keep its own.
    float Random(float a, float b) { return std::uniform_real_distribution<float>(a, b)(m_random); }

    // More than this many and the oldest go first: an upper bound on what particles can cost.
    static constexpr std::size_t kMaxParticles = 6000;

private:
    struct Live {
        Spec spec;
        float age = 0.0f;
        float seed = 0.0f;
    };
    std::vector<Live> m_live;
    std::vector<Particle> m_shown;
    std::mt19937 m_random{20240613u};
};

} // namespace mv
