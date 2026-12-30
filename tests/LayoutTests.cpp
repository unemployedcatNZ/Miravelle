#include "TestFramework.h"
#include "ui/Layout.h"

namespace {
struct FixedFont {
    float Measure(std::string_view text) const
    {
        float width = 0;
        for (unsigned char c : text) if ((c & 0xc0) != 0x80) width += 1;
        return width;
    }
    std::size_t OffsetAt(std::string_view text, float width) const
    {
        for (std::size_t i = 0; i < text.size(); ++i) {
            if ((text[i] & 0xc0) != 0x80 && Measure(text.substr(0, i)) + 0.5f > width) return i;
        }
        return text.size();
    }
};
}

MV_TEST("Wrapping handles paragraphs, very narrow columns and whole UTF-8 code points")
{
    using mv::ui::WrapText;
    const FixedFont font;
    const std::vector<std::string> lines{"a b", "long", "word", "", "éééé", "é"};
    MV_CHECK(WrapText(font, "a b longword\r\n\nééééé", 4.8f) == lines);
    const std::vector<std::string> tiny{"é", "a"};
    MV_CHECK(WrapText(font, "éa", 0) == tiny);
    MV_CHECK(WrapText(font, "", 1).empty());
}

MV_TEST("Popup and scroll bounds stay inside the viewport after resize")
{
    using namespace mv::ui;
    for (const auto size : {glm::ivec2(800, 600), glm::ivec2(1280, 720), glm::ivec2(1920, 1080), glm::ivec2(3440, 1440)}) {
        const Viewport screen(size.x, size.y);
        const auto menu = screen.Place(screen.size, {150, 180}, 8);
        MV_CHECK(menu.max == screen.size - 8.0f);
        MV_CHECK(menu.Contains(menu.min));
        MV_CHECK(!menu.Contains(menu.max));
        ScrollArea area;
        area.Arrange(menu, 290);
        area.Move(500);
        MV_CHECK(area.offset == 110);
        area.Arrange(screen.Centre({600, 500}, 12), 290);
        MV_CHECK(area.offset == 0);
        MV_CHECK(!menu.Intersect({{}, menu.min}).Contains(menu.min));
    }
}
