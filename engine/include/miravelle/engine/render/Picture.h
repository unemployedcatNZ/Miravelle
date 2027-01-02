#pragma once

#include <glm/glm.hpp>

#include <string>

namespace mv {

// A picture from a PNG or JPEG file, ready to draw with Canvas::Image.
class Picture {
public:
    enum class Wrap { Clamp, Repeat };

    Picture() = default;
    ~Picture();
    Picture(Picture&& other) noexcept;
    Picture& operator=(Picture&& other) noexcept;

    // An empty picture (Texture() 0) if the file can't be read. With `alphaPath`, transparency comes from the brightness
    // of that second picture, which must be the same size.
    static Picture Load(const std::string& path, Wrap wrap = Wrap::Clamp, const std::string& alphaPath = {});

    unsigned Texture() const { return m_texture; }
    glm::vec2 Size() const { return m_size; }

private:
    unsigned m_texture = 0;
    glm::vec2 m_size{1.0f};
};

} // namespace mv
