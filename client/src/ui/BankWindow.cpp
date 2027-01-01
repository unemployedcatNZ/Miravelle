#include "miravelle/shared/game/Market.h"
#include "BankWindow.h"

#include "Icons.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace mv {

using namespace ui;

namespace {

constexpr int kColumns = 10;
constexpr int kRows = Bank::kTabSlots / kColumns;
constexpr float kSlot = 46.0f;
constexpr float kGap = 5.0f;
constexpr float kPad = 12.0f;
constexpr float kTabW = 56.0f;
constexpr float kTabH = 40.0f;
constexpr float kTabGap = 5.0f;
constexpr float kControls = 32.0f; // the amount buttons and Deposit bag
constexpr int kAmounts[] = {1, 5, 10, 0};
constexpr float kAmountW = 44.0f;
constexpr float kDepositW = 120.0f;

constexpr float kGridW = kColumns * kSlot + (kColumns - 1) * kGap;
constexpr float kGridH = kRows * kSlot + (kRows - 1) * kGap;

// 999, 12.4K, 3.1M: short enough to fit in a corner.
std::string Short(int count)
{
    if (count < 10'000) return std::to_string(count);
    if (count < 1'000'000) return std::format("{:.{}f}K", count / 1000.0, count < 100'000 ? 1 : 0);
    return std::format("{:.{}f}M", count / 1'000'000.0, count < 100'000'000 ? 1 : 0);
}

std::string Grouped(int count)
{
    std::string s = std::to_string(count);
    for (int at = static_cast<int>(s.size()) - 3; at > 0; at -= 3) s.insert(static_cast<std::size_t>(at), ",");
    return s;
}

} // namespace

BankWindow::BankWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Bank of Brightwater",
          {kGridW + 2.0f * kPad + 16.0f, 46.0f + kPad + kTabH + 12.0f + kGridH + 12.0f + kControls + kPad + 8.0f + 22.0f})
{
}

void BankWindow::Flash(const std::string& item, float time)
{
    m_flashItem = item;
    m_flashTime = time;
}

constexpr float kMenuRow = 30.0f;
constexpr float kMenuWidth = 150.0f;

glm::vec2 BankWindow::MenuMax() const
{
    const float h = m_headingFont ? m_headingFont->LineHeight() + 14.0f : 30.0f;
    return m_menuAt + glm::vec2(kMenuWidth, h + 4.0f * kMenuRow + 8.0f);
}

std::optional<int> BankWindow::MenuCountAt(glm::vec2 mouse) const
{
    const float top = m_menuAt.y + (m_headingFont ? m_headingFont->LineHeight() + 14.0f : 30.0f);
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 min(m_menuAt.x + 4.0f, top + static_cast<float>(i) * kMenuRow);
        if (Inside(mouse, min, glm::vec2(m_menuAt.x + kMenuWidth - 4.0f, min.y + kMenuRow))) return kAmounts[i];
    }
    return std::nullopt;
}

std::optional<int> BankWindow::TabAt(glm::vec2 mouse) const
{
    for (int t = 0; t <= std::min(m_tabs, Bank::kTabs - 1); ++t) {
        const glm::vec2 min = m_pageMin + glm::vec2(kPad + static_cast<float>(t) * (kTabW + kTabGap), kPad);
        if (Inside(mouse, min, min + glm::vec2(kTabW, kTabH))) return t;
    }
    return std::nullopt;
}

std::optional<int> BankWindow::SlotAt(glm::vec2 mouse) const
{
    const glm::vec2 grid = m_pageMin + glm::vec2(kPad, kPad + kTabH + 12.0f);
    for (int i = 0; i < Bank::kTabSlots; ++i) {
        const glm::vec2 min = grid + glm::vec2(static_cast<float>(i % kColumns), static_cast<float>(i / kColumns)) * (kSlot + kGap);
        if (Inside(mouse, min, min + kSlot)) return m_tab * Bank::kTabSlots + i;
    }
    return std::nullopt;
}

std::optional<int> BankWindow::AmountAt(glm::vec2 mouse) const
{
    const float top = m_pageMin.y + kPad + kTabH + 12.0f + kGridH + 12.0f;
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 min(m_pageMin.x + kPad + 70.0f + static_cast<float>(i) * (kAmountW + 4.0f), top);
        if (Inside(mouse, min, min + glm::vec2(kAmountW, kControls))) return kAmounts[i];
    }
    return std::nullopt;
}

bool BankWindow::DepositAllAt(glm::vec2 mouse) const
{
    const float top = m_pageMin.y + kPad + kTabH + 12.0f + kGridH + 12.0f;
    const glm::vec2 min(m_pageMax.x - kPad - kDepositW, top);
    return Inside(mouse, min, min + glm::vec2(kDepositW, kControls));
}

std::optional<BankWindow::Action> BankWindow::HandleEvent(const SDL_Event& event, glm::vec2 mouse, const Bank& bank, bool& used)
{
    used = false;
    if (!m_open) {
        m_pressed = -1;
        m_dragging = false;
        return std::nullopt;
    }
    // The right-click menu takes the next click, wherever it lands.
    if (m_menuSlot >= 0 && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        const int slot = m_menuSlot;
        const bool over = Inside(mouse, m_menuAt, MenuMax());
        m_menuSlot = -1;
        if (event.button.button == SDL_BUTTON_LEFT) {
            if (const auto count = MenuCountAt(mouse); count && !bank.At(slot).item.empty()) {
                used = true;
                return Action{.kind = Action::Kind::Withdraw, .slot = slot, .count = *count};
            }
        }
        if (over) {
            used = true;
            return std::nullopt;
        }
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE && m_menuSlot >= 0) {
        m_menuSlot = -1;
        used = true;
        return std::nullopt;
    }
    if (event.type == SDL_EVENT_MOUSE_MOTION && m_pressed >= 0) {
        if (glm::distance(mouse, m_pressAt) > 6.0f) m_dragging = true;
        used = m_dragging;
        return std::nullopt;
    }
    if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT && m_pressed >= 0) {
        const int from = m_pressed;
        const bool dragged = m_dragging;
        m_pressed = -1;
        m_dragging = false;
        used = true;
        if (bank.At(from).item.empty()) return std::nullopt;
        if (!dragged) {
            if (SlotAt(mouse) == from) return Action{.kind = Action::Kind::Withdraw, .slot = from, .count = m_amount};
            return std::nullopt;
        }
        // Dropped on a tab: to the end of it, or onto the + to make a new tab (and look at it, unless that
        // emptied the tab it came from, which then goes, moving the rest up).
        if (const auto tab = TabAt(mouse)) {
            if (*tab == Bank::TabOf(from)) return std::nullopt;
            const int to = bank.FirstFree(*tab);
            if (to < 0) return std::nullopt;
            const bool emptiesOld = bank.Used(Bank::TabOf(from)) == 1 && Bank::TabOf(from) > 0;
            m_tab = emptiesOld && Bank::TabOf(from) < *tab ? *tab - 1 : *tab;
            return Action{.kind = Action::Kind::Move, .slot = from, .to = to};
        }
        if (const auto to = SlotAt(mouse); to && *to != from) return Action{.kind = Action::Kind::Move, .slot = from, .to = *to};
        return std::nullopt;
    }
    if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN || !Contains(mouse)) {
        if (event.type == SDL_EVENT_MOUSE_WHEEL && Contains(mouse)) used = true;
        return std::nullopt;
    }
    used = true;
    const bool left = event.button.button == SDL_BUTTON_LEFT, right = event.button.button == SDL_BUTTON_RIGHT;
    if (left && CloseButtonContains(mouse)) {
        Close();
        return std::nullopt;
    }
    if (const auto slot = SlotAt(mouse); slot && !bank.At(*slot).item.empty()) {
        if (right) {
            m_menuSlot = *slot;
            m_menuAt = mouse + glm::vec2(6.0f, 6.0f);
        }
        if (left) {
            m_pressed = *slot;
            m_pressAt = mouse;
        }
        return std::nullopt;
    }
    if (!left) return std::nullopt;
    if (const auto tab = TabAt(mouse); tab && *tab < m_tabs) m_tab = *tab;
    else if (const auto amount = AmountAt(mouse)) m_amount = *amount;
    else if (DepositAllAt(mouse)) return Action{.kind = Action::Kind::DepositAll};
    return std::nullopt;
}

void BankWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const Bank& bank, float time)
{
    if (!m_open || !m_bodyFont || !m_smallFont || !m_headingFont) return;
    canvas.Begin(screenWidth, screenHeight);
    glm::vec2 pageMin, pageMax;
    DrawFrame(canvas, anchor, mouse, pageMin, pageMax);
    m_pageMin = pageMin;
    m_pageMax = pageMax;
    const int dragging = m_dragging ? m_pressed : -1;
    m_tabs = bank.Tabs();
    m_tab = std::min(m_tab, m_tabs - 1);
    if (m_menuSlot >= 0 && bank.At(m_menuSlot).item.empty()) m_menuSlot = -1; // it went

    // The tabs in use, each showing the first thing in it; then a + to drag something onto, for a new tab.
    for (int t = 0; t <= std::min(m_tabs, Bank::kTabs - 1); ++t) {
        const glm::vec2 min = pageMin + glm::vec2(kPad + static_cast<float>(t) * (kTabW + kTabGap), kPad), max = min + glm::vec2(kTabW, kTabH);
        const bool active = t == m_tab, hover = Inside(mouse, min, max);
        const bool target = dragging >= 0 && hover && t != Bank::TabOf(dragging);
        if (t == m_tabs) {
            // The +: faint until something's being dragged.
            canvas.Rect(min, max, target ? kAccentSoft : glm::vec4(0.0f), 8.0f, target ? 2.0f : 1.0f,
                target ? kAccent : (dragging >= 0 ? kBorderStrong : kBorder));
            const glm::vec2 c = (min + max) * 0.5f;
            const glm::vec4 color = dragging >= 0 ? kAccent : kTextFaint;
            canvas.Rect(c - glm::vec2(8.0f, 1.0f), c + glm::vec2(8.0f, 1.0f), color, 1.0f);
            canvas.Rect(c - glm::vec2(1.0f, 8.0f), c + glm::vec2(1.0f, 8.0f), color, 1.0f);
            continue;
        }
        canvas.Rect(min, max, active ? kAccentSoft : (hover ? kCardHover : kCard), 8.0f, target ? 2.0f : 1.0f,
            target ? kAccent : (active ? WithAlpha(kAccent, 0.55f) : kBorder));
        const ItemDef* first = nullptr;
        for (int i = t * Bank::kTabSlots; i < (t + 1) * Bank::kTabSlots && !first; ++i) {
            if (!bank.At(i).item.empty()) first = FindItem(bank.At(i).item);
        }
        if (first) {
            DrawItemIcon(canvas, first->icon, (min + max) * 0.5f, kTabH * 0.95f);
        } else {
            const std::string n = std::to_string(t + 1);
            canvas.Text(*m_headingFont, {(min.x + max.x - m_headingFont->Measure(n)) * 0.5f, (min.y + max.y - m_headingFont->LineHeight()) * 0.5f}, n,
                active ? kAccent : kTextFaint);
        }
        if (active) canvas.Rect({min.x + 14.0f, max.y - 3.0f}, {max.x - 14.0f, max.y - 1.0f}, kAccent, 1.0f);
    }

    // This tab's slots.
    const ItemDef* hovered = nullptr;
    int hoveredCount = 0;
    const glm::vec2 grid = pageMin + glm::vec2(kPad, kPad + kTabH + 12.0f);
    for (int i = 0; i < Bank::kTabSlots; ++i) {
        const int index = m_tab * Bank::kTabSlots + i;
        const glm::vec2 min = grid + glm::vec2(static_cast<float>(i % kColumns), static_cast<float>(i / kColumns)) * (kSlot + kGap), max = min + kSlot;
        const Bank::Slot& slot = bank.At(index);
        const ItemDef* item = slot.item.empty() ? nullptr : FindItem(slot.item);
        const bool hover = Inside(mouse, min, max);
        const bool target = dragging >= 0 && hover && index != dragging;
        const float flash = item && slot.item == m_flashItem ? std::max(0.0f, 1.0f - (time - m_flashTime) / 1.5f) : 0.0f;
        canvas.Rect(min, max, hover && (item || target) ? kCardHover : kCard, 7.0f, target ? 2.0f : 1.0f + flash,
            target ? kAccent : (flash > 0.0f ? WithAlpha(kAccent, 0.4f + 0.6f * flash) : (hover && item ? kBorderStrong : kBorder)));
        if (!item || index == dragging) continue;
        DrawItemIcon(canvas, item->icon, (min + max) * 0.5f + glm::vec2(0.0f, 2.0f), kSlot * 1.05f);
        if (slot.count > 1) {
            const std::string count = Short(slot.count);
            canvas.TextHalo(*m_smallFont, {max.x - m_smallFont->Measure(count) - 5.0f, max.y - m_smallFont->LineHeight() - 2.0f}, count,
                slot.count >= 100'000 ? kSuccess : kText, {0.0f, 0.0f, 0.0f, 0.85f}, 1.5f);
        }
        if (hover && dragging < 0 && m_menuSlot < 0) {
            hovered = item;
            hoveredCount = slot.count;
        }
    }

    // Along the bottom: how many a click moves, and Deposit bag.
    {
        const float top = grid.y + kGridH + 12.0f;
        canvas.Text(*m_smallFont, {pageMin.x + kPad, top + (kControls - m_smallFont->LineHeight()) * 0.5f}, "Take / put", kTextDim);
        for (int i = 0; i < 4; ++i) {
            const glm::vec2 min(pageMin.x + kPad + 70.0f + static_cast<float>(i) * (kAmountW + 4.0f), top), max = min + glm::vec2(kAmountW, kControls);
            const bool active = kAmounts[i] == m_amount, hover = Inside(mouse, min, max);
            canvas.Rect(min, max, active ? kAccent : (hover ? kCardHover : kCard), 7.0f, active ? 0.0f : 1.0f, kBorder);
            const std::string label = kAmounts[i] == 0 ? "All" : std::to_string(kAmounts[i]);
            canvas.Text(*m_bodyFont, {(min.x + max.x - m_bodyFont->Measure(label)) * 0.5f, (min.y + max.y - m_bodyFont->LineHeight()) * 0.5f}, label,
                active ? kOnAccent : kText);
        }
        const glm::vec2 min(pageMax.x - kPad - kDepositW, top), max = min + glm::vec2(kDepositW, kControls);
        const bool hover = Inside(mouse, min, max);
        canvas.Rect(min, max, hover ? kCardHover : kCard, 7.0f, 1.0f, hover ? kAccent : kBorderStrong);
        const std::string label = "Deposit bag";
        canvas.Text(*m_bodyFont, {(min.x + max.x - m_bodyFont->Measure(label)) * 0.5f, (min.y + max.y - m_bodyFont->LineHeight()) * 0.5f}, label, kText);
    }

    // How full the bank is, across every tab.
    {
        int used = 0;
        for (int t = 0; t < Bank::kTabs; ++t) used += bank.Used(t);
        const std::string text = std::format("{} / {} used", used, Bank::kSlots);
        canvas.Text(*m_smallFont, {(pageMin.x + pageMax.x - m_smallFont->Measure(text)) * 0.5f, pageMax.y - 6.0f - m_smallFont->LineHeight()}, text, kTextFaint);
    }

    // The item being dragged, under the mouse.
    if (dragging >= 0) {
        if (const ItemDef* def = FindItem(bank.At(dragging).item)) DrawItemIcon(canvas, def->icon, mouse, kSlot * 1.1f);
    }

    // The right-click menu: Withdraw-1, -5, -10, -All.
    if (m_menuSlot >= 0) {
        const glm::vec2 min = m_menuAt, max = MenuMax();
        canvas.Shadow(min, max, kShadow, 10.0f, 12.0f);
        canvas.Rect(min, max, kPanelSolid, 10.0f, 1.0f, kBorderStrong);
        const ItemDef* def = FindItem(bank.At(m_menuSlot).item);
        canvas.Text(*m_headingFont, {min.x + 12.0f, min.y + 8.0f}, def ? def->name : "", kText);
        const float top = min.y + m_headingFont->LineHeight() + 14.0f;
        canvas.Rect({min.x + 8.0f, top - 4.0f}, {max.x - 8.0f, top - 3.0f}, kBorder, 0.0f);
        for (int i = 0; i < 4; ++i) {
            const glm::vec2 rmin(min.x + 4.0f, top + static_cast<float>(i) * kMenuRow), rmax(max.x - 4.0f, rmin.y + kMenuRow);
            if (Inside(mouse, rmin, rmax)) canvas.Rect(rmin, rmax, kCardHover, 6.0f);
            const std::string label = kAmounts[i] == 0 ? "Withdraw-All" : std::format("Withdraw-{}", kAmounts[i]);
            canvas.Text(*m_bodyFont, {rmin.x + 8.0f, rmin.y + (kMenuRow - m_bodyFont->LineHeight()) * 0.5f}, label, kText);
        }
    }

    // Tooltip under the mouse: name, the exact count, and what clicking does.
    if (hovered) {
        const std::string title = hoveredCount > 1 ? hovered->name + " \xC3\x97" + Grouped(hoveredCount) : hovered->name;
        const std::string take = m_amount == 0 ? "Click to take them all out" : std::format("Click to take {} out", m_amount);
        const std::string more = "Right-click for more  \xC2\xB7  drag to move";
        const std::string worth = game::WorthText(hovered->id, hoveredCount);
        const std::vector<std::string> gives = GearLines(*hovered);
        const float w = std::max({m_headingFont->Measure(title), m_smallFont->Measure(take), m_smallFont->Measure(more), m_smallFont->Measure(worth)}) + 24.0f;
        const float h = m_headingFont->LineHeight() + ((worth.empty() ? 2.0f : 3.0f) + static_cast<float>(gives.size())) * m_smallFont->LineHeight() + 24.0f;
        glm::vec2 tmin = mouse + glm::vec2(16.0f, 18.0f);
        tmin.x = std::min(tmin.x, static_cast<float>(screenWidth) - w - 8.0f);
        tmin.y = std::min(tmin.y, static_cast<float>(screenHeight) - h - 8.0f);
        const glm::vec2 tmax = tmin + glm::vec2(w, h);
        canvas.Shadow(tmin, tmax, kShadow, 10.0f, 12.0f);
        canvas.Rect(tmin, tmax, kPanelSolid, 10.0f, 1.0f, kBorderStrong);
        float y = tmin.y + 10.0f;
        canvas.Text(*m_headingFont, {tmin.x + 12.0f, y}, title, kText);
        y += m_headingFont->LineHeight() + 2.0f;
        for (const std::string& l : gives) {
            canvas.Text(*m_smallFont, {tmin.x + 12.0f, y}, l, l.front() == '+' ? kSuccess : kText);
            y += m_smallFont->LineHeight();
        }
        if (!worth.empty()) {
            canvas.Text(*m_smallFont, {tmin.x + 12.0f, y}, worth, kCoin);
            y += m_smallFont->LineHeight();
        }
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, y}, take, kAccent);
        y += m_smallFont->LineHeight();
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, y}, more, kTextFaint);
    }
    canvas.End();
}

} // namespace mv
