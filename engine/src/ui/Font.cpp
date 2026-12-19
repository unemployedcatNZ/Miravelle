#include "miravelle/engine/ui/Font.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STB_RECT_PACK_IMPLEMENTATION
#include <stb_rect_pack.h>
#include <stb_truetype.h>

#include <cmath>
#include <fstream>
#include <iterator>

namespace mv {

namespace {

struct Range {
    int first;
    int count;
};

// Printable ASCII, Latin-1, and the punctuation that shows up in real text.
constexpr Range kRanges[] = {
    {0x20, 0x5F},   // ASCII
    {0xA0, 0x60},   // Latin-1 supplement
    {0x2013, 0x02}, // en and em dash
    {0x2018, 0x06}, // curly quotes
    {0x2022, 0x01}, // bullet
    {0x2026, 0x01}, // ellipsis
    {0x2212, 0x01}, // minus sign
};

} // namespace

// Decodes the UTF-8 character starting at s[i] and moves i past it. The lead byte gives the length and the top bits of
// the code point; each following byte (10xxxxxx) adds six more bits. Anything malformed (a stray continuation byte, a
// sequence cut short) becomes U+FFFD, the replacement character, and decoding carries on: bad text shows a box
// rather than garbling the rest of the line or reading past its end.
std::uint32_t Font::NextCodepoint(std::string_view s, std::size_t& i)
{
    const auto byte = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char c = byte(i);
    int length = 1;
    std::uint32_t cp = c;
    if (c >= 0xF0) { length = 4; cp = c & 0x07u; }
    else if (c >= 0xE0) { length = 3; cp = c & 0x0Fu; }
    else if (c >= 0xC0) { length = 2; cp = c & 0x1Fu; }
    else if (c >= 0x80) { ++i; return 0xFFFD; }
    if (i + static_cast<std::size_t>(length) > s.size()) {
        i = s.size();
        return 0xFFFD;
    }
    for (int k = 1; k < length; ++k) {
        const unsigned char next = byte(i + static_cast<std::size_t>(k));
        if ((next & 0xC0) != 0x80) {
            i += static_cast<std::size_t>(k);
            return 0xFFFD;
        }
        cp = (cp << 6) | (next & 0x3Fu);
    }
    i += static_cast<std::size_t>(length);
    return cp;
}

// Loads a TrueType font at one size and bakes its characters into an atlas: a single greyscale texture holding every
// glyph, so a whole line of text draws as quads sampling one texture. Each Font is one size; the UI loads the sizes
// it needs.
std::unique_ptr<Font> Font::Load(const std::string& path, float pixelHeight)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        MV_ERROR("Font not found: {}", path);
        return nullptr;
    }
    std::unique_ptr<Font> font(new Font());
    font->m_fileData.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    font->m_info = std::make_unique<stbtt_fontinfo>();
    const unsigned char* data = font->m_fileData.data();
    if (font->m_fileData.empty() || !stbtt_InitFont(font->m_info.get(), data, stbtt_GetFontOffsetForIndex(data, 0))) {
        MV_ERROR("Not a usable TrueType font: {}", path);
        return nullptr;
    }

    // The font's vertical measurements, from its own units into pixels at this size (descent is negative in the file).
    font->m_pixelHeight = pixelHeight;
    font->m_scale = stbtt_ScaleForPixelHeight(font->m_info.get(), pixelHeight);
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(font->m_info.get(), &ascent, &descent, &lineGap);
    font->m_ascent = static_cast<float>(ascent) * font->m_scale;
    font->m_descent = static_cast<float>(-descent) * font->m_scale;
    font->m_lineGap = static_cast<float>(lineGap) * font->m_scale;

    // Small text gets oversampled for crisp edges at fractional positions.
    const unsigned oversample = pixelHeight <= 36.0f ? 2u : 1u;
    std::vector<stbtt_packedchar> packed;
    std::vector<stbtt_pack_range> ranges;
    int total = 0;
    for (const Range& r : kRanges) {
        total += r.count;
    }
    packed.resize(static_cast<std::size_t>(total));

    // Pack the glyphs into the smallest square atlas they fit in: try 256 x 256 and double until they do.
    int atlasSize = 256;
    std::vector<unsigned char> pixels;
    bool ok = false;
    while (!ok && atlasSize <= 4096) {
        pixels.assign(static_cast<std::size_t>(atlasSize) * static_cast<std::size_t>(atlasSize), 0);
        stbtt_pack_context pack;
        if (!stbtt_PackBegin(&pack, pixels.data(), atlasSize, atlasSize, 0, 1, nullptr)) {
            break;
        }
        stbtt_PackSetOversampling(&pack, oversample, oversample);
        ranges.clear();
        int offset = 0;
        for (const Range& r : kRanges) {
            stbtt_pack_range range{};
            range.font_size = pixelHeight;
            range.first_unicode_codepoint_in_range = r.first;
            range.num_chars = r.count;
            range.chardata_for_range = packed.data() + offset;
            ranges.push_back(range);
            offset += r.count;
        }
        ok = stbtt_PackFontRanges(&pack, data, 0, ranges.data(), static_cast<int>(ranges.size())) != 0;
        stbtt_PackEnd(&pack);
        if (!ok) {
            atlasSize *= 2;
        }
    }
    if (!ok) {
        MV_ERROR("Font atlas too large: {} at {} px", path, pixelHeight);
        return nullptr;
    }

    // For each character: where it is in the atlas (as texture coordinates, 0 to 1), how it sits against the pen
    // position, and how far to move the pen after it. A character the font lacks draws as '?'.
    const float inv = 1.0f / static_cast<float>(atlasSize);
    int offset = 0;
    for (const Range& r : kRanges) {
        for (int k = 0; k < r.count; ++k) {
            const stbtt_packedchar& pc = packed[static_cast<std::size_t>(offset + k)];
            Glyph g;
            g.uvMin = glm::vec2(pc.x0, pc.y0) * inv;
            g.uvMax = glm::vec2(pc.x1, pc.y1) * inv;
            g.offsetMin = {pc.xoff, pc.yoff};
            g.offsetMax = {pc.xoff2, pc.yoff2};
            g.advance = pc.xadvance;
            font->m_glyphs[static_cast<std::uint32_t>(r.first + k)] = g;
        }
        offset += r.count;
    }
    font->m_fallback = font->m_glyphs['?'];

    // One byte a pixel (coverage only; the colour comes from the draw), so rows aren't 4-byte aligned: unpack
    // alignment goes to 1 for the upload and back to GL's default after.
    glCreateTextures(GL_TEXTURE_2D, 1, &font->m_texture);
    glTextureStorage2D(font->m_texture, 1, GL_R8, atlasSize, atlasSize);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(font->m_texture, 0, 0, 0, atlasSize, atlasSize, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTextureParameteri(font->m_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(font->m_texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(font->m_texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(font->m_texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    MV_DEBUG("Font {} at {:.0f} px: {}x{} atlas", path, pixelHeight, atlasSize, atlasSize);
    return font;
}

Font::~Font()
{
    if (m_texture) {
        glDeleteTextures(1, &m_texture);
    }
}

const Font::Glyph& Font::Find(std::uint32_t codepoint) const
{
    const auto it = m_glyphs.find(codepoint);
    return it != m_glyphs.end() ? it->second : m_fallback;
}

// Kerning: how much closer (or further) a particular pair sits, like "AV". Looking it up in the font is slow, and text is
// measured every frame, so each pair is cached the first time it's asked for.
float Font::Kerning(std::uint32_t left, std::uint32_t right) const
{
    const std::uint64_t key = (static_cast<std::uint64_t>(left) << 32) | right;
    if (const auto it = m_kerningCache.find(key); it != m_kerningCache.end()) {
        return it->second;
    }
    const float k = static_cast<float>(stbtt_GetCodepointKernAdvance(m_info.get(), static_cast<int>(left), static_cast<int>(right))) * m_scale;
    m_kerningCache.emplace(key, k);
    return k;
}

float Font::Measure(std::string_view utf8) const
{
    float width = 0.0f;
    std::uint32_t previous = 0;
    for (std::size_t i = 0; i < utf8.size();) {
        const std::uint32_t cp = NextCodepoint(utf8, i);
        if (previous) {
            width += Kerning(previous, cp);
        }
        width += Find(cp).advance;
        previous = cp;
    }
    return width;
}

// Which byte offset in the text a click at `x` pixels lands on, for placing the caret in a text box: past the middle of
// a character counts as after it.
std::size_t Font::OffsetAt(std::string_view utf8, float x) const
{
    float pen = 0.0f;
    std::uint32_t previous = 0;
    for (std::size_t i = 0; i < utf8.size();) {
        const std::size_t start = i;
        const std::uint32_t cp = NextCodepoint(utf8, i);
        const float advance = Find(cp).advance + (previous ? Kerning(previous, cp) : 0.0f);
        if (x < pen + advance * 0.5f) {
            return start;
        }
        pen += advance;
        previous = cp;
    }
    return utf8.size();
}

} // namespace mv
