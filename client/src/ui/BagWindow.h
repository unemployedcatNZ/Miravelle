#pragma once
#include "Layout.h"

#include "SidePanel.h"
#include "miravelle/shared/game/Inventory.h"

#include <optional>
#include <string>
#include <vector>

namespace mv {

// The Bag (B): the player's 28 slots, four across, with each item's picture and stack count.
// Hovering an item shows its name and description; right-clicking one opens a little menu (Equip, Eat, Drop).
// Coins aren't kept in the bag: the coin pouch along the bottom holds them all.
class BagWindow : public SidePanel {
public:
    explicit BagWindow(const std::string& assetsDirectory);

    // `coins`: what's in the coin pouch, shown along the bottom.
    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const Inventory& bag, std::int64_t coins, float time);
    // Briefly highlights a slot holding this item (something was just added).
    void Flash(const std::string& item, float time);
    // The bag slot under the mouse (as last drawn), if it holds something.
    std::optional<int> SlotAt(glm::vec2 mouse, const Inventory& bag) const;

    // The right-click menu for one slot.
    // With the bank open, it offers to deposit instead: Deposit-1, -5, -10 and -All.
    enum class Choice { Equip, Eat, Drop, Deposit1, Deposit5, Deposit10, DepositAll };
    // How many a Deposit choice puts in (0: all).
    static int DepositCount(Choice choice);
    // The bank is open beside the bag: clicks deposit, and the menu offers Deposit.
    void SetBanking(bool banking) { m_banking = banking; }
    void OpenMenu(int slot, glm::vec2 at) { m_menuSlot = slot; m_menuAt = at; m_menuBox = {}; m_hits.clear(); }
    void CloseMenu() { m_menuSlot = -1; }
    bool MenuOpen() const { return m_open && m_menuSlot >= 0; }
    int MenuSlot() const { return m_menuSlot; }
    bool MenuContains(glm::vec2 mouse) const;
    // The choice under the mouse in the open menu, if any.
    std::optional<Choice> MenuChoiceAt(glm::vec2 mouse, const Inventory& bag) const;

private:
    bool m_banking = false;
    std::string m_flashItem;
    float m_flashTime = -100.0f;
    glm::vec2 m_pageMin{0.0f};
    int m_menuSlot = -1;
    glm::vec2 m_menuAt{0.0f};
    struct MenuRow {
        Choice choice;
        std::string label;
    };
    std::vector<MenuRow> MenuRows(const Inventory& bag) const;
    ui::Bounds m_menuBox;
    std::vector<std::pair<ui::Bounds, Choice>> m_hits;
};

} // namespace mv
