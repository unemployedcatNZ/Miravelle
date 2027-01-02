#pragma once

#include "miravelle/engine/render/Shader.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <string_view>
#include <vector>

namespace mv {

// Immediate-mode 2D drawing for interface elements: rectangles with cut or round corners (and optional borders),
// pictures and text. Coordinates are window pixels with the origin at the top left.
// Calls between Begin and End are batched and drawn in order.
class Canvas {
public:
    explicit Canvas(unsigned framebuffer = 0);
    ~Canvas();

    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    void Begin(int screenWidth, int screenHeight);
    void End();

    // Corners are cut off square, like glass, by about `radius`. One of at least half the height makes round ends.
    void Rect(glm::vec2 min, glm::vec2 max, const glm::vec4& color, float radius = 0.0f, float borderWidth = 0.0f,
        const glm::vec4& borderColor = glm::vec4(0.0f));

    // Interpolate top to bottom (or left to right) in one quad.
    void Gradient(glm::vec2 min, glm::vec2 max, glm::vec4 from, glm::vec4 to, float radius = 0.0f, bool horizontal = false);

    void Line(glm::vec2 from, glm::vec2 to, float width, const glm::vec4& color);

    // A soft shadow under a rounded rectangle, fading out over `blur` pixels either side of its edge.
    void Shadow(glm::vec2 min, glm::vec2 max, const glm::vec4& color, float radius, float blur);

    // Draws a texture (RGBA) into a rectangle. For an image rendered by the Renderer, pass uvMin (0,1) and uvMax (1,0):
    // its rows run bottom to top. `radius` rounds the corners.
    void Image(glm::vec2 min, glm::vec2 max, unsigned texture, glm::vec2 uvMin = {0.0f, 0.0f}, glm::vec2 uvMax = {1.0f, 1.0f},
        const glm::vec4& tint = glm::vec4(1.0f), float radius = 0.0f);

    // A picture that lights up piece by piece: the texture's alpha says when (0 first, 1 last), and `progress` from 0 to 1
    // how far it's got. Pieces not yet lit are left dark.
    void Reveal(glm::vec2 min, glm::vec2 max, unsigned texture, glm::vec2 uvMin, glm::vec2 uvMax, float progress);

    // Draws one line of UTF-8 text with its top-left corner at `topLeft` (top = font ascent).
    // Returns the width drawn.
    float Text(const Font& font, glm::vec2 topLeft, std::string_view utf8, const glm::vec4& color);
    // Text with a soft outline in `haloColor`, for labels over busy backgrounds.
    float TextHalo(const Font& font, glm::vec2 topLeft, std::string_view utf8, const glm::vec4& color, const glm::vec4& haloColor,
        float haloPixels = 1.5f);
    // Text cut short with an ellipsis so it fits in `maxWidth`.
    float TextFit(const Font& font, glm::vec2 topLeft, std::string_view utf8, const glm::vec4& color, float maxWidth);

    // Restricts drawing to a rectangle (nested clips intersect). Pop restores the previous one.
    void PushClip(glm::vec2 min, glm::vec2 max);
    void PopClip();

private:
    struct Vertex {
        glm::vec2 position;
        glm::vec2 uv;          // atlas UV for text; local position from the centre for shapes
        glm::vec4 color;
        glm::vec4 borderColor;
        glm::vec4 shape;       // half width, half height, corner radius, border width; x < 0 means text
    };
    struct Clip {
        glm::vec2 min, max;
    };

    void Flush();
    void UseTexture(unsigned texture);
    void Quad(glm::vec2 min, glm::vec2 max, glm::vec2 uvMin, glm::vec2 uvMax, const glm::vec4& color, const glm::vec4& borderColor,
        const glm::vec4& shape);

    std::unique_ptr<Shader> m_shader;
    unsigned m_vao = 0;
    unsigned m_vbo = 0;
    std::size_t m_vboCapacity = 0;
    std::vector<Vertex> m_vertices;
    std::vector<Clip> m_clips;
    unsigned m_texture = 0;
    unsigned m_whiteTexture = 0;
    unsigned m_framebuffer;
    int m_width = 0;
    int m_height = 0;
};

} // namespace mv
