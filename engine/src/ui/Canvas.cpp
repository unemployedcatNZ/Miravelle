#include "miravelle/engine/ui/Canvas.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace mv {

// The 2D drawing layer for the whole interface. Everything (panels, buttons, text, icons, shadows) is a quad, and
// quads are collected into one vertex list and drawn in as few draw calls as possible: a new batch only starts when
// the texture or the clip rectangle changes.
//
// One shader draws every kind of quad; the per-vertex `shape` value says which:
//   shape.x == -3   a picture lighting up piece by piece (color.r is how far it's got; see Reveal)
//   shape.x == -2   an image (shape.y its corner radius, shape.zw its half size; borderColor carries its UV range)
//   shape.x == -1   a glyph of text (the atlas holds coverage in its red channel)
//   shape.x >= 0    a rectangle with cut corners, or round ones if the radius reaches halfway: shape.xy its half size, z the corner radius, w the border width
//                   (or, when w is negative, a soft shadow blurred by -w pixels)
// Rectangles are drawn from their signed distance (negative inside, positive outside), which gives crisp anti-aliased
// edges and corners at any size with no textures at all.
namespace {

constexpr const char* kVS = R"(#version 460 core
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aBorderColor;
layout(location = 4) in vec4 aShape;
uniform vec2 uScreen;
out vec2 vUV;
out vec4 vColor;
out vec4 vBorderColor;
out vec4 vShape;
void main()
{
    vUV = aUV;
    vColor = aColor;
    vBorderColor = aBorderColor;
    vShape = aShape;
    // From pixels (0,0 top left) to GL's -1..1 with y up.
    gl_Position = vec4(aPosition.x / uScreen.x * 2.0 - 1.0, 1.0 - aPosition.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

constexpr const char* kFS = R"(#version 460 core
in vec2 vUV;
in vec4 vColor;
in vec4 vBorderColor;
in vec4 vShape;
uniform sampler2D uAtlas;
out vec4 oColor;

// How far outside a rectangle's edge: its corners round when `radius` is as big as they can be, otherwise cut at 45 degrees.
float Edge(vec2 p, vec2 halfSize, float radius)
{
    float most = min(halfSize.x, halfSize.y);
    p = abs(p);
    if (radius < most - 0.6) {
        vec2 q = p - halfSize;
        return max(max(q.x, q.y), (q.x + q.y + radius * 0.75) * 0.7071);
    }
    vec2 q = p - halfSize + most;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - most;
}

void main()
{
    if (vShape.x < -2.5) { // lighting up
        vec4 c = texture(uAtlas, vUV);
        float since = vColor.r * 1.12 - c.a; // a pane flares as it lights, then settles
        float lit = smoothstep(0.0, 0.05, since);
        float flare = lit * (1.0 - smoothstep(0.05, 0.16, since)) * (1.0 - smoothstep(0.97, 1.0, vColor.r));
        float grey = dot(c.rgb, vec3(0.3, 0.59, 0.11));
        oColor = vec4(mix(mix(vec3(grey), c.rgb, 0.35) * 0.13, c.rgb * (1.0 + 0.22 * flare), lit), vColor.a);
        return;
    }
    if (vShape.x < -1.5) { // image, with corners rounded by vShape.y (border colour holds its UV range)
        vec4 c = texture(uAtlas, vUV) * vColor;
        if (vShape.y > 0.0) {
            vec2 t = (vUV - vBorderColor.xy) / (vBorderColor.zw - vBorderColor.xy);
            vec2 hs = vShape.zw;
            float d = Edge((t - 0.5) * 2.0 * hs, hs, vShape.y);
            c.a *= clamp(0.5 - d, 0.0, 1.0);
        }
        oColor = c;
        return;
    }
    if (vShape.x < 0.0) { // text
        oColor = vec4(vColor.rgb, vColor.a * texture(uAtlas, vUV).r);
        return;
    }
    // A rectangle, anti-aliased by its signed distance.
    float d = Edge(vUV, vShape.xy, vShape.z);
    if (vShape.w < 0.0) { // soft shadow: blurred by -w pixels
        float blur = -vShape.w;
        oColor = vec4(vColor.rgb, vColor.a * (1.0 - smoothstep(-blur, blur, d)));
        return;
    }
    float fill = clamp(0.5 - d, 0.0, 1.0);
    vec4 color = vColor;
    if (vShape.w > 0.0) {
        float inside = clamp(0.5 - (d + vShape.w), 0.0, 1.0);
        color = mix(vBorderColor, vColor, inside);
    }
    oColor = vec4(color.rgb, color.a * fill);
}
)";

} // namespace

Canvas::Canvas(unsigned framebuffer) : m_framebuffer(framebuffer)
{
    m_shader = std::make_unique<Shader>(kVS, kFS, "canvas");

    glCreateBuffers(1, &m_vbo);
    glCreateVertexArrays(1, &m_vao);
    glVertexArrayVertexBuffer(m_vao, 0, m_vbo, 0, sizeof(Vertex));
    const auto attribute = [&](GLuint index, GLint size, std::size_t offset) {
        glEnableVertexArrayAttrib(m_vao, index);
        glVertexArrayAttribFormat(m_vao, index, size, GL_FLOAT, GL_FALSE, static_cast<GLuint>(offset));
        glVertexArrayAttribBinding(m_vao, index, 0);
    };
    attribute(0, 2, offsetof(Vertex, position));
    attribute(1, 2, offsetof(Vertex, uv));
    attribute(2, 4, offsetof(Vertex, color));
    attribute(3, 4, offsetof(Vertex, borderColor));
    attribute(4, 4, offsetof(Vertex, shape));

    // Shapes don't sample the atlas, but a texture must still be bound.
    const unsigned char white = 255;
    glCreateTextures(GL_TEXTURE_2D, 1, &m_whiteTexture);
    glTextureStorage2D(m_whiteTexture, 1, GL_R8, 1, 1);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(m_whiteTexture, 0, 0, 0, 1, 1, GL_RED, GL_UNSIGNED_BYTE, &white);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

Canvas::~Canvas()
{
    glDeleteBuffers(1, &m_vbo);
    glDeleteVertexArrays(1, &m_vao);
    glDeleteTextures(1, &m_whiteTexture);
}

void Canvas::Begin(int screenWidth, int screenHeight)
{
    m_width = screenWidth;
    m_height = screenHeight;
    m_vertices.clear();
    m_clips.clear();
    m_texture = m_whiteTexture;

    glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    glViewport(0, 0, screenWidth, screenHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Canvas::End()
{
    Flush();
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

// Draws everything queued so far in one call. The vertex buffer only grows (doubling), and is otherwise reused:
// invalidating it first tells the driver we don't need last frame's contents, so it needn't wait for the GPU to
// finish with them.
void Canvas::Flush()
{
    if (m_vertices.empty()) {
        return;
    }
    const std::size_t bytes = m_vertices.size() * sizeof(Vertex);
    if (bytes > m_vboCapacity) {
        m_vboCapacity = std::max(bytes, m_vboCapacity * 2);
        glNamedBufferData(m_vbo, static_cast<GLsizeiptr>(m_vboCapacity), nullptr, GL_STREAM_DRAW);
    } else {
        glInvalidateBufferData(m_vbo);
    }
    glNamedBufferSubData(m_vbo, 0, static_cast<GLsizeiptr>(bytes), m_vertices.data());

    if (m_clips.empty()) {
        glDisable(GL_SCISSOR_TEST);
    } else {
        // Clip rectangles are in UI pixels from the top; the scissor counts from the bottom of the window.
        const Clip& c = m_clips.back();
        glEnable(GL_SCISSOR_TEST);
        const int x = static_cast<int>(std::floor(c.min.x));
        const int y = static_cast<int>(std::floor(static_cast<float>(m_height) - c.max.y));
        glScissor(x, y, std::max(0, static_cast<int>(std::ceil(c.max.x)) - x),
            std::max(0, static_cast<int>(std::ceil(static_cast<float>(m_height) - c.min.y)) - y));
    }

    m_shader->Bind();
    m_shader->Set("uScreen", glm::vec2(static_cast<float>(m_width), static_cast<float>(m_height)));
    m_shader->Set("uAtlas", 0);
    glBindTextureUnit(0, m_texture);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_vertices.size()));
    m_vertices.clear();
}

// Switching texture ends the current batch, so it pays to draw things sharing a texture (all of one font's text) together.
void Canvas::UseTexture(unsigned texture)
{
    if (texture != m_texture) {
        Flush();
        m_texture = texture;
    }
}

void Canvas::Quad(glm::vec2 min, glm::vec2 max, glm::vec2 uvMin, glm::vec2 uvMax, const glm::vec4& color, const glm::vec4& borderColor,
    const glm::vec4& shape)
{
    const Vertex a{min, uvMin, color, borderColor, shape};
    const Vertex b{{max.x, min.y}, {uvMax.x, uvMin.y}, color, borderColor, shape};
    const Vertex c{max, uvMax, color, borderColor, shape};
    const Vertex d{{min.x, max.y}, {uvMin.x, uvMax.y}, color, borderColor, shape};
    m_vertices.insert(m_vertices.end(), {a, b, c, a, c, d});
}

void Canvas::Rect(glm::vec2 min, glm::vec2 max, const glm::vec4& color, float radius, float borderWidth, const glm::vec4& borderColor)
{
    if (max.x <= min.x || max.y <= min.y) {
        return;
    }
    // Shapes ignore the bound texture, so they can join any batch. The UVs run from -half to +half: each pixel's
    // position relative to the rectangle's centre, which is what the distance function wants.
    const glm::vec2 half = (max - min) * 0.5f;
    Quad(min, max, -half, half, color, borderColor, glm::vec4(half, radius, borderWidth));
}

void Canvas::Gradient(glm::vec2 min, glm::vec2 max, glm::vec4 from, glm::vec4 to, float radius, bool horizontal)
{
    if (max.x <= min.x || max.y <= min.y) return;
    const glm::vec2 half = (max - min) * 0.5f;
    const glm::vec4 shape(half, radius, 0.0f);
    const Vertex a{min, -half, from, {}, shape};
    const Vertex b{{max.x, min.y}, {half.x, -half.y}, horizontal ? to : from, {}, shape};
    const Vertex c{max, half, to, {}, shape};
    const Vertex d{{min.x, max.y}, {-half.x, half.y}, horizontal ? from : to, {}, shape};
    m_vertices.insert(m_vertices.end(), {a, b, c, a, c, d});
}

void Canvas::Line(glm::vec2 from, glm::vec2 to, float width, const glm::vec4& color)
{
    const float length = glm::distance(from, to);
    if (length < 0.001f || width <= 0.0f) return;
    const glm::vec2 axis = (to - from) / length;
    const glm::vec2 side = glm::vec2(-axis.y, axis.x) * (width * 0.5f);
    const glm::vec2 half(length * 0.5f, width * 0.5f);
    const glm::vec4 shape(half, 0.0f, 0.0f);
    const Vertex a{from - side, -half, color, {}, shape};
    const Vertex b{to - side, {half.x, -half.y}, color, {}, shape};
    const Vertex c{to + side, half, color, {}, shape};
    const Vertex d{from + side, {-half.x, half.y}, color, {}, shape};
    m_vertices.insert(m_vertices.end(), {a, b, c, a, c, d});
}

void Canvas::Shadow(glm::vec2 min, glm::vec2 max, const glm::vec4& color, float radius, float blur)
{
    if (max.x <= min.x || max.y <= min.y || blur <= 0.0f) {
        return;
    }
    // The quad is grown by the blur on every side, so the shadow can fade out beyond the shape's edge.
    const glm::vec2 half = (max - min) * 0.5f;
    const glm::vec2 outer = half + blur;
    Quad(min - blur, max + blur, -outer, outer, color, glm::vec4(0.0f), glm::vec4(half, radius, -blur));
}

void Canvas::Image(glm::vec2 min, glm::vec2 max, unsigned texture, glm::vec2 uvMin, glm::vec2 uvMax, const glm::vec4& tint, float radius)
{
    if (max.x <= min.x || max.y <= min.y) {
        return;
    }
    UseTexture(texture);
    const glm::vec2 half = (max - min) * 0.5f;
    Quad(min, max, uvMin, uvMax, tint, glm::vec4(uvMin, uvMax), glm::vec4(-2.0f, radius, half));
}

void Canvas::Reveal(glm::vec2 min, glm::vec2 max, unsigned texture, glm::vec2 uvMin, glm::vec2 uvMax, float progress)
{
    UseTexture(texture);
    Quad(min, max, uvMin, uvMax, {progress, 0.0f, 0.0f, 1.0f}, glm::vec4(0.0f), glm::vec4(-3.0f, 0.0f, 0.0f, 0.0f));
}

float Canvas::Text(const Font& font, glm::vec2 topLeft, std::string_view utf8, const glm::vec4& color)
{
    UseTexture(font.Texture());
    // Snap the baseline to a whole pixel so text stays sharp.
    glm::vec2 pen(std::round(topLeft.x), std::round(topLeft.y + font.Ascent()));
    const float startX = pen.x;
    std::uint32_t previous = 0;
    const glm::vec4 textShape(-1.0f, 0.0f, 0.0f, 0.0f);
    for (std::size_t i = 0; i < utf8.size();) {
        const std::uint32_t cp = Font::NextCodepoint(utf8, i);
        if (previous) {
            pen.x += font.Kerning(previous, cp);
        }
        const Font::Glyph& g = font.Find(cp);
        if (g.offsetMax.x > g.offsetMin.x) {
            Quad(pen + g.offsetMin, pen + g.offsetMax, g.uvMin, g.uvMax, color, color, textShape);
        }
        pen.x += g.advance;
        previous = cp;
    }
    return pen.x - startX;
}

// Text with a dark halo round it (for names over heads, readable against any background): the text drawn eight times
// nudged in each direction in the halo colour, then once on top.
float Canvas::TextHalo(const Font& font, glm::vec2 topLeft, std::string_view utf8, const glm::vec4& color, const glm::vec4& haloColor,
    float haloPixels)
{
    static constexpr glm::vec2 kOffsets[8] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
    const glm::vec4 halo(haloColor.r, haloColor.g, haloColor.b, haloColor.a * 0.55f);
    for (const glm::vec2& o : kOffsets) {
        Text(font, topLeft + o * haloPixels, utf8, halo);
    }
    return Text(font, topLeft, utf8, color);
}

// Text that must fit in `maxWidth`: if too long, cut it at a character boundary and end it with an ellipsis.
float Canvas::TextFit(const Font& font, glm::vec2 topLeft, std::string_view utf8, const glm::vec4& color, float maxWidth)
{
    if (font.Measure(utf8) <= maxWidth) {
        return Text(font, topLeft, utf8, color);
    }
    const std::string_view ellipsis = "\xE2\x80\xA6";
    const float room = maxWidth - font.Measure(ellipsis);
    const std::size_t cut = font.OffsetAt(utf8, std::max(0.0f, room));
    std::string shortened(utf8.substr(0, cut));
    while (!shortened.empty() && font.Measure(shortened) > room) {
        // Drop the last whole character (its lead byte and any continuation bytes).
        std::size_t n = shortened.size() - 1;
        while (n > 0 && (static_cast<unsigned char>(shortened[n]) & 0xC0) == 0x80) {
            --n;
        }
        shortened.resize(n);
    }
    shortened += ellipsis;
    return Text(font, topLeft, shortened, color);
}

// Clips nest: a new clip is the overlap of itself and the one it's inside, so a scrolling list inside a window can't
// draw outside either. Changing the clip ends the batch, since the scissor applies to a whole draw call.
void Canvas::PushClip(glm::vec2 min, glm::vec2 max)
{
    Flush();
    if (!m_clips.empty()) {
        min = glm::max(min, m_clips.back().min);
        max = glm::min(max, m_clips.back().max);
    }
    m_clips.push_back({min, max});
}

void Canvas::PopClip()
{
    Flush();
    if (!m_clips.empty()) {
        m_clips.pop_back();
    }
}

} // namespace mv
