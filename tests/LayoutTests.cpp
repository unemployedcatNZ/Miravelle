#include "TestFramework.h"
#include "ui/Layout.h"
#include "settings/GameSettings.h"

#include <chrono>
#include <filesystem>
#include <fstream>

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

MV_TEST("HUD positions follow available screen space and stay within the viewport")
{
    using namespace mv::ui;
    HudLayout layout;
    const glm::vec2 size(230, 340);
    layout.Move(Widget::Map, {1920, 1080}, {2400, -90}, size);
    layout.Move(Widget::Chat, {1920, 1080}, {740, 430}, {440, 220});
    HudGeometry hud;
    for (auto screen : {glm::vec2(800, 600), glm::vec2(1280, 720), glm::vec2(3440, 1440)}) {
        hud.Arrange(layout, screen, {422, 58}, 230, {440, 220}, {300, 74});
        MV_CHECK(hud[Widget::Actions].Intersect(hud[Widget::Menu]).Height() <= 0 ||
            hud[Widget::Actions].max.x <= hud[Widget::Menu].min.x);
        MV_CHECK(hud[Widget::Map].min.y == 8);
        MV_CHECK(hud[Widget::Map].max.x == screen.x - 8);
        MV_CHECK(hud[Widget::Chat].min == screen * .5f - glm::vec2(220, 110));
        for (auto b : hud.boxes) {
            MV_CHECK(b.min.x >= 8 && b.min.y >= 8);
            MV_CHECK(b.max.x <= screen.x - 8 && b.max.y <= screen.y - 8);
        }
    }
    auto draft = layout;
    draft.positions[Index(Widget::Map)].reset();
    MV_CHECK(draft.Place(Widget::Map, {1280, 720}, {20, 20}, size).min.x == 20);
    MV_CHECK(layout.Place(Widget::Map, {1280, 720}, {20, 20}, size).min.x == 1042);
}

MV_TEST("Settings round-trip layout overrides and ignore invalid positions")
{
    using namespace mv::ui;
    const auto path = std::filesystem::temp_directory_path() /
        ("miravelle-layout-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ini");
    mv::GameSettings settings;
    settings.layout.positions[Index(Widget::Bag)] = glm::vec2(.25f, 1);
    settings.layout.positions[Index(Widget::Player)] = glm::vec2(0, .5f);
    settings.Save(path.string());
    std::ofstream(path, std::ios::app) << "hud_chat = -1 0.2\nhud_map = nan 0\nhud_menu = 0 0 extra\nhud_target = 1.2 1\n";
    mv::GameSettings loaded;
    loaded.Load(path.string());
    std::filesystem::remove(path);
    MV_CHECK(loaded.layout.positions == settings.layout.positions);
}
