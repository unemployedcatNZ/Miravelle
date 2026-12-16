#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace mv {

// A conversation panel along the bottom of the screen: a framed portrait of the speaker (talking while their
// words appear), their name, their words (wrapped and revealed a few letters at a time), and a Continue button.
class DialogueBox {
public:
    explicit DialogueBox(const std::string& assetsDirectory);

    void Open(std::string speaker, std::vector<std::string> pages);
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    // True once the last page has been read (not if the conversation was cut short).
    bool Finished() const { return m_finished; }
    const std::string& Speaker() const { return m_speaker; }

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
    // True if the pixel is over the Continue button.
    bool ButtonContains(glm::vec2 pixel) const;

private:
    void LoadFonts(float scale);
    std::vector<std::string> Wrap(const std::string& text, float width) const;
    std::size_t VisibleCharacters() const;

    std::string m_assets;
    std::unique_ptr<Font> m_nameFont, m_bodyFont, m_buttonFont;
    float m_fontScale = 0.0f;

    bool m_open = false;
    bool m_finished = false;
    std::string m_speaker;
    std::vector<std::string> m_pages;
    std::size_t m_page = 0;
    float m_time = 0.0f; // since the page started
    bool m_revealed = false;

    glm::ivec2 m_portraitSize{0};
    glm::vec2 m_panelMin{0.0f}, m_panelMax{0.0f}, m_buttonMin{0.0f}, m_buttonMax{0.0f};
};

} // namespace mv
