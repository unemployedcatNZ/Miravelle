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
    m_offer.clear();
    ResetLayout();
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
    // Read through a long speech before advancing the authored quest page.
    if (m_content.offset + m_content.view.Height() + 1 < m_bodyEnd) {
        m_content.Move(m_content.view.Height() * 0.85f);
        return;
    }
    if (Offering()) return; // it wants an answer
    ResetLayout();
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

bool DialogueBox::Offering() const
{
    return m_open && !m_offer.empty() && m_returnPages.empty() && m_page + 1 >= m_pages.size() && !Speaking() &&
           m_content.offset + m_content.view.Height() + 1 >= m_bodyEnd;
}

void DialogueBox::Click(glm::vec2 p)
{
    if (Offering()) {
        const bool accept = ui::Inside(p, m_buttonMin, m_buttonMax);
        if (accept) m_finished = true;
        if (accept || m_think.Contains(p)) m_open = false;
        return;
    }
    if (!AskAt(p)) Advance();
}

bool DialogueBox::QuestionsShowing() const
{
    return m_open && m_returnPages.empty() && m_page + 1 >= m_pages.size() && !m_questions.empty();
}

void DialogueBox::AskIndex(std::size_t i)
{
    MV_DEBUG("Asked {}: {}", m_speaker, m_questions[i].ask);
    ResetLayout();
    m_asked[i] = true;
    m_returnPages = std::move(m_pages);
    m_pages = m_questions[i].pages;
    m_page = 0;
    m_time = 0.0f;
    m_revealed = false;
}

bool DialogueBox::AskAt(glm::vec2 p)
{
    if (m_up.Contains(p) || m_down.Contains(p)) {
        m_content.Move(m_content.view.Height() * (m_up.Contains(p) ? -0.8f : 0.8f));
        return true;
    }
    if (!QuestionsShowing() || Speaking()) return false;
    for (std::size_t i = 0; i < m_questions.size(); ++i) {
        if (!m_asked[i] && m_questionRects[i].Contains(p)) {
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

void DialogueBox::ResetLayout()
{
    m_questionRects.assign(m_questions.size(), {});
    m_content = {};
    m_bodyEnd = 0;
    m_up = m_down = {};
}

void DialogueBox::Scroll(float steps)
{
    m_content.Move(-steps * 64 * m_fontScale);
}

bool DialogueBox::Speaking() const
{
    return m_open && m_page < m_pages.size() && VisibleCharacters() < Characters(SplitSpeaker(m_pages[m_page]).second);
}

bool DialogueBox::Contains(glm::vec2 p) const
{
    return m_open && p.x >= m_panelMin.x && p.y >= m_panelMin.y && p.x < m_panelMax.x && p.y < m_panelMax.y;
}

void DialogueBox::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, unsigned portrait)
{
    if (!m_open) {
        return;
    }
    const Viewport screen(screenWidth, screenHeight);
    const float w = screen.size.x, h = screen.size.y;
    const float s = screen.Scale();
    if (std::abs(s - m_fontScale) > 0.04f) {
        LoadFonts(s);
    }
    if (!m_nameFont || !m_bodyFont || !m_buttonFont) {
        return;
    }

    const float width = std::min(900.0f * s, w - 40.0f * s);
    const float frame = 138.0f * s;
    const float textWidth = width - frame - 92.0f * s;
    const auto lines = WrapText(*m_bodyFont, SplitSpeaker(m_pages[m_page]).second, textWidth);
    const float lineStep = m_bodyFont->LineHeight() * 1.08f;
    const float heading = 42 * s + m_nameFont->LineHeight();
    m_bodyEnd = lineStep * static_cast<float>(lines.size());
    float contentHeight = m_bodyEnd;
    struct Choice {
        std::size_t index;
        std::vector<std::string> lines;
        float top, height;
    };
    std::vector<Choice> choices;
    if (QuestionsShowing() && !Speaking()) {
        for (std::size_t i = 0; i < m_questions.size(); ++i) {
            if (m_asked[i]) continue;
            auto label = WrapText(*m_buttonFont, m_questions[i].ask, textWidth - 32 * s);
            const float row = std::max(36 * s, 16 * s + m_buttonFont->LineHeight() * static_cast<float>(label.size()));
            choices.push_back({i, std::move(label), contentHeight + 8 * s, row});
            contentHeight += row + 8 * s;
        }
    }
    const float height = std::min(h - 144 * s, std::max(206 * s, heading + contentHeight + 76 * s));
    m_panelMin = {(w - width) * 0.5f, h - height - 120 * s};
    m_panelMax = m_panelMin + glm::vec2(width, height);

    canvas.Begin(screenWidth, screenHeight);
    Panel(canvas, m_panelMin, m_panelMax, s, 16.0f);
    const glm::vec2 pageMax = m_panelMax - 8.0f * s;

    // Frame the portrait with a laurel.
    const glm::vec2 centre(m_panelMin.x + frame * 0.5f + 26.0f * s, m_panelMin.y + height * 0.5f);
    const float radius = frame * 0.5f;
    m_portraitSize = glm::ivec2(static_cast<int>(frame));
    const glm::vec2 faceMin = centre - radius, faceMax = centre + radius;
    canvas.Gradient(faceMin, faceMax, kTrack, kRaised, radius);
    if (portrait) canvas.Image(faceMin, faceMax, portrait, {0, 1}, {1, 0}, glm::vec4(1.0f), radius);
    Orbit(canvas, centre, radius, 1.5f * s, Speaking() ? kStar : kAccent);
    Orbit(canvas, centre, radius + 6.0f * s, s, kBorderStrong);
    for (float side : {-1.f, 1.f}) {
        const glm::vec2 unit(side * (radius + 7 * s), radius + 7 * s);
        Sprig(canvas, centre + unit * glm::vec2(.1f, 1), centre + unit * glm::vec2(.77f, .7f), kStar);
    }
    Stud(canvas, centre + glm::vec2(0, radius + 6 * s), 9 * s, kAccent);

    // The speaker's name, with a short gold rule under it.
    const float textLeft = faceMax.x + 32.0f * s;
    std::string name = m_speaker;
    if (const std::string tag = CurrentTag(); !tag.empty()) {
        const auto it = m_names.find(tag);
        name = it != m_names.end() ? it->second : tag;
    }
    Title(canvas, *m_nameFont, {textLeft, m_panelMin.y + 22.0f * s}, name, s, textWidth);

    const glm::vec2 origin(textLeft, m_panelMin.y + heading);
    m_content.Arrange({origin, {textLeft + textWidth, m_panelMax.y - 76 * s}}, contentHeight);
    const auto& view = m_content.view;
    const float top = origin.y - m_content.offset;
    canvas.PushClip(view.min, view.max);
    std::size_t budget = VisibleCharacters();
    float y = top;
    for (const auto& line : lines) {
        if (!budget || y >= view.max.y) break;
        const auto count = Characters(line);
        if (y + lineStep > view.min.y)
            canvas.Text(*m_bodyFont, {textLeft, y}, budget >= count ? line : Prefix(line, budget), kText);
        budget -= std::min(budget, count);
        y += lineStep;
    }
    std::fill(m_questionRects.begin(), m_questionRects.end(), Bounds{});
    for (const auto& choice : choices) {
        const Bounds row{{textLeft, top + choice.top}, {view.max.x, top + choice.top + choice.height}};
        const auto visible = row.Intersect(view);
        if (visible.Height() <= 0) continue;
        m_questionRects[choice.index] = visible;
        const bool hover = visible.Contains(mouse);
        canvas.Rect(row.min, row.max, hover ? kCardHover : kCard, 6 * s, s, hover ? kStar : kBorder);
        float cy = row.min.y + (choice.height - m_buttonFont->LineHeight() * static_cast<float>(choice.lines.size())) * 0.5f;
        for (const auto& line : choice.lines) {
            canvas.Text(*m_buttonFont, {textLeft + 16 * s, cy}, line, hover ? kStar : kText);
            cy += m_buttonFont->LineHeight();
        }
    }
    canvas.PopClip();

    // The last page of an answer returns to the original conversation.
    const bool last = m_page + 1 >= m_pages.size();
    const bool leaving = last && m_returnPages.empty();
    const bool more = m_content.offset + view.Height() + 1 < m_bodyEnd;
    const bool offering = Offering();
    const std::string label = more ? "More" : !last ? "Continue" : offering ? m_offer : leaving && m_offer.empty() ? "Farewell" : leaving ? "Continue" : "Back";
    const float bw = m_buttonFont->Measure(label) + 40.0f * s;
    m_buttonMax = pageMax - glm::vec2(18.0f * s, 12.0f * s);
    m_buttonMin = m_buttonMax - glm::vec2(bw, 36.0f * s);
    canvas.Line({textLeft, m_buttonMin.y - 9.0f * s}, {m_buttonMax.x, m_buttonMin.y - 9.0f * s}, s, kDivider);
    Button(canvas, *m_buttonFont, m_buttonMin, m_buttonMax, label, mouse, ButtonStyle::Primary, s);
    m_think = {};
    if (offering) {
        const std::string later = "Let me think";
        m_think.max = {m_buttonMin.x - 10.0f * s, m_buttonMax.y};
        m_think.min = {m_think.max.x - m_buttonFont->Measure(later) - 36.0f * s, m_buttonMin.y};
        Button(canvas, *m_buttonFont, m_think.min, m_think.max, later, mouse, ButtonStyle::Secondary, s);
    }

    m_up = m_down = {};
    if (m_content.limit > 1) {
        m_up = {{textLeft, m_buttonMin.y}, {textLeft + 84 * s, m_buttonMax.y}};
        m_down = {m_up.min + glm::vec2(92 * s, 0), m_up.max + glm::vec2(92 * s, 0)};
        Button(canvas, *m_buttonFont, m_up.min, m_up.max, "Up", mouse, ButtonStyle::Secondary, s, m_content.offset > 0);
        Button(canvas, *m_buttonFont, m_down.min, m_down.max, "Down", mouse, ButtonStyle::Secondary, s,
            m_content.offset < m_content.limit);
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
    if (offering) { // no key accepts it
        canvas.TextFit(*m_buttonFont, {x, cy - m_buttonFont->LineHeight() * 0.5f}, "This choice is for good.", kTextDim, m_think.min.x - 12.0f * s - x);
        canvas.End();
        return;
    }
    const float key = m_buttonFont->Measure("Space") + 16.0f * s;
    canvas.Rect({x, cy - 12 * s}, {x + key, cy + 12 * s}, kCard, 4 * s, s, kBorder);
    TextMid(canvas, *m_buttonFont, x + 8 * s, cy, "Space", kTextDim);
    TextMid(canvas, *m_buttonFont, x + key + 8 * s, cy, Speaking() ? "Reveal" : leaving ? "Leave" : label, kTextDim);
    canvas.End();
}

} // namespace mv
