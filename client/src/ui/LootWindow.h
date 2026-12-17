#pragma once

#include "SidePanel.h"
#include "miravelle/shared/game/Combat.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// What's on a corpse you're looting: one row per item (click to take it) and a Take all button.
// It opens beside the cursor and closes once the corpse is empty or you walk away.
class LootWindow : public SidePanel {
public:
    explicit LootWindow(const std::string& assetsDirectory);

    // Shows a corpse's loot, titled with what it was ("Goblin Raider").
    void Show(std::uint32_t creature, std::string name, std::vector<game::LootItem> items, glm::vec2 near);
    // New contents for the corpse being shown (after taking something); closes when there's nothing left.
    void Update(std::uint32_t creature, std::vector<game::LootItem> items);
    void Hide();
    std::uint32_t Creature() const { return m_open ? m_creature : 0; }

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse);

    // What a click here takes: an item's index, -1 for Take all; nothing if it's not on a row or the button.
    std::optional<int> TakeAt(glm::vec2 mouse) const;

private:
    void Layout(int screenWidth, int screenHeight);
    glm::vec2 RowMin(std::size_t i) const;

    std::uint32_t m_creature = 0;
    std::vector<game::LootItem> m_items;
    glm::vec2 m_near{0.0f};
    glm::vec2 m_buttonMin{0.0f}, m_buttonMax{0.0f};
};

} // namespace mv
