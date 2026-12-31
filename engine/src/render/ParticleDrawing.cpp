#include "miravelle/engine/render/Renderer.h"

#include <glad/glad.h>

#include <algorithm>
#include <vector>

// Draws the particles, soft where they meet solid things.
namespace mv {

void Renderer::DrawParticles(const RenderView& view, const SceneLighting& lighting, std::span<const Particle> particles)
{
    if (particles.empty()) return;
    // Blended ones furthest first, so nearer ones lie over them; then the glowing ones, whose order doesn't matter.
    std::vector<const Particle*> blended, glowing;
    for (const Particle& p : particles) (p.glow ? glowing : blended).push_back(&p);
    const auto far = [&](const Particle* a, const Particle* b) {
        return glm::distance(a->position, view.cameraPosition) > glm::distance(b->position, view.cameraPosition);
    };
    std::sort(blended.begin(), blended.end(), far);
    std::vector<float> data;
    data.reserve(particles.size() * 13);
    for (const auto* list : {&blended, &glowing}) {
        for (const Particle* p : *list) {
            data.insert(data.end(), {p->position.x, p->position.y, p->position.z, p->size, p->color.r, p->color.g, p->color.b, p->color.a,
                                        p->glow ? 1.0f : 0.0f, std::clamp(p->softness, 0.0f, 1.0f), p->streak.x, p->streak.y, p->streak.z});
        }
    }
    if (particles.size() > m_particleCapacity) {
        m_particleCapacity = particles.size() * 2;
        glNamedBufferData(m_particleBuffer, static_cast<GLsizeiptr>(m_particleCapacity * sizeof(float) * 13), nullptr, GL_STREAM_DRAW);
    }
    glNamedBufferSubData(m_particleBuffer, 0, static_cast<GLsizeiptr>(data.size() * sizeof(float)), data.data());

    Shader& s = *m_particleShader;
    s.Bind();
    s.Set("uViewProj", view.projection * view.view);
    s.Set("uRight", glm::vec3(view.view[0][0], view.view[1][0], view.view[2][0]));
    s.Set("uUp", glm::vec3(view.view[0][1], view.view[1][1], view.view[2][1]));
    s.Set("uCameraPos", view.cameraPosition);
    s.Set("uSunDir", glm::normalize(lighting.sunDirection));
    s.Set("uSunColor", lighting.sunColor);
    s.Set("uSkyHorizon", lighting.skyHorizon);
    s.Set("uSkyZenith", lighting.skyZenith);
    s.Set("uSkyAmbient", lighting.skyAmbient);
    s.Set("uFogDensity", lighting.fogDensity);
    glBindVertexArray(m_particleVao);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    if (!blended.empty()) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArraysInstancedBaseInstance(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(blended.size()), 0);
    }
    if (!glowing.empty()) {
        glBlendFunc(GL_ONE, GL_ONE);
        glDrawArraysInstancedBaseInstance(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(glowing.size()), static_cast<GLuint>(blended.size()));
    }
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace mv
