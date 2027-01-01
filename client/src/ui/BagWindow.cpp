#include "miravelle/shared/game/Market.h"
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
constexpr float kMenuRow = 30.0f;
constexpr float kMenuWidth = 150.0f;
constexpr float kPouch = 40.0f; // the coin pouch row

glm::vec2 SlotOrigin(glm::vec2 page, int slot)
{
    return page + glm::vec2(kPad) + glm::vec2(slot % kColumns, slot / kColumns) * (kSlot + kGap);
}

} // namespace

BagWindow::BagWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Bag",
          {kColumns * kSlot + (kColumns - 1) * kGap + 2.0f * kPad + 16.0f,
              (Inventory::kSlots / kColumns) * kSlot + (Inventory::kSlots / kColumns - 1) * kGap + 2.0f * kPad + 46.0f + 26.0f + kPouch})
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
        const auto min = SlotOrigin(m_pageMin, i);
        if (Inside(mouse, min, min + kSlot) && !bag.Slots()[static_cast<std::size_t>(i)].item.empty()) return i;
    }
    return std::nullopt;
}

int BagWindow::DepositCount(Choice choice)
{
    switch (choice) {
    case Choice::Deposit1: return 1;
    case Choice::Deposit5: return 5;
    case Choice::Deposit10: return 10;
    default: return 0;
    }
}

std::vector<BagWindow::MenuRow> BagWindow::MenuRows(const Inventory& bag) const
{
    std::vector<MenuRow> rows;
    if (m_menuSlot < 0) return rows;
    const auto& slot = bag.Slots()[static_cast<std::size_t>(m_menuSlot)];
    const ItemDef* def = FindItem(slot.item);
    if (!def) return rows;
    if (m_banking) {
        rows.push_back({Choice::Deposit1, "Deposit-1"});
        rows.push_back({Choice::Deposit5, "Deposit-5"});
        rows.push_back({Choice::Deposit10, "Deposit-10"});
        rows.push_back({Choice::DepositAll, "Deposit-All"});
        return rows;
    }
    if (def->Equippable()) rows.push_back({Choice::Equip, "Equip"});
    if (def->Edible()) rows.push_back({Choice::Eat, "Eat"});
    rows.push_back({Choice::Drop, def->stackable && slot.count > 1 ? "Drop all " + std::to_string(slot.count) : std::string("Drop")});
    return rows;
}

bool BagWindow::MenuContains(glm::vec2 mouse) const
{
    return MenuOpen() && m_menuBox.Contains(mouse);
}

std::optional<BagWindow::Choice> BagWindow::MenuChoiceAt(glm::vec2 mouse, const Inventory& bag) const
{
    if (!MenuContains(mouse)) return std::nullopt;
    const auto rows = MenuRows(bag);
    for (const auto& [bounds, choice] : m_hits) {
        if (bounds.Contains(mouse) && std::ranges::any_of(rows, [choice](const MenuRow& row) { return row.choice == choice; }))
            return choice;
    }
    return std::nullopt;
}

void BagWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const Inventory& bag, std::int64_t coins, float time)
{
    if (!m_open || !m_bodyFont || !m_smallFont) {
        return;
    }
    canvas.Begin(screenWidth, screenHeight);
    glm::vec2 pageMin, pageMax;
    const Viewport screen(screenWidth, screenHeight);
    DrawFrame(canvas, screen.Place(anchor - Size(), Size(), 8).max, mouse, pageMin, pageMax);
    m_pageMin = pageMin;

    const ItemDef* hovered = nullptr;
    int hoveredCount = 0;
    glm::vec2 hoveredAt{0.0f};
    const auto& slots = bag.Slots();
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const auto min = SlotOrigin(pageMin, i);
        const glm::vec2 max = min + kSlot;
        const auto& slot = slots[static_cast<std::size_t>(i)];
        const ItemDef* item = slot.item.empty() ? nullptr : FindItem(slot.item);
        const bool hover = Inside(mouse, min, max);

        // Pulse a slot that just received something.
        const float flash = item && slot.item == m_flashItem ? std::max(0.0f, 1.0f - (time - m_flashTime) / 1.5f) : 0.0f;
        if (item) canvas.Gradient(min, max, kRaised, kTrack, 6.0f);
        canvas.Rect(min, max, hover && item ? kCardHover : item ? glm::vec4(0.0f) : kCard, 6.0f, 1.0f + 1.0f * flash,
            flash > 0.0f ? WithAlpha(kAccent, 0.4f + 0.6f * flash) : (hover && item ? kStar : item ? kBorderStrong : kDivider));
        if (!item) {
            continue;
        }
        DrawItemIcon(canvas, item->icon, (min + max) * 0.5f + glm::vec2(0.0f, 2.0f), kSlot * 1.05f);
        if (item->stackable && slot.count > 1) {
            const std::string count = std::to_string(slot.count);
            const float cw = m_headingFont->Measure(count);
            canvas.TextHalo(*m_headingFont, {max.x - cw - 7.0f, max.y - m_headingFont->LineHeight() - 2.0f}, count, kText, {0.0f, 0.0f, 0.0f, 0.8f}, 1.5f);
        }
        if (hover) {
            hovered = item;
            hoveredCount = slot.count;
            hoveredAt = min;
        }
    }

    // The coin pouch, under the slots: every coin goes in here.
    {
        const float top = pageMin.y + kPad + static_cast<float>(Inventory::kSlots / kColumns) * (kSlot + kGap) + 2.0f;
        const glm::vec2 min(pageMin.x + kPad, top), max(pageMax.x - kPad, top + kPouch - 6.0f);
        const float flash = m_flashItem == "coins" ? std::max(0.0f, 1.0f - (time - m_flashTime) / 1.5f) : 0.0f;
        canvas.Rect(min, max, kCard, 8.0f, 1.0f + flash, flash > 0.0f ? WithAlpha(kAccent, 0.4f + 0.6f * flash) : kBorder);
        if (const ItemDef* def = FindItem("coins")) DrawItemIcon(canvas, def->icon, {min.x + 18.0f, (min.y + max.y) * 0.5f}, 26.0f);
        const float ty = (min.y + max.y - m_bodyFont->LineHeight()) * 0.5f;

        std::string amount = std::to_string(coins);
        for (int at = static_cast<int>(amount.size()) - 3; at > 0; at -= 3) amount.insert(static_cast<std::size_t>(at), ","); // 12,450
        const float aw = std::min(m_headingFont->Measure(amount), max.x - min.x - 46);
        const float room = max.x - min.x - aw - 52;
        if (room > m_bodyFont->Measure("Coin pouch")) canvas.Text(*m_bodyFont, {min.x + 36, ty}, "Coin pouch", kTextDim);
        canvas.TextFit(*m_headingFont, {max.x - 10 - aw, (min.y + max.y - m_headingFont->LineHeight()) * 0.5f},
            amount, coins > 0 ? kAccent : kTextFaint, aw);
    }

    // Free space along the bottom.
    const std::string free = std::to_string(bag.FreeSlots()) + " of " + std::to_string(Inventory::kSlots) + " slots free";
    const float fw = m_smallFont->Measure(free);
    canvas.Text(*m_smallFont, {(pageMin.x + pageMax.x - fw) * 0.5f, pageMax.y - 8.0f - m_smallFont->LineHeight()}, free, kTextFaint);

    // The right-click menu, over everything else in the bag.
    if (MenuOpen() && bag.Slots()[static_cast<std::size_t>(m_menuSlot)].item.empty()) m_menuSlot = -1; // it went
    if (MenuOpen()) {
        const auto rows = MenuRows(bag);
        const float header = m_headingFont->LineHeight() + 14;
        float width = kMenuWidth;
        for (const auto& row : rows) width = std::max(width, m_bodyFont->Measure(row.label) + 24);
        m_menuBox = screen.Place(m_menuAt, {width, header + static_cast<float>(rows.size()) * kMenuRow + 8}, 8);
        const auto [min, max] = m_menuBox;
        m_hits.clear();
        canvas.Shadow(min, max, kShadow, 10.0f, 12.0f);
        canvas.Rect(min, max, kPanelSolid, 10.0f, 1.0f, kBorderStrong);
        const ItemDef* def = FindItem(bag.Slots()[static_cast<std::size_t>(m_menuSlot)].item);
        canvas.TextFit(*m_headingFont, {min.x + 12, min.y + 8}, def ? def->name : "", kText, max.x - min.x - 24);
        const float top = min.y + m_headingFont->LineHeight() + 14.0f;
        canvas.Rect({min.x + 8.0f, top - 4.0f}, {max.x - 8.0f, top - 3.0f}, kBorder, 0.0f);

        for (std::size_t i = 0; i < rows.size(); ++i) {
            const glm::vec2 rmin(min.x + 4.0f, top + static_cast<float>(i) * kMenuRow), rmax(max.x - 4.0f, rmin.y + kMenuRow);
            m_hits.push_back({{rmin, rmax}, rows[i].choice});
            const bool over = m_hits.back().first.Contains(mouse);
            if (over) canvas.Rect(rmin, rmax, kCardHover, 6.0f);
            const glm::vec4 color = rows[i].choice == Choice::Drop ? glm::vec4(0.95f, 0.55f, 0.5f, 1.0f) : kText;
            canvas.Text(*m_bodyFont, {rmin.x + 8.0f, rmin.y + (kMenuRow - m_bodyFont->LineHeight()) * 0.5f}, rows[i].label, color);
        }
        hovered = nullptr; // no tooltip under the menu
    }

    // Tooltip to the left of the panel: name, then description wrapped to a narrow column.
    if (hovered) {
        const float width = 230.0f;
        auto lines = WrapText(*m_smallFont, hovered->description, width);
        const bool equippable = hovered->Equippable();
        // What it's good for, on a line of its own: "Click to equip", "Click to eat (+6 health)" or "Needs cooking".
        std::string use;
        glm::vec4 useColor = kAccent;
        if (m_banking) use = "Click to deposit";
        else if (equippable) use = std::string("Click to equip (") + EquipSlotName(hovered->slot) + ")";
        else if (hovered->Edible()) use = "Click to eat (+" + std::to_string(hovered->heals) + " health)";
        else if (hovered->Raw()) { use = "Raw: it needs cooking before you can eat it"; useColor = kTextFaint; }
        const std::string title = hovered->stackable && hoveredCount > 1 ? hovered->name + " (" + std::to_string(hoveredCount) + ")" : hovered->name;
        const std::string worth = game::WorthText(hovered->id, hoveredCount);
        const std::vector<std::string> gives = GearLines(*hovered);
        const float fixed = m_headingFont->LineHeight() + 32 +
            static_cast<float>((use.empty() ? 1 : 2) + (worth.empty() ? 0 : 1) + static_cast<int>(gives.size())) * m_smallFont->LineHeight();
        const auto capacity = static_cast<std::size_t>(std::max(1.0f, (screen.size.y - 20 - fixed) / m_smallFont->LineHeight()));
        if (lines.size() > capacity) {
            lines.resize(capacity);
            lines.back() += "...";
        }
        const float height = fixed + static_cast<float>(lines.size()) * m_smallFont->LineHeight();
        const auto [tmin, tmax] = screen.Place({m_min.x - width - 34, hoveredAt.y}, {width + 24, height}, 10);
        canvas.Shadow(tmin, tmax, kShadow, 10.0f, 12.0f);
        canvas.Rect(tmin, tmax, kPanelSolid, 10.0f, 1.0f, kBorderStrong);
        float y = tmin.y + 10.0f;
        canvas.TextFit(*m_headingFont, {tmin.x + 12.0f, y}, title, kText, width);
        y += m_headingFont->LineHeight() + 6.0f;
        for (const std::string& l : gives) {
            canvas.TextFit(*m_smallFont, {tmin.x + 12.0f, y}, l, l.front() == '+' ? kSuccess : kText, width);
            y += m_smallFont->LineHeight();
        }
        for (const std::string& l : lines) {
            canvas.TextFit(*m_smallFont, {tmin.x + 12.0f, y}, l, kTextDim, width);
            y += m_smallFont->LineHeight();
        }
        y += 6.0f;
        if (!worth.empty()) {
            canvas.TextFit(*m_smallFont, {tmin.x + 12.0f, y}, worth, kCoin, width);
            y += m_smallFont->LineHeight();
        }
        if (!use.empty()) {
            canvas.TextFit(*m_smallFont, {tmin.x + 12.0f, y}, use, useColor, width);
            y += m_smallFont->LineHeight();
        }
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, y}, "Right-click for more", kTextFaint);
    }
    canvas.End();
}

} // namespace mv
