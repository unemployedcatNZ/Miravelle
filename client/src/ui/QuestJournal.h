#pragma once

#include "miravelle/shared/game/Quest.h"

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// The Quest Log (Q): a leather-bound journal. The left page lists your quests under Active and
// Completed tabs; the right page shows the chosen quest's story so far and its objectives.
class QuestJournal {
public:
    explicit QuestJournal(const std::string& assetsDirectory);

    void Open(const QuestLog& quests);
    void Close()
    {
        m_open = false;
        m_confirming.clear();
    }
    // A quest the player has just chosen to abandon (and confirmed), once.
    std::optional<std::string> TakeAbandoned();
    // Esc while the "are you sure?" card is up dismisses just the card. True if it did.
    bool CancelConfirm();
    bool IsOpen() const { return m_open; }

    // Mouse input. Returns true if the journal used it (the click was on the journal).
    bool HandleClick(glm::vec2 pixel, const QuestLog& quests);
    // The mouse wheel over the quest list scrolls it. Returns true if it did (the wheel was over the journal).
    bool HandleWheel(glm::vec2 pixel, float steps);
    bool Contains(glm::vec2 pixel) const;

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, const QuestLog& quests);

private:
    enum class Tab { Active, Completed };
    struct Row {
        glm::vec2 min, max;
        std::string id;
    };

    void LoadFonts(float scale);
    std::vector<const Quest*> Listed(const QuestLog& quests, Tab tab) const;
    void SelectFirst(const QuestLog& quests);
    std::vector<std::string> Wrap(const Font& font, const std::string& text, float width) const;

    std::string m_assets;
    std::unique_ptr<Font> m_titleFont, m_headingFont, m_bodyFont, m_smallFont;
    float m_fontScale = 0.0f;

    bool m_open = false;
    Tab m_tab = Tab::Active;
    std::string m_selected; // quest id

    // Where things were drawn last frame, for clicks.
    glm::vec2 m_panelMin{0.0f}, m_panelMax{0.0f}, m_closeMin{0.0f}, m_closeMax{0.0f};
    glm::vec2 m_tabMin[2]{}, m_tabMax[2]{};
    std::vector<Row> m_rows;
    float m_scroll = 0.0f;                             // how far the quest list is scrolled down (pixels)
    float m_maxScroll = 0.0f;                          // as far as it can go, as last drawn
    glm::vec2 m_listMin{0.0f}, m_listMax{0.0f};        // the scrolling part of the list
    glm::vec2 m_abandonMin{0.0f}, m_abandonMax{0.0f}; // the Abandon Quest button (zero size when there isn't one)
    std::string m_confirming;                         // the quest being asked about, or empty
    glm::vec2 m_yesMin{0.0f}, m_yesMax{0.0f}, m_noMin{0.0f}, m_noMax{0.0f};
    std::optional<std::string> m_abandoned;
};

} // namespace mv
