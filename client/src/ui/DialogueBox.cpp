#include "DialogueBox.h"

#include "Theme.h"
#include "miravelle/shared/Log.h"

#include <algorithm>
#include <cmath>

namespace mv {

using namespace ui;

namespace {

constexpr float kLettersPerSecond = 55.0f;

// Number of UTF-8 characters (not bytes) in a string.
// "@id: words" -> id and words; anything else -> no id, all of it words.
std::pair<std::string, std::string> SplitSpeaker(const std::string& page)
{
    if (page.size() > 1 && page[0] == '@') {
        if (const std::size_t colon = page.find(':'); colon != std::string::npos && colon < 40) {
            std::size_t start = colon + 1;
            while (start < page.size() && page[start] == ' ') ++start;
            return {page.substr(1, colon - 1), page.substr(start)};
        }
    }
    return {"", page};
}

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
    m_nameFont = Font::Load(dir + kFontDisplay, std::round(20.0f * scale));
    m_bodyFont = Font::Load(dir + "EBGaramond.ttf", std::round(23.0f * scale));
    m_buttonFont = Font::Load(dir + kFontMedium, std::round(14.5f * scale));
    m_fontScale = scale;
}

void DialogueBox::Open(std::string speaker, std::vector<std::string> pages, std::vector<game::QuestQuestion> questions)
{
    m_speaker = std::move(speaker);
    m_pages = std::move(pages);
    m_questions = std::move(questions);
    m_asked.assign(m_questions.size(), false);
    m_questionRects.assign(m_questions.size(), glm::vec4(0.0f));
    m_returnPages.clear();
    m_page = 0;
    m_time = 0.0f;
    m_revealed = false;
    m_finished = false;
    m_open = !m_pages.empty();
}

std::string DialogueBox::CurrentTag() const
{
    return m_open && m_page < m_pages.size() ? SplitSpeaker(m_pages[m_page]).first : std::string();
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
    if (!m_revealed && VisibleCharacters() < Characters(SplitSpeaker(m_pages[m_page]).second)) {
        m_revealed = true; // first press shows the whole page
        return;
    }
    MV_DEBUG("Dialogue with {}: page {} of {} done", m_speaker, m_page + 1, m_pages.size());
    if (++m_page >= m_pages.size()) {
        if (!m_returnPages.empty()) {
            // Answered: back to where they were, the last page shown whole.
            m_pages = std::move(m_returnPages);
            m_returnPages.clear();
            m_page = m_pages.size() - 1;
            m_time = 0.0f;
            m_revealed = true;
            return;
        }
        m_open = false;
        m_finished = true;
        return;
    }
    m_time = 0.0f;
    m_revealed = false;
}

bool DialogueBox::QuestionsShowing() const
{
    return m_open && m_returnPages.empty() && m_page + 1 >= m_pages.size() && !m_questions.empty();
}

void DialogueBox::AskIndex(std::size_t i)
{
    MV_DEBUG("Asked {}: {}", m_speaker, m_questions[i].ask);
    m_asked[i] = true;
    m_returnPages = std::move(m_pages);
    m_pages = m_questions[i].pages;
    m_page = 0;
    m_time = 0.0f;
    m_revealed = false;
}

bool DialogueBox::AskAt(glm::vec2 p)
{
    if (!QuestionsShowing()) return false;
    for (std::size_t i = 0; i < m_questions.size(); ++i) {
        const glm::vec4& r = m_questionRects[i];
        if (!m_asked[i] && r.z > r.x && Inside(p, {r.x, r.y}, {r.z, r.w})) {
            AskIndex(i);
            return true;
        }
    }
    return false;
}

bool DialogueBox::Ask(const std::string& ask)
{
    if (!m_open || !m_returnPages.empty()) return false;
    for (std::size_t i = 0; i < m_questions.size(); ++i) {
        if (m_questions[i].ask == ask && !m_asked[i]) {
            m_page = m_pages.empty() ? 0 : m_pages.size() - 1; // jump to the last page, where it's asked
            AskIndex(i);
            return true;
        }
    }
    return false;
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

bool DialogueBox::Speaking() const
{
    return m_open && m_page < m_pages.size() && VisibleCharacters() < Characters(SplitSpeaker(m_pages[m_page]).second);
}

bool DialogueBox::Contains(glm::vec2 p) const
{
    return m_open && p.x >= m_panelMin.x && p.y >= m_panelMin.y && p.x < m_panelMax.x && p.y < m_panelMax.y;
}

bool DialogueBox::ButtonContains(glm::vec2 p) const
{
    return m_open && p.x >= m_buttonMin.x && p.y >= m_buttonMin.y && p.x < m_buttonMax.x && p.y < m_buttonMax.y;
}

void DialogueBox::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, unsigned portrait)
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

    const float width = std::min(900.0f * s, w - 40.0f * s);
    const float frame = 138.0f * s;
    const float textWidth = width - frame - 92.0f * s;
    const auto lines = Wrap(SplitSpeaker(m_pages[m_page]).second, textWidth);
    const float lineStep = m_bodyFont->LineHeight() * 1.08f;
    const float height = std::max(206.0f * s, 117.0f * s + m_nameFont->LineHeight() + lineStep * static_cast<float>(lines.size()));
    m_panelMin = {(w - width) * 0.5f, h - height - 120.0f * s}; // well above the experience bar and a future action bar
    m_panelMax = m_panelMin + glm::vec2(width, height);

    canvas.Begin(screenWidth, screenHeight);
    Panel(canvas, m_panelMin, m_panelMax, s, 16.0f);
    const glm::vec2 pageMax = m_panelMax - 8.0f * s;

    // A miniature painted into the inner ring of an astrolabe.
    const glm::vec2 centre(m_panelMin.x + frame * 0.5f + 26.0f * s, m_panelMin.y + height * 0.5f);
    const float radius = frame * 0.5f;
    m_portraitSize = glm::ivec2(static_cast<int>(frame));
    const glm::vec2 faceMin = centre - radius, faceMax = centre + radius;
    canvas.Gradient(faceMin, faceMax, kTrack, kRaised, radius);
    if (portrait) canvas.Image(faceMin, faceMax, portrait, {0, 1}, {1, 0}, glm::vec4(1.0f), radius);
    Orbit(canvas, centre, radius, 1.5f * s, Speaking() ? kStar : kAccent);
    Orbit(canvas, centre, radius + 6.0f * s, s, kBorderStrong);
    for (const float sign : {-1.0f, 1.0f})
        Stud(canvas, centre + glm::vec2(0, sign * (radius + 6.0f * s)), 9.0f * s, kAccent);

    // The speaker's name, with a short gold rule under it.
    const float textLeft = faceMax.x + 32.0f * s;
    std::string name = m_speaker;
    if (const std::string tag = CurrentTag(); !tag.empty()) {
        const auto it = m_names.find(tag);
        name = it != m_names.end() ? it->second : tag;
    }
    Title(canvas, *m_nameFont, {textLeft, m_panelMin.y + 22.0f * s}, name, s);

    // The words, wrapped, appearing a few letters at a time.
    std::size_t budget = VisibleCharacters();
    float y = m_panelMin.y + 22.0f * s + m_nameFont->LineHeight() + 20.0f * s;
    for (const std::string& line : lines) {
        if (budget == 0) {
            break;
        }
        const std::size_t count = Characters(line);
        canvas.Text(*m_bodyFont, {textLeft, y}, budget >= count ? line : Prefix(line, budget), kText);
        budget = budget >= count ? budget - count : 0;
        y += lineStep;
    }

    // The last page of an answer returns to the original conversation.
    const bool last = m_page + 1 >= m_pages.size();
    const bool leaving = last && m_returnPages.empty();
    const std::string label = !last ? "Continue" : leaving ? "Farewell" : "Back";
    const float bw = m_buttonFont->Measure(label) + 40.0f * s;
    m_buttonMax = pageMax - glm::vec2(18.0f * s, 12.0f * s);
    m_buttonMin = m_buttonMax - glm::vec2(bw, 36.0f * s);
    canvas.Line({textLeft, m_buttonMin.y - 9.0f * s}, {m_buttonMax.x, m_buttonMin.y - 9.0f * s}, s, kDivider);
    Button(canvas, *m_buttonFont, m_buttonMin, m_buttonMax, label, mouse, ButtonStyle::Primary, s);

    // Questions to ask first, to the left of it (each once).
    std::fill(m_questionRects.begin(), m_questionRects.end(), glm::vec4(0.0f));
    bool asking = false;
    if (QuestionsShowing() && !Speaking()) {
        float right = m_buttonMin.x - 10.0f * s;
        for (std::size_t i = m_questions.size(); i-- > 0;) {
            if (m_asked[i]) continue;
            const float qw = m_buttonFont->Measure(m_questions[i].ask) + 36.0f * s;
            const glm::vec2 qMin(right - qw, m_buttonMin.y), qMax(right, m_buttonMax.y);
            if (qMin.x < textLeft) break;
            Button(canvas, *m_buttonFont, qMin, qMax, m_questions[i].ask, mouse, ButtonStyle::Secondary, s);
            m_questionRects[i] = {qMin.x, qMin.y, qMax.x, qMax.y};
            right = qMin.x - 8.0f * s;
            asking = true;
        }
    }
    if (asking) {
        canvas.End();
        return;
    }
    const float cy = (m_buttonMin.y + m_buttonMax.y) * 0.5f;
    float x = textLeft;
    if (m_pages.size() > 1) {
        const auto page = std::to_string(m_page + 1) + " / " + std::to_string(m_pages.size());
        x += TextMid(canvas, *m_buttonFont, x, cy, page, kAccent) + 22.0f * s;
        Stud(canvas, {x - 11.0f * s, cy}, 4.0f * s, kStar);
    }
    const float key = m_buttonFont->Measure("Space") + 16.0f * s;
    canvas.Rect({x, cy - 12 * s}, {x + key, cy + 12 * s}, kCard, 4 * s, s, kBorder);
    TextMid(canvas, *m_buttonFont, x + 8 * s, cy, "Space", kTextDim);
    TextMid(canvas, *m_buttonFont, x + key + 8 * s, cy, Speaking() ? "Reveal" : leaving ? "Leave" : label, kTextDim);
    canvas.End();
}

} // namespace mv
