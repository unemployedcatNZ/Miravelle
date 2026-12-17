#include "LootWindow.h"

#include "Icons.h"

#include <algorithm>
#include <format>

namespace mv {

using namespace ui;

namespace {

constexpr float kWidth = 260.0f;
constexpr float kRow = 46.0f;
constexpr float kButton = 34.0f;

} // namespace

LootWindow::LootWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Loot", {kWidth, 120.0f})
{
}

void LootWindow::Show(std::uint32_t creature, std::string name, std::vector<game::LootItem> items, glm::vec2 near)
{
    m_creature = creature;
    m_title = std::move(name);
    m_near = near;
    m_items = std::move(items);
    m_open = !m_items.empty();
}

void LootWindow::Update(std::uint32_t creature, std::vector<game::LootItem> items)
{
    if (!m_open || creature != m_creature) return;
    m_items = std::move(items);
    if (m_items.empty()) Hide();
}

void LootWindow::Hide()
{
    m_open = false;
    m_creature = 0;
    m_items.clear();
}

void LootWindow::Layout(int screenWidth, int screenHeight)
{
    m_size = {kWidth, 46.0f + 10.0f + static_cast<float>(m_items.size()) * kRow + 12.0f + kButton + 14.0f};
    // To the right of where the corpse was clicked, kept on screen.
    glm::vec2 min = m_near + glm::vec2(24.0f, -m_size.y * 0.5f);
    min.x = std::clamp(min.x, 10.0f, static_cast<float>(screenWidth) - m_size.x - 10.0f);
    min.y = std::clamp(min.y, 10.0f, static_cast<float>(screenHeight) - m_size.y - 80.0f);
    m_min = min;
    m_max = min + m_size;
    m_buttonMax = m_max - glm::vec2(14.0f);
    m_buttonMin = {m_min.x + 14.0f, m_buttonMax.y - kButton};
}

glm::vec2 LootWindow::RowMin(std::size_t i) const
{
    return m_min + glm::vec2(10.0f, 46.0f + 10.0f + static_cast<float>(i) * kRow);
}

std::optional<int> LootWindow::TakeAt(glm::vec2 mouse) const
{
    if (!m_open) return std::nullopt;
    if (Inside(mouse, m_buttonMin, m_buttonMax)) return -1;
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        const glm::vec2 min = RowMin(i);
        if (Inside(mouse, min, {m_max.x - 10.0f, min.y + kRow - 4.0f})) return static_cast<int>(i);
    }
    return std::nullopt;
}

void LootWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse)
{
    if (!m_open || !m_bodyFont || !m_headingFont) return;
    Layout(screenWidth, screenHeight);
    canvas.Begin(screenWidth, screenHeight);
    glm::vec2 pageMin, pageMax;
    DrawFrame(canvas, m_max, mouse, pageMin, pageMax);

    for (std::size_t i = 0; i < m_items.size(); ++i) {
        const game::LootItem& item = m_items[i];
        const ItemDef* def = FindItem(item.item);
        const glm::vec2 min = RowMin(i), max(m_max.x - 10.0f, min.y + kRow - 4.0f);
        const bool over = Inside(mouse, min, max);
        canvas.Rect(min, max, over ? kCardHover : kCard, 8.0f, 1.0f, over ? kBorderStrong : kBorder);
        // The picture in a little slot, then the name, and how many on the right.
        const glm::vec2 slotMin = min + glm::vec2(4.0f), slotMax = slotMin + glm::vec2(kRow - 12.0f);
        canvas.Rect(slotMin, slotMax, kPanelSolid, 6.0f);
        if (def) DrawItemIcon(canvas, def->icon, (slotMin + slotMax) * 0.5f + glm::vec2(0.0f, 1.0f), kRow - 10.0f);
        const float ty = (min.y + max.y - m_bodyFont->LineHeight()) * 0.5f;
        const std::string name = def ? def->name : item.item;
        canvas.Text(*m_bodyFont, {slotMax.x + 10.0f, ty}, name, def && def->currency ? kAccent : kText);
        if (item.count > 1) {
            const std::string count = std::format("x{}", item.count);
            const float cw = m_headingFont->Measure(count);
            canvas.Text(*m_headingFont, {max.x - 12.0f - cw, (min.y + max.y - m_headingFont->LineHeight()) * 0.5f}, count, kTextDim);
        }
    }

    const bool overButton = Inside(mouse, m_buttonMin, m_buttonMax);
    canvas.Rect(m_buttonMin, m_buttonMax, overButton ? WithAlpha(kAccent, 0.32f) : WithAlpha(kAccent, 0.18f), 8.0f, 1.0f, WithAlpha(kAccent, overButton ? 0.9f : 0.55f));
    const std::string label = "Take all";
    const float lw = m_headingFont->Measure(label);
    canvas.Text(*m_headingFont, {(m_buttonMin.x + m_buttonMax.x - lw) * 0.5f, (m_buttonMin.y + m_buttonMax.y - m_headingFont->LineHeight()) * 0.5f}, label, kText);
    canvas.End();
}

} // namespace mv
