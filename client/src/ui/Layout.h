#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace mv::ui {

// Sizes are in framebuffer pixels, as are pointer coordinates and font metrics.
struct Bounds {
    glm::vec2 min{}, max{};
    float Height() const { return max.y - min.y; }
    bool Contains(glm::vec2 p) const { return p.x >= min.x && p.x < max.x && p.y >= min.y && p.y < max.y; }
    Bounds Intersect(Bounds other) const { return {glm::max(min, other.min), glm::min(max, other.max)}; }
};

struct Viewport {
    glm::vec2 size;
    explicit Viewport(int width, int height) : size(width, height) {}

    float Scale(float designHeight = 820.0f, float margin = 0.0f) const
    {
        return std::clamp(std::min(size.x / 1300.0f, (size.y - 2 * margin) / designHeight), 0.5f, 2.5f);
    }

    Bounds Place(glm::vec2 origin, glm::vec2 extent, float margin) const
    {
        const glm::vec2 inset = glm::min(size * 0.5f, glm::vec2(margin));
        extent = glm::min(extent, size - 2.0f * inset);
        const auto start = glm::clamp(origin, inset, glm::max(inset, size - inset - extent));
        return {start, start + extent};
    }

    Bounds Centre(glm::vec2 extent, float margin) const { return Place((size - extent) * 0.5f, extent, margin); }
};

struct ScrollArea {
    Bounds view;
    float offset = 0, limit = 0;
    void Move(float pixels) { offset = std::clamp(offset + pixels, 0.0f, limit); }
    void Arrange(Bounds bounds, float contentHeight)
    {
        view = bounds;
        limit = std::max(0.0f, contentHeight - view.Height());
        Move(0);
    }
    Bounds Thumb(float scale) const
    {
        if (limit <= 0) return {};
        const float height = view.Height();
        const float length = std::min(height, std::max(20 * scale, height * height / (height + limit)));
        const float y = view.min.y + (height - length) * offset / limit;
        return {{view.max.x - 7 * scale, y}, {view.max.x - 3 * scale, y + length}};
    }
};

// OffsetAt returns the nearest caret, which can be just past the available width.
// Back up to a whole glyph, prefer word breaks, and always consume at least one
// code point even when a single glyph is wider than the column.
template<class Metrics>
std::vector<std::string> WrapText(const Metrics& font, std::string_view text, float width)
{
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    const auto continuation = [](char c) { return (static_cast<unsigned char>(c) & 0xc0) == 0x80; };
    for (;;) {
        const auto newline = text.find('\n');
        auto paragraph = text.substr(0, newline);
        if (paragraph.ends_with('\r')) paragraph.remove_suffix(1);
        if (paragraph.empty()) lines.emplace_back();
        while (!paragraph.empty()) {
            auto cut = font.OffsetAt(paragraph, std::max(width, 0.0f));
            while (cut && font.Measure(paragraph.substr(0, cut)) > width) {
                --cut;
                while (cut && continuation(paragraph[cut])) --cut;
            }
            if (!cut) {
                ++cut;
                while (cut < paragraph.size() && continuation(paragraph[cut])) ++cut;
            } else if (cut < paragraph.size()) {
                const auto space = paragraph.find_last_of(" \t", cut);
                if (space != std::string_view::npos && space > 0) cut = space;
            }
            lines.emplace_back(paragraph.substr(0, cut));
            paragraph.remove_prefix(cut);
            while (paragraph.starts_with(' ') || paragraph.starts_with('\t')) paragraph.remove_prefix(1);
        }
        if (newline == std::string_view::npos) break;
        text.remove_prefix(newline + 1);
    }
    return lines;
}

} // namespace mv::ui
