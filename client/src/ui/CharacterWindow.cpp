#include "CharacterWindow.h"

#include "Icons.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <format>

namespace mv {

using namespace ui;

namespace {

constexpr float kSlot = 52.0f;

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
    case EquipSlot::Count: break;
    }
    return {1, 3};
}

} // namespace

CharacterWindow::CharacterWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Character", {330.0f, 610.0f})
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

void CharacterWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const std::string& name,
    const game::Character& c, unsigned portrait, game::Role role)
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
    const float nameW = canvas.Text(*m_titleFont, {left, y}, name.empty() ? "Traveller" : name, kInk);
    if (role != game::Role::Player) {
        // A small badge after the name: red for Admin, green for Mod.
        const std::string badge = game::RoleName(role);
        const glm::vec4 colour = role == game::Role::Admin ? glm::vec4(0.6f, 0.12f, 0.08f, 1.0f) : glm::vec4(0.15f, 0.42f, 0.18f, 1.0f);
        const glm::vec2 bMin(left + nameW + 10.0f, y + 4.0f);
        const glm::vec2 bMax = bMin + glm::vec2(m_headingFont->Measure(badge) + 14.0f, m_headingFont->LineHeight() + 4.0f);
        canvas.Rect(bMin, bMax, colour, 5.0f, 1.0f, kGilt);
        canvas.Text(*m_headingFont, bMin + glm::vec2(7.0f, 2.0f), badge, kPaperLight);
    }
    const std::string level = std::to_string(c.experience.Level());
    const float lw = m_titleFont->Measure(level);
    canvas.Text(*m_smallFont, {right - lw - m_smallFont->Measure("Level ") - 2.0f, y + 5.0f}, "Level", kInkFaded);
    canvas.Text(*m_titleFont, {right - lw, y}, level, kRedInk);
    y += m_titleFont->LineHeight() + 8.0f;

    // Experience toward the next level.
    const glm::vec2 barMin(left, y), barMax(right, y + 10.0f);
    canvas.Rect(barMin, barMax, {0.3f, 0.2f, 0.1f, 0.35f}, 5.0f);
    const float f = std::clamp(c.experience.Progress(), 0.0f, 1.0f);
    if (f > 0.0f) canvas.Rect(barMin, {barMin.x + std::max(10.0f, (barMax.x - barMin.x) * f), barMax.y}, kGold, 5.0f);
    y += 14.0f;
    const std::string xp = c.experience.IsMaxLevel()
        ? std::format("{} XP  \xC2\xB7  the highest level", c.experience.Total())
        : std::format("{} / {} XP to level {}", c.experience.IntoLevel(), c.experience.LevelSize(), c.experience.Level() + 1);
    canvas.Text(*m_smallFont, {left, y}, xp, kInkFaded);
    y += m_smallFont->LineHeight() + 4.0f;
    canvas.Text(*m_smallFont, {left, y}, std::format("{} XP earned in all", c.experience.Total()), kInkFaded);
    y += m_smallFont->LineHeight() + 12.0f;

    const auto section = [&](const std::string& title) {
        canvas.Text(*m_headingFont, {left, y}, title, kRedInk);
        y += m_headingFont->LineHeight() + 4.0f;
        canvas.Rect({left, y}, {right, y + 1.0f}, kInkFaint);
        y += 10.0f;
    };

    // Equipment: slots in two columns either side of a figure.
    section("Equipment");
    const float rowStep = kSlot + m_smallFont->LineHeight() + 6.0f;
    const float figureX = (left + right) * 0.5f;
    {
        // The character, between the two columns of slots: drag to turn them.
        m_portraitMin = glm::vec2(left + kSlot + 10.0f, y);
        m_portraitMax = glm::vec2(right - kSlot - 10.0f, y + 4.0f * rowStep - 8.0f);
        m_portraitSize = glm::ivec2(m_portraitMax - m_portraitMin);
        canvas.Rect(m_portraitMin - 1.0f, m_portraitMax + 1.0f, {0.0f, 0.0f, 0.0f, 0.0f}, 8.0f, 1.0f, kInkFaded);
        if (portrait) {
            canvas.Image(m_portraitMin, m_portraitMax, portrait, {0.0f, 1.0f}, {1.0f, 0.0f});
        }
        const bool hover = Inside(mouse, m_portraitMin, m_portraitMax);
        if (hover || m_dragging) {
            const std::string turn = "Drag to turn";
            const float tw = m_smallFont->Measure(turn);
            canvas.Text(*m_smallFont, {figureX - tw * 0.5f, m_portraitMax.y - m_smallFont->LineHeight() - 4.0f}, turn, kInkFaded);
        }
    }
    const ItemDef* hovered = nullptr;
    glm::vec2 hoveredAt{0.0f};
    for (int i = 0; i < kEquipSlots; ++i) {
        const auto slot = static_cast<EquipSlot>(i);
        const glm::vec2 place = SlotPlace(slot);
        const glm::vec2 min(place.x == 0 ? left : right - kSlot, y + place.y * rowStep);
        const glm::vec2 max = min + kSlot;
        const std::string& id = c.gear.In(slot);
        const ItemDef* item = id.empty() ? nullptr : FindItem(id);
        const bool hover = item && Inside(mouse, min, max);
        canvas.Rect(min, max, hover ? kPaperLight : glm::vec4(0.8f, 0.7f, 0.52f, 1.0f), 6.0f, 1.0f, item ? kInk : kInkFaded);
        canvas.Rect(min + 2.0f, max - 2.0f, {0.0f, 0.0f, 0.0f, 0.0f}, 5.0f, 1.0f, {1.0f, 1.0f, 1.0f, 0.15f});
        if (item) {
            DrawItemIcon(canvas, item->icon, (min + max) * 0.5f + glm::vec2(0.0f, 2.0f), kSlot * 1.05f);
        }
        const std::string label = EquipSlotName(slot);
        const float labelW = m_smallFont->Measure(label);
        canvas.Text(*m_smallFont, {(min.x + max.x - labelW) * 0.5f, max.y + 2.0f}, label, item ? kInk : kInkFaded);
        m_slotRects[static_cast<std::size_t>(i)] = {min.x, min.y, max.x, max.y};
        m_filled[static_cast<std::size_t>(i)] = item != nullptr;
        if (hover) {
            hovered = item;
            hoveredAt = min;
        }
    }
    y += 4.0f * rowStep + 4.0f;

    // Skills, briefly (the Skills window has the detail).
    section("Skills");
    int shown = 0;
    for (const Skill& skill : c.skills.All()) {
        if (!skill.unlocked) continue;
        ++shown;
        canvas.Text(*m_bodyFont, {left, y}, skill.name, kInk);
        const std::string lv = std::format("Level {}", skill.xp.Level());
        canvas.Text(*m_bodyFont, {right - m_bodyFont->Measure(lv), y}, lv, kInk);
        y += m_bodyFont->LineHeight() + 2.0f;
    }
    if (shown == 0) {
        canvas.Text(*m_smallFont, {left, y}, "None yet.", kInkFaded);
    }

    const std::string hint = "Click your gear to put it in your Bag.";
    const float hw = m_smallFont->Measure(hint);
    canvas.Text(*m_smallFont, {(pageMin.x + pageMax.x - hw) * 0.5f, pageMax.y - 8.0f - m_smallFont->LineHeight()}, hint, kInkFaded);

    // Tooltip to the left of the panel.
    if (hovered) {
        const std::string action = "Click to take it off";
        const float w = std::max({m_smallFont->Measure(hovered->description), m_headingFont->Measure(hovered->name), m_smallFont->Measure(action)});
        const float width = std::min(w, 260.0f);
        // Wrap the description.
        std::vector<std::string> lines;
        std::string line;
        std::size_t start = 0;
        const std::string& text = hovered->description;
        while (start < text.size()) {
            std::size_t end = text.find(' ', start);
            if (end == std::string::npos) end = text.size();
            const std::string word = text.substr(start, end - start);
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && m_smallFont->Measure(candidate) > width) {
                lines.push_back(line);
                line = word;
            } else {
                line = candidate;
            }
            start = end + 1;
        }
        if (!line.empty()) lines.push_back(line);
        const float h = m_headingFont->LineHeight() + 12.0f + static_cast<float>(lines.size() + 1) * m_smallFont->LineHeight();
        const glm::vec2 tmax(m_min.x - 10.0f, std::min(hoveredAt.y + h + 20.0f, static_cast<float>(screenHeight) - 10.0f));
        const glm::vec2 tmin = tmax - glm::vec2(width + 24.0f, h + 20.0f);
        canvas.Rect(tmin, tmax, {0.06f, 0.05f, 0.04f, 0.94f}, 8.0f, 1.0f, kGilt);
        float ty = tmin.y + 10.0f;
        canvas.Text(*m_headingFont, {tmin.x + 12.0f, ty}, hovered->name, {1.0f, 0.84f, 0.45f, 1.0f});
        ty += m_headingFont->LineHeight() + 6.0f;
        for (const std::string& l : lines) {
            canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, l, {0.9f, 0.86f, 0.76f, 1.0f});
            ty += m_smallFont->LineHeight();
        }
        ty += 6.0f;
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, action, {1.0f, 0.86f, 0.5f, 1.0f});
    }
    canvas.End();
}

} // namespace mv
