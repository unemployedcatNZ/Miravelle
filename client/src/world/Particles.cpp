#include "Particles.h"

#include <algorithm>
#include <cmath>

namespace mv {

void Particles::Emit(const Spec& spec)
{
    if (m_live.size() >= kMaxParticles) m_live.erase(m_live.begin());
    m_live.push_back({spec, 0.0f, Random(0.0f, 100.0f)});
}

void Particles::Update(float dt, glm::vec3 wind)
{
    m_shown.clear();
    for (Live& p : m_live) {
        p.age += dt;
        Spec& s = p.spec;
        s.velocity.y -= s.gravity * dt;
        s.velocity *= std::exp(-s.drag * dt);
        glm::vec3 move = s.velocity;
        // Light things drift with the wind; anything with drag is light enough to be carried.
        if (s.drag > 0.0f) move += wind * std::min(1.0f, s.drag * 0.5f);
        if (s.flutter > 0.0f) {
            const float t = p.age + p.seed;
            move += glm::vec3(std::sin(t * 1.7f) + std::sin(t * 0.63f + 2.0f), std::sin(t * 1.1f + 1.0f) * 0.5f,
                        std::cos(t * 1.3f) + std::sin(t * 0.81f)) * (s.flutter * 0.5f);
        }
        s.position += move * dt;
    }
    std::erase_if(m_live, [](const Live& p) { return p.age >= p.spec.life; });

    m_shown.reserve(m_live.size());
    for (const Live& p : m_live) {
        const Spec& s = p.spec;
        const float t = p.age / s.life;
        Particle out;
        out.position = s.position;
        out.size = glm::mix(s.startSize, s.endSize, t);
        out.color = glm::mix(s.startColor, s.endColor, t);
        out.color.a *= std::min(1.0f, t / std::max(s.fadeIn, 0.001f));
        if (s.blink > 0.0f) out.color.a *= 1.0f - s.blink * (0.5f + 0.5f * std::sin((p.age + p.seed) * 2.3f));
        out.glow = s.glow;
        out.softness = s.softness;
        if (s.streak > 0.0f) out.streak = s.velocity * s.streak;
        if (out.color.a > 0.002f) m_shown.push_back(out);
    }
}

} // namespace mv
