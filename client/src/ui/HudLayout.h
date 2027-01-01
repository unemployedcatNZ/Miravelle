#pragma once

#include "Layout.h"

#include <array>
#include <cmath>
#include <optional>

namespace mv::ui {

enum class Widget { Player, Target, Map, Quests, Chat, Actions, Experience, Menu, Bag, Skills, Character, Count };
inline constexpr std::size_t Index(Widget id) { return static_cast<std::size_t>(id); }
inline constexpr std::array<const char*, Index(Widget::Count)> kLayoutKeys{
    "player", "target", "map", "quests", "chat", "actions", "experience", "menu", "bag", "skills", "character"};
inline constexpr std::array<const char*, Index(Widget::Bag)> kHudLabels{
    "Player", "Target", "Map & clock", "Quests", "Chat", "Abilities", "Experience", "Menu"};

// Store fractions of the travel range, so a right-aligned item remains right-aligned
// after resizing. Missing entries use the responsive default arrangement.
struct HudLayout {
    std::array<std::optional<glm::vec2>, Index(Widget::Count)> positions{};
    static glm::vec2 Range(glm::vec2 screen, glm::vec2 size) { return glm::max(screen - size - 16.0f, glm::vec2(0)); }

    Bounds Place(Widget id, glm::vec2 screen, glm::vec2 origin, glm::vec2 size) const
    {
        const auto& pos = positions[Index(id)];
        const auto range = Range(screen, size);
        const auto at = glm::round(pos ? 8.0f + *pos * range : glm::clamp(origin, glm::vec2(8), range + 8.0f));
        return {at, at + size};
    }

    void Move(Widget id, glm::vec2 screen, glm::vec2 at, glm::vec2 size)
    {
        const auto range = glm::max(Range(screen, size), glm::vec2(1));
        positions[Index(id)] = glm::clamp((at - 8.0f) / range, 0.0f, 1.0f);
    }
};

struct HudGeometry {
    std::array<Bounds, kHudLabels.size()> boxes{};
    const Bounds& operator[](Widget id) const { return boxes[Index(id)]; }
    void Arrange(const HudLayout& layout, glm::vec2 screen, glm::vec2 menu, float map, glm::vec2 chat, glm::vec2 quests)
    {
        const auto put = [&](Widget id, glm::vec2 at, glm::vec2 size) {
            boxes[Index(id)] = layout.Place(id, screen, at, size);
        };
        const float w = screen.x, h = screen.y;
        const bool compact = w < 2 * (menu.x + 270);
        put(Widget::Player, {20, 18}, {282, 116});
        put(Widget::Target, {322, 18}, {282, 74});
        put(Widget::Map, {w - map - 18, 18}, {map, map + 110});
        put(Widget::Quests, {20, 146}, quests);
        put(Widget::Chat, {20, h - chat.y - (w < 1420 ? 166 : 86)}, chat);
        put(Widget::Actions, {(w - 478) / 2, h - (compact ? 158 : 134)}, {478, 72});
        put(Widget::Experience, {compact ? 20 : (w - 360) / 2, h - 50}, {std::clamp(w - menu.x - 54, 136.f, 360.f), 34});
        put(Widget::Menu, screen - menu - 18.0f, menu);
    }
};
} // namespace mv::ui
