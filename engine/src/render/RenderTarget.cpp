#include "miravelle/engine/render/RenderTarget.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>

namespace mv {

RenderTarget::~RenderTarget() { Release(); }

void RenderTarget::Release()
{
    if (m_framebuffer) glDeleteFramebuffers(1, &m_framebuffer);
    if (m_depth) glDeleteRenderbuffers(1, &m_depth);
    if (m_texture) glDeleteTextures(1, &m_texture);
    m_framebuffer = m_depth = m_texture = 0;
    m_width = m_height = 0;
}

void RenderTarget::Resize(int width, int height)
{
    if (width <= 0 || height <= 0 || (width == m_width && height == m_height)) {
        return;
    }
    Release();
    m_width = width;
    m_height = height;
    glCreateTextures(GL_TEXTURE_2D, 1, &m_texture);
    glTextureStorage2D(m_texture, 1, GL_RGBA8, width, height);
    glTextureParameteri(m_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(m_texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(m_texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glCreateRenderbuffers(1, &m_depth);
    glNamedRenderbufferStorage(m_depth, GL_DEPTH_COMPONENT24, width, height);
    glCreateFramebuffers(1, &m_framebuffer);
    glNamedFramebufferTexture(m_framebuffer, GL_COLOR_ATTACHMENT0, m_texture, 0);
    glNamedFramebufferRenderbuffer(m_framebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
    if (glCheckNamedFramebufferStatus(m_framebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        MV_ERROR("Render target framebuffer is incomplete");
    }
}

} // namespace mv
