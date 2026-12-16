#include "BagWindow.h"

#include "Icons.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace mv {

using namespace ui;

namespace {

constexpr int kColumns = 4;
constexpr float kSlot = 52.0f;
constexpr float kGap = 6.0f;
constexpr float kPad = 12.0f;

} // namespace

BagWindow::BagWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Bag",
          {kColumns * kSlot + (kColumns - 1) * kGap + 2.0f * kPad + 16.0f,
              (Inventory::kSlots / kColumns) * kSlot + (Inventory::kSlots / kColumns - 1) * kGap + 2.0f * kPad + 46.0f + 26.0f})
{
}

void BagWindow::Flash(const std::string& item, float time)
{
    m_flashItem = item;
    m_flashTime = time;
}

std::optional<int> BagWindow::SlotAt(glm::vec2 mouse, const Inventory& bag) const
{
    if (!m_open) return std::nullopt;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const int col = i % kColumns, row = i / kColumns;
        const glm::vec2 min = m_pageMin + glm::vec2(kPad) + glm::vec2(static_cast<float>(col), static_cast<float>(row)) * (kSlot + kGap);
        if (Inside(mouse, min, min + kSlot) && !bag.Slots()[static_cast<std::size_t>(i)].item.empty()) return i;
    }
    return std::nullopt;
}

void BagWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const Inventory& bag, float time)
{
    if (!m_open || !m_bodyFont || !m_smallFont) {
        return;
    }
    canvas.Begin(screenWidth, screenHeight);
    glm::vec2 pageMin, pageMax;
    DrawFrame(canvas, anchor, mouse, pageMin, pageMax);
    m_pageMin = pageMin;

    const ItemDef* hovered = nullptr;
    int hoveredCount = 0;
    glm::vec2 hoveredAt{0.0f};
    const auto& slots = bag.Slots();
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const int col = i % kColumns, row = i / kColumns;
        const glm::vec2 min = pageMin + glm::vec2(kPad) + glm::vec2(static_cast<float>(col), static_cast<float>(row)) * (kSlot + kGap);
        const glm::vec2 max = min + kSlot;
        const auto& slot = slots[static_cast<std::size_t>(i)];
        const ItemDef* item = slot.item.empty() ? nullptr : FindItem(slot.item);
        const bool hover = Inside(mouse, min, max);

        // Pulse a slot that just received something.
        const float flash = item && slot.item == m_flashItem ? std::max(0.0f, 1.0f - (time - m_flashTime) / 1.5f) : 0.0f;
        canvas.Rect(min, max, hover && item ? kCardHover : kCard, 8.0f, 1.0f + 1.0f * flash,
            flash > 0.0f ? WithAlpha(kAccent, 0.4f + 0.6f * flash) : (hover && item ? kBorderStrong : kBorder));
        if (!item) {
            continue;
        }
        DrawItemIcon(canvas, item->icon, (min + max) * 0.5f + glm::vec2(0.0f, 2.0f), kSlot * 1.05f);
        if (item->stackable && slot.count > 1) {
            const std::string count = std::to_string(slot.count);
            const float cw = m_smallFont->Measure(count);
            canvas.TextHalo(*m_headingFont, {max.x - cw - 7.0f, max.y - m_headingFont->LineHeight() - 2.0f}, count, kText, {0.0f, 0.0f, 0.0f, 0.8f}, 1.5f);
        }
        if (hover) {
            hovered = item;
            hoveredCount = slot.count;
            hoveredAt = min;
        }
    }

    // Free space along the bottom.
    const std::string free = std::to_string(bag.FreeSlots()) + " of " + std::to_string(Inventory::kSlots) + " slots free";
    const float fw = m_smallFont->Measure(free);
    canvas.Text(*m_smallFont, {(pageMin.x + pageMax.x - fw) * 0.5f, pageMax.y - 8.0f - m_smallFont->LineHeight()}, free, kTextFaint);

    // Tooltip to the left of the panel: name, then description wrapped to a narrow column.
    if (hovered) {
        const float width = 230.0f;
        std::vector<std::string> lines;
        std::string line;
        std::size_t start = 0;
        const std::string& text = hovered->description;
        while (start < text.size()) {
            std::size_t end = text.find(' ', start);
            if (end == std::string::npos) {
                end = text.size();
            }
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
        if (!line.empty()) {
            lines.push_back(line);
        }
        const bool equippable = hovered->Equippable();
        const std::string title = hovered->stackable && hoveredCount > 1 ? hovered->name + " (" + std::to_string(hoveredCount) + ")" : hovered->name;
        const float h = m_headingFont->LineHeight() + 6.0f + static_cast<float>(lines.size() + (equippable ? 1 : 0)) * m_smallFont->LineHeight() +
                        (equippable ? 6.0f : 0.0f);
        const glm::vec2 tmax(m_min.x - 10.0f, std::min(hoveredAt.y + h + 20.0f, static_cast<float>(screenHeight) - 10.0f));
        const glm::vec2 tmin = tmax - glm::vec2(width + 24.0f, h + 20.0f);
        canvas.Shadow(tmin, tmax, kShadow, 10.0f, 12.0f);
        canvas.Rect(tmin, tmax, kPanelSolid, 10.0f, 1.0f, kBorderStrong);
        float y = tmin.y + 10.0f;
        canvas.Text(*m_headingFont, {tmin.x + 12.0f, y}, title, kText);
        y += m_headingFont->LineHeight() + 6.0f;
        for (const std::string& l : lines) {
            canvas.Text(*m_smallFont, {tmin.x + 12.0f, y}, l, kTextDim);
            y += m_smallFont->LineHeight();
        }
        if (equippable) {
            canvas.Text(*m_smallFont, {tmin.x + 12.0f, y + 6.0f}, std::string("Click to equip (") + EquipSlotName(hovered->slot) + ")",
                kAccent);
        }
    }
    canvas.End();
}

} // namespace mv
