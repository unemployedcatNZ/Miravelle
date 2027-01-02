#include "miravelle/shared/game/Market.h"
#include "CharacterWindow.h"

#include "Icons.h"
#include "Layout.h"
#include "miravelle/shared/game/Combat.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <format>

namespace mv {

using namespace ui;

namespace {

constexpr float kSlot = 52.0f;
constexpr float kGearWidth = 296.0f; // the left side: what you wear. The right side has the stats.

// Where each slot sits around the figure: x is a column (0 left, 1 right), y a row.
glm::vec2 SlotPlace(EquipSlot slot)
{
    switch (slot) {
    case EquipSlot::Head: return {0, 0};
    case EquipSlot::Chest: return {0, 1};
    case EquipSlot::Legs: return {0, 2};
    case EquipSlot::Feet: return {0, 3};
    case EquipSlot::MainHand: return {1, 0};
    case EquipSlot::OffHand: return {1, 1};
    case EquipSlot::Hands: return {1, 2};
    case EquipSlot::Back: return {1, 3};
    case EquipSlot::Count: break;
    }
    return {1, 3};
}

} // namespace

CharacterWindow::CharacterWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Character", {590.0f, 600.0f}, kRuby, "menu_character")
{
}

bool CharacterWindow::HandleDrag(const SDL_Event& event, glm::vec2 mouse)
{
    if (!m_open) {
        m_dragging = false;
        return false;
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_LEFT && Inside(mouse, m_portraitMin, m_portraitMax)) {
            m_dragging = true;
            m_dragX = mouse.x;
            return true;
        }
        return false;
    case SDL_EVENT_MOUSE_MOTION:
        if (m_dragging) {
            m_yaw += (mouse.x - m_dragX) * 0.012f;
            m_dragX = mouse.x;
            return true;
        }
        return false;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (m_dragging && event.button.button == SDL_BUTTON_LEFT) {
            m_dragging = false;
            return true;
        }
        return false;
    default:
        return false;
    }
}

std::optional<EquipSlot> CharacterWindow::GearAt(glm::vec2 mouse) const
{
    if (!m_open) return std::nullopt;
    for (int i = 0; i < kEquipSlots; ++i) {
        const glm::vec4& r = m_slotRects[static_cast<std::size_t>(i)];
        if (m_filled[static_cast<std::size_t>(i)] && Inside(mouse, {r.x, r.y}, {r.z, r.w})) return static_cast<EquipSlot>(i);
    }
    return std::nullopt;
}

std::optional<ToolKind> CharacterWindow::ToolAt(glm::vec2 mouse) const
{
    if (!m_open) return std::nullopt;
    for (int i = 0; i < kToolKinds; ++i) {
        const glm::vec4& r = m_toolRects[static_cast<std::size_t>(i)];
        if (m_toolFilled[static_cast<std::size_t>(i)] && Inside(mouse, {r.x, r.y}, {r.z, r.w})) return static_cast<ToolKind>(i);
    }
    return std::nullopt;
}

void CharacterWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const std::string& name,
    const game::Character& c, unsigned portrait, game::Role role, const CharacterStats& stats)
{
    if (!m_open || !m_bodyFont || !m_smallFont || !m_headingFont || !m_titleFont) {
        return;
    }
    canvas.Begin(screenWidth, screenHeight);
    glm::vec2 pageMin, pageMax;
    DrawFrame(canvas, anchor, mouse, pageMin, pageMax);
    const float pad = 14.0f;
    const float left = pageMin.x + pad, right = pageMax.x - pad;
    float y = pageMin.y + pad;

    // Name and level.
    const float nameW = canvas.Text(*m_titleFont, {left, y}, name.empty() ? "Traveller" : name, kText);
    float after = left + nameW + 12.0f;
    if (c.characterClass != game::CharacterClass::None) {
        after += 12.0f + canvas.Text(*m_bodyFont, {after, y + m_titleFont->LineHeight() - m_bodyFont->LineHeight() - 1.0f}, game::ClassName(c.characterClass), kAccent);
    }
    if (role != game::Role::Player) {
        // A small pill after that: red for Admin, green for Mod.
        const std::string badge = game::RoleName(role);
        const glm::vec4 colour = role == game::Role::Admin ? kDanger : kSuccess;
        const glm::vec2 bMin(after, y + 3.0f);
        const glm::vec2 bMax = bMin + glm::vec2(m_smallFont->Measure(badge) + 16.0f, m_smallFont->LineHeight() + 4.0f);
        canvas.Rect(bMin, bMax, WithAlpha(colour, 0.18f), (bMax.y - bMin.y) * 0.5f, 1.0f, WithAlpha(colour, 0.6f));
        canvas.Text(*m_smallFont, bMin + glm::vec2(8.0f, 2.0f), badge, colour);
    }
    const std::string level = std::to_string(c.experience.Level());
    const float lw = m_titleFont->Measure(level);
    canvas.Text(*m_smallFont, {right - lw - m_smallFont->Measure("Level ") - 2.0f, y + 5.0f}, "Level", kTextFaint);
    canvas.Text(*m_titleFont, {right - lw, y}, level, kAccent);
    y += m_titleFont->LineHeight() + 8.0f;

    // Experience toward the next level.
    const glm::vec2 barMin(left, y), barMax(right, y + 10.0f);
    ProgressBar(canvas, barMin, barMax - glm::vec2(0.0f, 4.0f), c.experience.Progress());
    y += 16.0f;
    const std::string xp = c.experience.IsMaxLevel()
        ? std::format("{} XP  \xC2\xB7  the highest level", c.experience.Total())
        : std::format("{} / {} XP to level {}", c.experience.IntoLevel(), c.experience.LevelSize(), c.experience.Level() + 1);
    canvas.Text(*m_smallFont, {left, y}, xp, kTextDim);
    if (!c.experience.IsMaxLevel()) {
        const std::string total = std::format("{} XP earned in all", c.experience.Total());
        canvas.Text(*m_smallFont, {right - m_smallFont->Measure(total), y}, total, kTextFaint);
    }
    y += m_smallFont->LineHeight() + 12.0f;
    const float columnsTop = y, gearRight = left + kGearWidth, statsLeft = gearRight + 28.0f;
    canvas.Rect({gearRight + 13.5f, y + 4.0f}, {gearRight + 14.5f, pageMax.y - 14.0f}, kDivider);

    const auto section = [&](const std::string& title, float from, float to) {
        canvas.Text(*m_smallFont, {from, y}, title, kTextFaint);
        const float lx = from + m_smallFont->Measure(title) + 10.0f;
        const float ly = y + m_smallFont->LineHeight() * 0.55f;
        canvas.Rect({lx, ly}, {to, ly + 1.0f}, kDivider);
        y += m_smallFont->LineHeight() + 10.0f;
    };

    // Equipment: slots in two columns either side of a figure.
    section("EQUIPMENT", left, gearRight);
    const float rowStep = kSlot + m_smallFont->LineHeight() + 6.0f;
    const float figureX = (left + gearRight) * 0.5f;
    {
        // The character, between the two columns of slots: drag to turn them.
        m_portraitMin = glm::vec2(left + kSlot + 10.0f, y);
        m_portraitMax = glm::vec2(gearRight - kSlot - 10.0f, y + 4.0f * rowStep - 8.0f);
        m_portraitSize = glm::ivec2(m_portraitMax - m_portraitMin);
        canvas.Rect(m_portraitMin - 1.0f, m_portraitMax + 1.0f, {0.0f, 0.0f, 0.0f, 0.25f}, 10.0f, 1.0f, kBorder);
        if (portrait) {
            canvas.Image(m_portraitMin, m_portraitMax, portrait, {0.0f, 1.0f}, {1.0f, 0.0f});
        }
        const bool hover = Inside(mouse, m_portraitMin, m_portraitMax);
        if (hover || m_dragging) {
            const std::string turn = "Drag to turn";
            const float tw = m_smallFont->Measure(turn);
            canvas.Text(*m_smallFont, {figureX - tw * 0.5f, m_portraitMax.y - m_smallFont->LineHeight() - 4.0f}, turn, kTextDim);
        }
    }
    const ItemDef* hovered = nullptr;
    glm::vec2 hoveredAt{0.0f};
    for (int i = 0; i < kEquipSlots; ++i) {
        const auto slot = static_cast<EquipSlot>(i);
        const glm::vec2 place = SlotPlace(slot);
        const glm::vec2 min(place.x == 0 ? left : gearRight - kSlot, y + place.y * rowStep);
        const glm::vec2 max = min + kSlot;
        const std::string& id = c.gear.In(slot);
        const ItemDef* item = id.empty() ? nullptr : FindItem(id);
        const bool hover = item && Inside(mouse, min, max);
        Slot(canvas, min, max, item != nullptr, hover);
        if (item) {
            DrawItemIcon(canvas, item->icon, (min + max) * 0.5f, kSlot * 0.84f);
        }
        const std::string label = EquipSlotName(slot);
        const float labelW = m_smallFont->Measure(label);
        canvas.Text(*m_smallFont, {(min.x + max.x - labelW) * 0.5f, max.y + 2.0f}, label, item ? kTextDim : kTextFaint);
        m_slotRects[static_cast<std::size_t>(i)] = {min.x, min.y, max.x, max.y};
        m_filled[static_cast<std::size_t>(i)] = item != nullptr;
        if (hover) {
            hovered = item;
            hoveredAt = min;
        }
    }
    y += 4.0f * rowStep + 4.0f;

    // The toolbelt, once Ysolde has shown you how: a slot for each kind of tool, across the panel.
    m_toolFilled.fill(false);
    std::string action = "Click to take it off";
    if (game::HasToolbelt(c)) {
        section("TOOLBELT", left, gearRight);
        const float gap = (gearRight - left - kToolKinds * kSlot) / static_cast<float>(kToolKinds - 1);
        for (int i = 0; i < kToolKinds; ++i) {
            const auto kind = static_cast<ToolKind>(i);
            const glm::vec2 min(left + static_cast<float>(i) * (kSlot + gap), y);
            const glm::vec2 max = min + kSlot;
            const std::string& id = c.belt.In(kind);
            const ItemDef* item = id.empty() ? nullptr : FindItem(id);
            const bool hover = item && Inside(mouse, min, max);
            Slot(canvas, min, max, item != nullptr, hover);
            if (item) DrawItemIcon(canvas, item->icon, (min + max) * 0.5f, kSlot * 0.84f);
            const std::string label = ToolKindName(kind);
            const float labelW = m_smallFont->Measure(label);
            canvas.Text(*m_smallFont, {(min.x + max.x - labelW) * 0.5f, max.y + 2.0f}, label, item ? kTextDim : kTextFaint);
            m_toolRects[static_cast<std::size_t>(i)] = {min.x, min.y, max.x, max.y};
            m_toolFilled[static_cast<std::size_t>(i)] = item != nullptr;
            if (hover) {
                hovered = item;
                hoveredAt = min;
                action = "Click to put it in your Bag";
            }
        }
        y += rowStep + 4.0f;
    }

    // Stats, down the right: the five the character is made of, then what they come to.
    y = columnsTop;
    section("STATS", statsLeft, right);
    const game::Stats have = game::StatsOf(c);
    auto hoveredStat = game::Stat::Count;
    {
        static constexpr std::array<const char*, game::kStatCount> kPictures{"stat_strength", "stat_agility", "stat_intellect", "stat_spirit", "stat_stamina"};
        const game::Stats own = game::BaseStats(c.characterClass, c.experience.Level());
        constexpr float kRow = 36.0f;
        for (int i = 0; i < game::kStatCount; ++i) {
            const auto stat = static_cast<game::Stat>(i);
            const glm::vec2 min(statsLeft, y), max(right, y + kRow - 3.0f);
            const bool hover = Inside(mouse, min, max);
            const float mid = (min.y + max.y) * 0.5f;
            canvas.Rect(min, max, hover ? kCardHover : kCard, 6.0f);
            DrawIcon(canvas, kPictures[static_cast<std::size_t>(i)], {min.x + 19.0f, mid}, 28.0f);
            TextMid(canvas, *m_bodyFont, min.x + 42.0f, mid, game::StatName(stat), hover ? kText : kTextDim);
            const std::string value = std::to_string(have[stat]);
            TextMid(canvas, *m_headingFont, max.x - 10.0f - m_headingFont->Measure(value), mid, value, have[stat] > own[stat] ? kSuccess : kText);
            if (hover) {
                hoveredStat = stat;
                hoveredAt = min;
            }
            y += kRow;
        }
        y += 10.0f;
    }
    section("IN A FIGHT", statsLeft, right);
    {
        const auto row = [&](const std::string& what, const std::string& value, const glm::vec4& colour) {
            canvas.Text(*m_bodyFont, {statsLeft + 4.0f, y}, what, kTextDim);
            canvas.Text(*m_bodyFont, {right - 10.0f - m_bodyFont->Measure(value), y}, value, colour);
            y += m_bodyFont->LineHeight() + 5.0f;
        };
        row("Health", std::format("{} / {}", stats.health, stats.maxHealth), kSuccess);
        if (stats.maxMana > 0) row("Mana", std::format("{} / {}", stats.mana, stats.maxMana), kInfo);
        row("Armour", std::to_string(game::Armour(c)), kText);
        row("Melee", game::RangeText(game::PlayerDamage(c)), kText);
        for (const game::Spell s : game::KnownSpells(c)) {
            const game::SpellDef& spell = game::GetSpell(s);
            row(spell.name, game::RangeText(game::SpellAmount(c, spell)), kText);
        }
    }

    const std::string hint = "Click gear to put it in your Bag";
    TextCentred(canvas, *m_smallFont, {(statsLeft + right) * 0.5f, pageMax.y - 20.0f}, hint, kTextFaint);

    // Tooltip to the left of the panel: a piece of gear, or what a stat is for.
    if (hovered || hoveredStat != game::Stat::Count) {
        struct Line {
            std::string text;
            glm::vec4 color;
        };
        const float width = 260.0f;
        const std::string title = hovered ? hovered->name : game::StatName(hoveredStat);
        std::vector<Line> lines;
        if (hovered) {
            for (const std::string& l : GearLines(*hovered)) lines.push_back({l, l.front() == '+' ? kSuccess : kText});
        }
        for (const std::string& l : WrapText(*m_smallFont, hovered ? hovered->description : game::StatDescription(hoveredStat), width)) {
            lines.push_back({l, kTextDim});
        }
        if (hovered) {
            if (const std::string worth = game::WorthText(hovered->id, 1); !worth.empty()) lines.push_back({worth, kCoin});
            lines.push_back({action, kAccent});
        } else {
            const int own = game::BaseStats(c.characterClass, c.experience.Level())[hoveredStat];
            lines.push_back({std::format("{} of your own, {} from gear", own, have[hoveredStat] - own), kAccent});
        }
        const float h = m_headingFont->LineHeight() + 26.0f + static_cast<float>(lines.size()) * m_smallFont->LineHeight();
        const glm::vec2 tmax(m_min.x - 10.0f, std::min(hoveredAt.y + h, static_cast<float>(screenHeight) - 10.0f));
        const glm::vec2 tmin = tmax - glm::vec2(width + 24.0f, h);
        Panel(canvas, tmin, tmax);
        float ty = tmin.y + 10.0f;
        canvas.Text(*m_headingFont, {tmin.x + 12.0f, ty}, title, kText);
        ty += m_headingFont->LineHeight() + 6.0f;
        for (const Line& l : lines) {
            canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, l.text, l.color);
            ty += m_smallFont->LineHeight();
        }
    }
    canvas.End();
}

} // namespace mv
