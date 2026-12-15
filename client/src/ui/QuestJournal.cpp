#include "QuestJournal.h"

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

const glm::vec4 kInk{0.24f, 0.15f, 0.08f, 1.0f};
const glm::vec4 kInkFaded{0.24f, 0.15f, 0.08f, 0.55f};
const glm::vec4 kInkFaint{0.24f, 0.15f, 0.08f, 0.22f};
const glm::vec4 kRedInk{0.55f, 0.13f, 0.08f, 1.0f};
const glm::vec4 kPaper{0.93f, 0.86f, 0.7f, 0.98f};
const glm::vec4 kPaperLight{0.97f, 0.92f, 0.8f, 1.0f};
const glm::vec4 kPaperDark{0.84f, 0.74f, 0.55f, 1.0f};
const glm::vec4 kLeather{0.17f, 0.1f, 0.055f, 0.97f};
const glm::vec4 kGilt{0.62f, 0.47f, 0.24f, 1.0f};
const glm::vec4 kGold{0.85f, 0.62f, 0.15f, 1.0f};

bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

} // namespace

QuestJournal::QuestJournal(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void QuestJournal::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + "Cinzel.ttf", std::round(30.0f * scale));
    m_headingFont = Font::Load(dir + "Cinzel.ttf", std::round(19.0f * scale));
    m_bodyFont = Font::Load(dir + "EBGaramond.ttf", std::round(20.0f * scale));
    m_smallFont = Font::Load(dir + "EBGaramond.ttf", std::round(16.0f * scale));
    m_fontScale = scale;
}

std::vector<const Quest*> QuestJournal::Listed(const QuestLog& quests, Tab tab) const
{
    std::vector<const Quest*> list;
    for (const Quest& q : quests.All()) {
        if ((tab == Tab::Active && q.stage == QuestStage::Active) || (tab == Tab::Completed && q.stage == QuestStage::Complete)) {
            list.push_back(&q);
        }
    }
    return list;
}

void QuestJournal::SelectFirst(const QuestLog& quests)
{
    const auto list = Listed(quests, m_tab);
    m_selected = list.empty() ? std::string() : list.front()->id;
}

void QuestJournal::Open(const QuestLog& quests)
{
    m_open = true;
    // Open on what you're doing now; if nothing is active, show what you've done.
    m_tab = Listed(quests, Tab::Active).empty() && !Listed(quests, Tab::Completed).empty() ? Tab::Completed : Tab::Active;
    const auto list = Listed(quests, m_tab);
    const bool stillListed = std::any_of(list.begin(), list.end(), [&](const Quest* q) { return q->id == m_selected; });
    if (!stillListed) {
        SelectFirst(quests);
    }
}

bool QuestJournal::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_panelMin, m_panelMax);
}

bool QuestJournal::HandleClick(glm::vec2 p, const QuestLog& quests)
{
    if (!Contains(p)) {
        return false;
    }
    if (Inside(p, m_closeMin, m_closeMax)) {
        Close();
        return true;
    }
    for (int i = 0; i < 2; ++i) {
        if (Inside(p, m_tabMin[i], m_tabMax[i])) {
            const Tab tab = i == 0 ? Tab::Active : Tab::Completed;
            if (tab != m_tab) {
                m_tab = tab;
                SelectFirst(quests);
            }
            return true;
        }
    }
    for (const Row& row : m_rows) {
        if (Inside(p, row.min, row.max)) {
            m_selected = row.id;
            return true;
        }
    }
    return true; // somewhere else on the journal: still ours
}

std::vector<std::string> QuestJournal::Wrap(const Font& font, const std::string& text, float width) const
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
        if (!line.empty() && font.Measure(candidate) > width) {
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

void QuestJournal::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, const QuestLog& quests)
{
    if (!m_open) {
        return;
    }
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    if (std::abs(s - m_fontScale) > 0.04f) {
        LoadFonts(s);
    }
    if (!m_titleFont || !m_headingFont || !m_bodyFont || !m_smallFont) {
        return;
    }

    const glm::vec2 size(std::min(940.0f * s, w - 40.0f * s), std::min(600.0f * s, h - 80.0f * s));
    m_panelMin = (glm::vec2(w, h) - size) * 0.5f + glm::vec2(0.0f, 10.0f * s);
    m_panelMax = m_panelMin + size;

    canvas.Begin(screenWidth, screenHeight);
    // The rest of the screen dims a little behind the book.
    canvas.Rect({0.0f, 0.0f}, {w, h}, {0.0f, 0.0f, 0.0f, 0.3f});

    // Leather cover with a gilt edge, and two parchment pages either side of the spine.
    canvas.Rect(m_panelMin + 6.0f * s, m_panelMax + 6.0f * s, {0.0f, 0.0f, 0.0f, 0.4f}, 16.0f * s);
    canvas.Rect(m_panelMin, m_panelMax, kLeather, 16.0f * s, 2.0f * s, kGilt);
    const float spine = m_panelMin.x + size.x * 0.36f;
    const glm::vec2 leftMin = m_panelMin + 12.0f * s, leftMax(spine - 5.0f * s, m_panelMax.y - 12.0f * s);
    const glm::vec2 rightMin(spine + 5.0f * s, m_panelMin.y + 12.0f * s), rightMax = m_panelMax - 12.0f * s;
    canvas.Rect(leftMin, leftMax, kPaper, 8.0f * s, 1.0f * s, kInkFaded);
    canvas.Rect(rightMin, rightMax, kPaper, 8.0f * s, 1.0f * s, kInkFaded);
    // Shading into the spine.
    canvas.Rect({leftMax.x - 14.0f * s, leftMin.y + 1.0f}, {leftMax.x - 1.0f, leftMax.y - 1.0f}, {0.45f, 0.32f, 0.18f, 0.18f}, 6.0f * s);
    canvas.Rect({rightMin.x + 1.0f, rightMin.y + 1.0f}, {rightMin.x + 14.0f * s, rightMax.y - 1.0f}, {0.45f, 0.32f, 0.18f, 0.18f}, 6.0f * s);

    // Title on a banner over the top edge.
    const std::string title = "Quest Log";
    const float titleWidth = m_titleFont->Measure(title) + 60.0f * s;
    const glm::vec2 bannerMin((m_panelMin.x + m_panelMax.x - titleWidth) * 0.5f, m_panelMin.y - 24.0f * s);
    const glm::vec2 bannerMax = bannerMin + glm::vec2(titleWidth, 50.0f * s);
    canvas.Rect(bannerMin + 2.0f * s, bannerMax + 2.0f * s, {0.0f, 0.0f, 0.0f, 0.35f}, 8.0f * s);
    canvas.Rect(bannerMin, bannerMax, kPaperLight, 8.0f * s, 2.0f * s, kInk);
    canvas.Text(*m_titleFont, {bannerMin.x + 30.0f * s, (bannerMin.y + bannerMax.y) * 0.5f - m_titleFont->LineHeight() * 0.5f}, title, kRedInk);

    // Close button in the top-right corner of the cover.
    const float cb = 30.0f * s;
    m_closeMax = glm::vec2(m_panelMax.x + 8.0f * s, m_panelMin.y - 8.0f * s) + glm::vec2(0.0f, cb);
    m_closeMin = m_closeMax - cb;
    const bool closeHover = Inside(mouse, m_closeMin, m_closeMax);
    canvas.Rect(m_closeMin, m_closeMax, closeHover ? kRedInk : kLeather, cb * 0.5f, 2.0f * s, kGilt);
    const float xw = m_headingFont->Measure("X");
    canvas.Text(*m_headingFont, {(m_closeMin.x + m_closeMax.x - xw) * 0.5f, (m_closeMin.y + m_closeMax.y) * 0.5f - m_headingFont->LineHeight() * 0.5f},
        "X", kPaperLight);

    // --- Left page: tabs and the list of quests -------------------------------------------
    const float pad = 22.0f * s;
    const auto active = Listed(quests, Tab::Active);
    const auto completed = Listed(quests, Tab::Completed);
    const float tabTop = leftMin.y + 40.0f * s;
    const float tabWidth = (leftMax.x - leftMin.x - pad * 2.0f) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        const bool selected = (i == 0) == (m_tab == Tab::Active);
        const std::string label = (i == 0 ? "Active (" + std::to_string(active.size()) : "Completed (" + std::to_string(completed.size())) + ")";
        m_tabMin[i] = {leftMin.x + pad + tabWidth * static_cast<float>(i), tabTop};
        m_tabMax[i] = m_tabMin[i] + glm::vec2(tabWidth, 36.0f * s);
        const bool hover = Inside(mouse, m_tabMin[i], m_tabMax[i]);
        const float lw = m_smallFont->Measure(label);
        canvas.Text(*m_smallFont, {(m_tabMin[i].x + m_tabMax[i].x - lw) * 0.5f, m_tabMin[i].y + 8.0f * s}, label,
            selected ? kRedInk : (hover ? kInk : kInkFaded));
        canvas.Rect({m_tabMin[i].x + 6.0f * s, m_tabMax[i].y - (selected ? 3.0f : 1.0f) * s}, {m_tabMax[i].x - 6.0f * s, m_tabMax[i].y},
            selected ? kRedInk : kInkFaint, 1.5f * s);
    }

    m_rows.clear();
    const auto& list = m_tab == Tab::Active ? active : completed;
    float y = tabTop + 52.0f * s;
    const float rowHeight = 58.0f * s;
    if (list.empty()) {
        const std::string empty = m_tab == Tab::Active ? "You have no active quests." : "No quests completed yet.";
        const float ew = m_bodyFont->Measure(empty);
        canvas.Text(*m_bodyFont, {(leftMin.x + leftMax.x - ew) * 0.5f, y + 20.0f * s}, empty, kInkFaded);
    }
    canvas.PushClip(leftMin, {leftMax.x, leftMax.y - 44.0f * s});
    for (const Quest* q : list) {
        Row row{{leftMin.x + pad - 8.0f * s, y}, {leftMax.x - pad + 8.0f * s, y + rowHeight}, q->id};
        const bool selected = q->id == m_selected;
        const bool hover = Inside(mouse, row.min, row.max);
        if (selected || hover) {
            canvas.Rect(row.min, row.max, selected ? kPaperDark : glm::vec4(kPaperDark.r, kPaperDark.g, kPaperDark.b, 0.45f), 6.0f * s,
                selected ? 1.0f * s : 0.0f, kInkFaded);
        }
        // A gold diamond for a quest under way, a ticked box for one that's done.
        const glm::vec2 c(row.min.x + 20.0f * s, y + rowHeight * 0.5f);
        if (q->stage == QuestStage::Complete) {
            canvas.Rect(c - 7.0f * s, c + 7.0f * s, kPaperLight, 2.0f * s, 1.5f * s, kInk);
            canvas.Rect(c - 3.5f * s, c + 3.5f * s, kRedInk, 1.0f * s);
        } else {
            canvas.Rect(c - 7.0f * s, c + 7.0f * s, kGold, 7.0f * s, 1.5f * s, kInk);
        }
        const float tx = row.min.x + 40.0f * s;
        const float tw = row.max.x - tx - 8.0f * s;
        canvas.TextFit(*m_headingFont, {tx, y + 8.0f * s}, q->title, selected ? kRedInk : kInk, tw);
        const std::string sub = q->xpReward > 0 ? q->location + "  \xC2\xB7  " + std::to_string(q->xpReward) + " XP" : q->location;
        canvas.TextFit(*m_smallFont, {tx, y + 10.0f * s + m_headingFont->LineHeight()}, sub, kInkFaded, tw);
        m_rows.push_back(row);
        y += rowHeight + 4.0f * s;
    }
    canvas.PopClip();

    const std::string hint = "Q or Esc to close";
    const float hw = m_smallFont->Measure(hint);
    canvas.Text(*m_smallFont, {(leftMin.x + leftMax.x - hw) * 0.5f, leftMax.y - 34.0f * s}, hint, kInkFaded);

    // --- Right page: the chosen quest ---------------------------------------------------------
    const Quest* q = m_selected.empty() ? nullptr : quests.Find(m_selected);
    const float rx = rightMin.x + 34.0f * s;
    const float rw = rightMax.x - rx - 34.0f * s;
    if (!q) {
        const std::string none = "Speak with the people you meet. Some of them will have work for you.";
        float ty = (rightMin.y + rightMax.y) * 0.5f - m_bodyFont->LineHeight();
        for (const std::string& line : Wrap(*m_bodyFont, none, rw * 0.8f)) {
            const float lw = m_bodyFont->Measure(line);
            canvas.Text(*m_bodyFont, {(rightMin.x + rightMax.x - lw) * 0.5f, ty}, line, kInkFaded);
            ty += m_bodyFont->LineHeight();
        }
        canvas.End();
        return;
    }

    canvas.PushClip(rightMin, rightMax);
    y = rightMin.y + 44.0f * s;
    canvas.TextFit(*m_titleFont, {rx, y}, q->title, kRedInk, rw);
    y += m_titleFont->LineHeight() + 2.0f * s;
    canvas.TextFit(*m_smallFont, {rx, y}, "Given by " + q->giver + "  \xC2\xB7  " + q->location, kInkFaded, rw);
    y += m_smallFont->LineHeight() + 12.0f * s;
    canvas.Rect({rx, y}, {rx + rw, y + 1.0f * s}, kInkFaint);
    y += 18.0f * s;

    const bool done = q->stage == QuestStage::Complete;
    const std::string& story = done && !q->completedText.empty() ? q->completedText : q->description;
    for (const std::string& line : Wrap(*m_bodyFont, story, rw)) {
        canvas.Text(*m_bodyFont, {rx, y}, line, kInk);
        y += m_bodyFont->LineHeight() * 1.05f;
    }

    y += 22.0f * s;
    canvas.Text(*m_headingFont, {rx, y}, "Objectives", kInk);
    y += m_headingFont->LineHeight() + 10.0f * s;
    for (const QuestObjective& o : q->objectives) {
        const glm::vec2 box(rx + 8.0f * s, y + m_bodyFont->LineHeight() * 0.5f);
        canvas.Rect(box - 8.0f * s, box + 8.0f * s, kPaperLight, 2.0f * s, 1.5f * s, kInk);
        if (o.done) {
            canvas.Rect(box - 4.0f * s, box + 4.0f * s, kRedInk, 1.0f * s);
        }
        float oy = y;
        for (const std::string& line : Wrap(*m_bodyFont, o.text, rw - 30.0f * s)) {
            canvas.Text(*m_bodyFont, {rx + 30.0f * s, oy}, line, o.done ? kInkFaded : kInk);
            oy += m_bodyFont->LineHeight();
        }
        y = oy + 8.0f * s;
    }

    // What it's worth.
    if (q->xpReward > 0) {
        y += 14.0f * s;
        canvas.Text(*m_headingFont, {rx, y}, "Reward", kInk);
        y += m_headingFont->LineHeight() + 10.0f * s;
        const std::string reward = std::to_string(q->xpReward) + " experience" + (done ? " (received)" : "");
        canvas.Text(*m_bodyFont, {rx + 30.0f * s, y}, reward, done ? kInkFaded : kInk);
        const glm::vec2 c(rx + 8.0f * s, y + m_bodyFont->LineHeight() * 0.5f);
        canvas.Rect(c - 7.0f * s, c + 7.0f * s, kGold, 7.0f * s, 1.5f * s, kInk);
    }

    // A red "Completed" stamp in the corner once it's done.
    if (done) {
        const std::string stamp = "Completed";
        const float sw = m_headingFont->Measure(stamp) + 28.0f * s;
        const glm::vec2 smax = rightMax - glm::vec2(26.0f * s, 24.0f * s);
        const glm::vec2 smin = smax - glm::vec2(sw, 38.0f * s);
        canvas.Rect(smin, smax, {0.55f, 0.13f, 0.08f, 0.08f}, 6.0f * s, 2.5f * s, {0.55f, 0.13f, 0.08f, 0.8f});
        canvas.Text(*m_headingFont, {smin.x + 14.0f * s, (smin.y + smax.y) * 0.5f - m_headingFont->LineHeight() * 0.5f}, stamp,
            {0.55f, 0.13f, 0.08f, 0.85f});
    }
    canvas.PopClip();
    canvas.End();
}

} // namespace mv
