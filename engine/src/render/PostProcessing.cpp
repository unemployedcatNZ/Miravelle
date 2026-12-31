#include "miravelle/engine/render/Renderer.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>

#include <algorithm>

// What happens to the picture after it's drawn: shading in corners, glow, light shafts and colour.
namespace mv {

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
    texture(t->shafts, GL_R11F_G11F_B10F, std::max(1, width / 2), std::max(1, height / 2));
    glCreateFramebuffers(1, &t->shaftFramebuffer);
    glNamedFramebufferTexture(t->shaftFramebuffer, GL_COLOR_ATTACHMENT0, t->shafts, 0);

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
    const unsigned fbs[] = {t.msaaFramebuffer, t.framebuffer, t.aoFramebuffer, t.shaftFramebuffer};
    glDeleteFramebuffers(4, fbs);
    const unsigned rbs[] = {t.msaaColor, t.msaaDepth};
    glDeleteRenderbuffers(2, rbs);
    const unsigned texs[] = {t.color, t.depth, t.ao, t.shafts};
    glDeleteTextures(4, texs);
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
        m_aoShader->Set("uWideRadius", 3.5f);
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

    // Light shafts, at half size: only while the sun is up and somewhere near the view.
    float shaftStrength = 0.0f;
    if (view.lightShafts && grade.lightShafts > 0.0f && !ortho) {
        const glm::vec3 sunDir = glm::normalize(lighting.sunDirection);
        const glm::vec4 clip = view.projection * view.view * glm::vec4(view.cameraPosition + sunDir * 1000.0f, 1.0f);
        if (clip.w > 0.0f) {
            const glm::vec2 sunUV = glm::vec2(clip) / clip.w * 0.5f + 0.5f;
            // Fade as the sun leaves the screen, and as it sinks below the horizon.
            const glm::vec2 outside = glm::max(glm::abs(sunUV - 0.5f) - 0.5f, glm::vec2(0.0f));
            const float onScreen = 1.0f - glm::smoothstep(0.0f, 0.6f, glm::length(outside));
            const float up = glm::smoothstep(-0.02f, 0.12f, sunDir.y);
            shaftStrength = grade.lightShafts * onScreen * up;
            if (shaftStrength > 0.001f) {
                glBindFramebuffer(GL_FRAMEBUFFER, t.shaftFramebuffer);
                glViewport(0, 0, std::max(1, t.width / 2), std::max(1, t.height / 2));
                m_shaftShader->Bind();
                m_shaftShader->Set("uScene", 0);
                m_shaftShader->Set("uDepth", 1);
                m_shaftShader->Set("uSunUV", sunUV);
                m_shaftShader->Set("uAspect", static_cast<float>(t.width) / static_cast<float>(t.height));
                m_shaftShader->Set("uSunColor", lighting.sunColor);
                glBindTextureUnit(0, t.color);
                glBindTextureUnit(1, t.depth);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            } else {
                shaftStrength = 0.0f;
            }
        }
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
    c.Set("uShafts", 4);
    glBindTextureUnit(4, t.shafts);
    c.Set("uShaftStrength", shaftStrength);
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
