#pragma once
#include "Layout.h"

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include "miravelle/shared/game/Content.h"

#include <glm/glm.hpp>

#include <memory>
#include <map>
#include <string>
#include <vector>

namespace mv {

// A conversation panel along the bottom of the screen: a framed portrait of the speaker (talking while their
// words appear), their name, their words (wrapped and revealed a few letters at a time), and a Continue button.
class DialogueBox {
public:
    explicit DialogueBox(const std::string& assetsDirectory);

    // `questions`: things to ask about, as buttons on the last page. Each answer is heard out, then it's back to the
    // last page (where the rest can still be asked).
    void Open(std::string speaker, std::vector<std::string> pages, std::vector<game::QuestQuestion> questions = {});
    // Ends the conversation that's open in a choice: a button that says `accept`, pressed on purpose (no key does it),
    // or one to think it over, which leaves it unfinished.
    void Offer(std::string accept) { m_offer = std::move(accept); }
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    // True once the last page has been read (not if the conversation was cut short).
    bool Finished() const { return m_finished; }
    const std::string& Speaker() const { return m_speaker; }
    // A page can be spoken by someone else in the conversation: "@queen_aveline: words" (an NPC id, or "you" for the
    // player). `names` turns those ids into the names shown. CurrentTag() is the id for the page now showing ("" for
    // the one being talked to).
    void SetNames(std::map<std::string, std::string> names) { m_names = std::move(names); }
    std::string CurrentTag() const;

    // Shows the rest of the page if it's still appearing, otherwise moves to the next page
    // (closing after the last one).
    void Advance();

    void Update(float deltaSeconds) { m_time += deltaSeconds; }
    // `portrait`: a texture of the speaker's face (0 for none), sized as PortraitSize() asks.
    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, unsigned portrait = 0);
    // True while the words are still appearing (the speaker's mouth should move).
    bool Speaking() const;
    // The size, in pixels, the portrait is drawn at (from the last Draw).
    glm::ivec2 PortraitSize() const { return m_portraitSize; }

    // True if the pixel is over the panel (clicks there belong to the dialogue, not the world).
    bool Contains(glm::vec2 pixel) const;
    // A click on the panel: answers the choice, asks a question, or else moves on.
    void Click(glm::vec2 pixel);
    // Asks the question whose button is under the pixel. True if there was one.
    bool AskAt(glm::vec2 pixel);
    void Scroll(float steps);
    // Asks a question by its button text (developer shortcuts). True if it could be asked now.
    bool Ask(const std::string& ask);

private:
    void LoadFonts(float scale);
    void ResetLayout();
    std::size_t VisibleCharacters() const;
    std::map<std::string, std::string> m_names;

    std::string m_assets;
    std::unique_ptr<Font> m_nameFont, m_bodyFont, m_buttonFont;
    float m_fontScale = 0.0f;

    bool m_open = false;
    bool m_finished = false;
    std::string m_speaker;
    std::vector<std::string> m_pages;
    std::string m_offer; // the choice at the end (none: just a farewell)
    std::size_t m_page = 0;
    float m_time = 0.0f; // since the page started
    bool m_revealed = false;

    std::vector<game::QuestQuestion> m_questions;
    std::vector<bool> m_asked;
    std::vector<ui::Bounds> m_questionRects;
    ui::ScrollArea m_content;
    ui::Bounds m_up, m_down;
    float m_bodyEnd = 0;
    std::vector<std::string> m_returnPages;  // while answering: the conversation to go back to (its last page)
    bool QuestionsShowing() const;
    bool Offering() const; // the choice is on screen
    void AskIndex(std::size_t i);

    glm::ivec2 m_portraitSize{0};
    glm::vec2 m_panelMin{0.0f}, m_panelMax{0.0f}, m_buttonMin{0.0f}, m_buttonMax{0.0f};
    ui::Bounds m_think; // "Let me think"
};

} // namespace mv
