#include "DialogueBox.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

constexpr float kLettersPerSecond = 55.0f;

const glm::vec4 kInk{0.24f, 0.15f, 0.08f, 1.0f};
const glm::vec4 kInkFaded{0.24f, 0.15f, 0.08f, 0.55f};
const glm::vec4 kRedInk{0.55f, 0.13f, 0.08f, 1.0f};
const glm::vec4 kPaper{0.93f, 0.86f, 0.7f, 0.97f};
const glm::vec4 kPaperLight{0.97f, 0.92f, 0.8f, 1.0f};
const glm::vec4 kPaperDark{0.84f, 0.74f, 0.55f, 1.0f};
const glm::vec4 kLeather{0.17f, 0.1f, 0.055f, 0.96f};
const glm::vec4 kGilt{0.62f, 0.47f, 0.24f, 1.0f};

// Number of UTF-8 characters (not bytes) in a string.
std::size_t Characters(const std::string& s)
{
    return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

// The first `count` characters of a UTF-8 string.
std::string Prefix(const std::string& s, std::size_t count)
{
    std::size_t i = 0;
    for (std::size_t seen = 0; i < s.size(); ++i) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) {
            if (seen == count) {
                break;
            }
            ++seen;
        }
    }
    return s.substr(0, i);
}

} // namespace

DialogueBox::DialogueBox(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void DialogueBox::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_nameFont = Font::Load(dir + "Cinzel.ttf", std::round(24.0f * scale));
    m_bodyFont = Font::Load(dir + "EBGaramond.ttf", std::round(22.0f * scale));
    m_buttonFont = Font::Load(dir + "EBGaramond.ttf", std::round(17.0f * scale));
    m_fontScale = scale;
}

void DialogueBox::Open(std::string speaker, std::vector<std::string> pages)
{
    m_speaker = std::move(speaker);
    m_pages = std::move(pages);
    m_page = 0;
    m_time = 0.0f;
    m_revealed = false;
    m_finished = false;
    m_open = !m_pages.empty();
}

std::size_t DialogueBox::VisibleCharacters() const
{
    if (m_revealed || m_page >= m_pages.size()) {
        return static_cast<std::size_t>(-1);
    }
    return static_cast<std::size_t>(m_time * kLettersPerSecond);
}

void DialogueBox::Advance()
{
    if (!m_open) {
        return;
    }
    if (!m_revealed && VisibleCharacters() < Characters(m_pages[m_page])) {
        m_revealed = true; // first press shows the whole page
        return;
    }
    MV_DEBUG("Dialogue with {}: page {} of {} done", m_speaker, m_page + 1, m_pages.size());
    if (++m_page >= m_pages.size()) {
        m_open = false;
        m_finished = true;
        return;
    }
    m_time = 0.0f;
    m_revealed = false;
}

std::vector<std::string> DialogueBox::Wrap(const std::string& text, float width) const
{
    std::vector<std::string> lines;
    std::string line;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find(' ', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string word = text.substr(start, end - start);
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && m_bodyFont->Measure(candidate) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        start = end + 1;
    }
    if (!line.empty()) {
        lines.push_back(line);
    }
    return lines;
}

bool DialogueBox::Contains(glm::vec2 p) const
{
    return m_open && p.x >= m_panelMin.x && p.y >= m_panelMin.y && p.x < m_panelMax.x && p.y < m_panelMax.y;
}

bool DialogueBox::ButtonContains(glm::vec2 p) const
{
    return m_open && p.x >= m_buttonMin.x && p.y >= m_buttonMin.y && p.x < m_buttonMax.x && p.y < m_buttonMax.y;
}

void DialogueBox::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse)
{
    if (!m_open) {
        return;
    }
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    if (std::abs(s - m_fontScale) > 0.04f) {
        LoadFonts(s);
    }
    if (!m_nameFont || !m_bodyFont || !m_buttonFont) {
        return;
    }

    const float width = std::min(760.0f * s, w - 40.0f * s);
    const float height = 190.0f * s;
    m_panelMin = {(w - width) * 0.5f, h - height - 26.0f * s};
    m_panelMax = m_panelMin + glm::vec2(width, height);

    canvas.Begin(screenWidth, screenHeight);
    // Leather backing with a gilt edge, and the parchment page inside it.
    canvas.Rect(m_panelMin + 4.0f * s, m_panelMax + 4.0f * s, {0.0f, 0.0f, 0.0f, 0.35f}, 12.0f * s);
    canvas.Rect(m_panelMin, m_panelMax, kLeather, 12.0f * s, 2.0f * s, kGilt);
    const glm::vec2 pageMin = m_panelMin + 8.0f * s, pageMax = m_panelMax - 8.0f * s;
    canvas.Rect(pageMin, pageMax, kPaper, 7.0f * s, 1.0f * s, kInkFaded);

    // Speaker's name on a small banner over the top edge.
    const float nameWidth = m_nameFont->Measure(m_speaker) + 44.0f * s;
    const glm::vec2 bannerMin(pageMin.x + 22.0f * s, m_panelMin.y - 18.0f * s);
    const glm::vec2 bannerMax = bannerMin + glm::vec2(nameWidth, 40.0f * s);
    canvas.Rect(bannerMin + 2.0f * s, bannerMax + 2.0f * s, {0.0f, 0.0f, 0.0f, 0.3f}, 7.0f * s);
    canvas.Rect(bannerMin, bannerMax, kPaperLight, 7.0f * s, 2.0f * s, kInk);
    canvas.Text(*m_nameFont, {bannerMin.x + 22.0f * s, (bannerMin.y + bannerMax.y) * 0.5f - m_nameFont->LineHeight() * 0.5f}, m_speaker, kRedInk);

    // The words, wrapped, appearing a few letters at a time.
    const float textLeft = pageMin.x + 30.0f * s;
    const float textWidth = pageMax.x - pageMin.x - 60.0f * s;
    std::size_t budget = VisibleCharacters();
    float y = pageMin.y + 34.0f * s;
    for (const std::string& line : Wrap(m_pages[m_page], textWidth)) {
        if (budget == 0) {
            break;
        }
        const std::size_t count = Characters(line);
        canvas.Text(*m_bodyFont, {textLeft, y}, budget >= count ? line : Prefix(line, budget), kInk);
        budget = budget >= count ? budget - count : 0;
        y += m_bodyFont->LineHeight() * 1.08f;
    }

    // Continue (or Farewell on the last page), with the page count beside it.
    const bool last = m_page + 1 >= m_pages.size();
    const std::string label = last ? "Farewell" : "Continue";
    const float bw = m_buttonFont->Measure(label) + 36.0f * s;
    m_buttonMax = pageMax - glm::vec2(18.0f * s, 14.0f * s);
    m_buttonMin = m_buttonMax - glm::vec2(bw, 34.0f * s);
    const bool hovered = ButtonContains(mouse);
    canvas.Rect(m_buttonMin, m_buttonMax, hovered ? kRedInk : kPaperLight, 6.0f * s, 1.5f * s, hovered ? kRedInk : kInk);
    canvas.Text(*m_buttonFont, {m_buttonMin.x + 18.0f * s, (m_buttonMin.y + m_buttonMax.y) * 0.5f - m_buttonFont->LineHeight() * 0.5f}, label,
        hovered ? kPaperLight : kInk);
    const std::string hint = m_pages.size() > 1 ? std::to_string(m_page + 1) + " / " + std::to_string(m_pages.size()) + "    Space to continue"
                                                : "Space to continue";
    canvas.Text(*m_buttonFont, {textLeft, (m_buttonMin.y + m_buttonMax.y) * 0.5f - m_buttonFont->LineHeight() * 0.5f}, hint, kInkFaded);
    canvas.End();
}

} // namespace mv
