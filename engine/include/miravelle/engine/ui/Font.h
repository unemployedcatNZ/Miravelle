#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct stbtt_fontinfo;

namespace mv {

// A TrueType font baked into a GPU texture at one pixel size.
// Covers Latin-1 plus common typographic punctuation; anything else draws as '?'.
class Font {
public:
    struct Glyph {
        glm::vec2 uvMin, uvMax;         // in the atlas
        glm::vec2 offsetMin, offsetMax; // quad corners relative to the pen position on the baseline
        float advance = 0.0f;
    };

    // Returns null (and logs why) if the file can't be read or isn't a usable font.
    static std::unique_ptr<Font> Load(const std::string& path, float pixelHeight);
    ~Font();

    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    float PixelHeight() const { return m_pixelHeight; }
    float Ascent() const { return m_ascent; }   // baseline to top, positive
    float Descent() const { return m_descent; } // baseline to bottom, positive
    float LineHeight() const { return m_ascent + m_descent + m_lineGap; }

    // Width in pixels of a line of UTF-8 text.
    float Measure(std::string_view utf8) const;
    // Byte offset in `utf8` of the character boundary nearest to `x` pixels from the start.
    std::size_t OffsetAt(std::string_view utf8, float x) const;

    const Glyph& Find(std::uint32_t codepoint) const;
    float Kerning(std::uint32_t left, std::uint32_t right) const;
    unsigned Texture() const { return m_texture; }

    // Decodes one UTF-8 character starting at `i`, advancing `i`. Bad bytes decode as U+FFFD.
    static std::uint32_t NextCodepoint(std::string_view utf8, std::size_t& i);

private:
    Font() = default;

    std::vector<unsigned char> m_fileData;
    std::unique_ptr<::stbtt_fontinfo> m_info;
    float m_scale = 1.0f;
    float m_pixelHeight = 0.0f;
    float m_ascent = 0.0f;
    float m_descent = 0.0f;
    float m_lineGap = 0.0f;
    std::unordered_map<std::uint32_t, Glyph> m_glyphs;
    mutable std::unordered_map<std::uint64_t, float> m_kerningCache;
    Glyph m_fallback;
    unsigned m_texture = 0;
};

} // namespace mv
