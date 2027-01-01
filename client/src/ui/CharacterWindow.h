#pragma once

#include "SidePanel.h"
#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Game.h"

#include <array>
#include <optional>

union SDL_Event;

namespace mv {

// Character (C): who you are, your level, the gear you're wearing and holding, and your stats with what they come to.
// Clicking a piece of gear takes it off and puts it in the Bag.
// What the window shows under Stats that only the fight knows (the rest comes from the character).
struct CharacterStats {
    int health = 0, maxHealth = 0;
    int mana = 0, maxMana = 0;
};

class CharacterWindow : public SidePanel {
public:
    explicit CharacterWindow(const std::string& assetsDirectory);

    // `portrait`: a texture of the character, rendered at PortraitSize() (0 for none).
    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const std::string& name,
        const game::Character& character, unsigned portrait, game::Role role = game::Role::Player, const CharacterStats& stats = {});
    // The size of the picture of the character, in pixels (as last drawn).
    glm::ivec2 PortraitSize() const { return m_portraitSize; }
    // Dragging across the picture turns the character. Returns true if the event was used.
    bool HandleDrag(const SDL_Event& event, glm::vec2 mouse);
    float PortraitYaw() const { return m_yaw; }
    // The equipment slot under the mouse, if it holds something (as last drawn).
    std::optional<EquipSlot> GearAt(glm::vec2 mouse) const;
    // The toolbelt slot under the mouse, if it holds a tool (as last drawn).
    std::optional<ToolKind> ToolAt(glm::vec2 mouse) const;

private:
    std::array<glm::vec4, kEquipSlots> m_slotRects{}; // min.xy, max.xy
    std::array<bool, kEquipSlots> m_filled{};
    std::array<glm::vec4, kToolKinds> m_toolRects{};
    std::array<bool, kToolKinds> m_toolFilled{};
    glm::vec2 m_portraitMin{0.0f}, m_portraitMax{0.0f};
    glm::ivec2 m_portraitSize{0};
    float m_yaw = 0.0f; // radians; 0 faces the viewer
    bool m_dragging = false;
    float m_dragX = 0.0f;
};

} // namespace mv
