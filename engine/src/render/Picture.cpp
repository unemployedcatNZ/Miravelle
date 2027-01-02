#include "miravelle/engine/render/Picture.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace mv {

Picture::~Picture()
{
    if (m_texture) glDeleteTextures(1, &m_texture);
}

Picture::Picture(Picture&& other) noexcept
    : m_texture(std::exchange(other.m_texture, 0u)), m_size(other.m_size)
{
}

Picture& Picture::operator=(Picture&& other) noexcept
{
    std::swap(m_texture, other.m_texture);
    std::swap(m_size, other.m_size);
    return *this;
}

Picture Picture::Load(const std::string& path, Wrap wrap, const std::string& alphaPath)
{
    using Pixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;
    Picture picture;
    int w = 0, h = 0;
    const Pixels pixels(stbi_load(path.c_str(), &w, &h, nullptr, 4), &stbi_image_free);
    if (!pixels) {
        MV_ERROR("Can't read the picture {}: {}", path, stbi_failure_reason());
        return picture;
    }
    if (!alphaPath.empty()) {
        int aw = 0, ah = 0;
        const Pixels alpha(stbi_load(alphaPath.c_str(), &aw, &ah, nullptr, 1), &stbi_image_free);
        if (!alpha || aw != w || ah != h) {
            MV_ERROR("Can't use {} with {}", alphaPath, path);
            return picture;
        }
        for (std::size_t i = 0; i < static_cast<std::size_t>(w) * static_cast<std::size_t>(h); ++i) pixels.get()[i * 4 + 3] = alpha.get()[i];
    }
    picture.m_size = {w, h};
    glCreateTextures(GL_TEXTURE_2D, 1, &picture.m_texture);
    const int levels = 1 + static_cast<int>(std::floor(std::log2(static_cast<float>(std::max(w, h)))));
    glTextureStorage2D(picture.m_texture, levels, GL_RGBA8, w, h);
    glTextureSubImage2D(picture.m_texture, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.get());
    glGenerateTextureMipmap(picture.m_texture);
    glTextureParameteri(picture.m_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(picture.m_texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameterf(picture.m_texture, GL_TEXTURE_LOD_BIAS, -0.6f); // small icons stay crisp
    const GLint edge = wrap == Wrap::Repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTextureParameteri(picture.m_texture, GL_TEXTURE_WRAP_S, edge);
    glTextureParameteri(picture.m_texture, GL_TEXTURE_WRAP_T, edge);
    return picture;
}

} // namespace mv
