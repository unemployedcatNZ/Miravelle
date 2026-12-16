#pragma once

#include "SidePanel.h"
#include "miravelle/shared/game/Inventory.h"

#include <optional>

namespace mv {

// The Bag (B): the player's 28 slots, four across, with each item's picture and stack count.
// Hovering an item shows its name and description.
class BagWindow : public SidePanel {
public:
    explicit BagWindow(const std::string& assetsDirectory);

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const Inventory& bag, float time);
    // Briefly highlights a slot holding this item (something was just added).
    void Flash(const std::string& item, float time);
    // The bag slot under the mouse (as last drawn), if it holds something.
    std::optional<int> SlotAt(glm::vec2 mouse, const Inventory& bag) const;

private:
    std::string m_flashItem;
    float m_flashTime = -100.0f;
    glm::vec2 m_pageMin{0.0f};
};

} // namespace mv
