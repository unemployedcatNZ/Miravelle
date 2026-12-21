#pragma once

#include "SidePanel.h"
#include "miravelle/shared/game/Inventory.h"

#include <optional>

union SDL_Event;

namespace mv {

// The Bank, opened by a teller at the Bank of Brightwater. It sits beside the Bag:
//  - a row of tabs along the top (each shows the first thing in it); click one to look in it. There's one to begin
//    with; drag an item onto the + after the last to make a new tab. A tab you empty goes;
//  - that tab's slots, ten across. Everything stacks here, however many;
//  - along the bottom, how many a click moves (1, 5, 10 or All) and Deposit bag.
// Click an item to take that many out; right-click for Withdraw-1, -5, -10 and -All. Clicking in the Bag while the bank is open
// puts things in. Drag an item onto another slot to swap them, or onto a tab to move it there.
class BankWindow : public SidePanel {
public:
    explicit BankWindow(const std::string& assetsDirectory);

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const Bank& bank, float time);

    void Close()
    {
        SidePanel::Close();
        m_pressed = m_menuSlot = -1;
        m_dragging = false;
    }

    // What the player asked the bank to do.
    struct Action {
        enum class Kind { Withdraw, Move, DepositAll } kind = Kind::Withdraw;
        int slot = 0;  // Withdraw, Move: from (across the whole bank)
        int to = 0;    // Move
        int count = 0; // Withdraw: how many (0: all)
    };
    // Mouse events over the window: picking tabs and amounts, dragging, and clicks that do something.
    // `used` is set when the event belonged to the bank (even if nothing came of it).
    std::optional<Action> HandleEvent(const SDL_Event& event, glm::vec2 mouse, const Bank& bank, bool& used);

    int Tab() const { return m_tab; }
    // How many a click moves: 1, 5 or 10, or 0 for all.
    int Amount() const { return m_amount; }
    // Briefly highlights the slot holding this item (it just went in).
    void Flash(const std::string& item, float time);

private:
    std::optional<int> SlotAt(glm::vec2 mouse) const; // a slot of the current tab, across the whole bank
    std::optional<int> TabAt(glm::vec2 mouse) const; // a tab in use, or the + (Tabs()) to make a new one
    // The right-click menu on a bank slot.
    std::optional<int> MenuCountAt(glm::vec2 mouse) const; // the Withdraw choice under the mouse: 1, 5, 10 or 0 (all)
    glm::vec2 MenuMax() const;
    int m_menuSlot = -1;
    glm::vec2 m_menuAt{0.0f};
    int m_tabs = 1; // as last drawn
    std::optional<int> AmountAt(glm::vec2 mouse) const;
    bool DepositAllAt(glm::vec2 mouse) const;

    glm::vec2 m_pageMin{0.0f}, m_pageMax{0.0f};
    int m_tab = 0;
    int m_amount = 1;
    int m_pressed = -1;          // the slot the left button went down on
    glm::vec2 m_pressAt{0.0f};
    bool m_dragging = false;
    std::string m_flashItem;
    float m_flashTime = -100.0f;
};

} // namespace mv
