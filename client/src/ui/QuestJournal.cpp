#include "QuestJournal.h"

#include "Theme.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/QuestProgress.h"

#include <algorithm>
#include <functional>
#include <map>
#include <cmath>

namespace mv {

using namespace ui;

QuestJournal::QuestJournal(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void QuestJournal::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, std::round(26.0f * scale));
    m_headingFont = Font::Load(dir + kFontSemiBold, std::round(15.5f * scale));
    m_bodyFont = Font::Load(dir + kFontRegular, std::round(16.0f * scale));
    m_smallFont = Font::Load(dir + kFontRegular, std::round(13.5f * scale));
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
    // Completed: the most recently finished first. Quests finished before the order was kept (0) go after,
    // latest in the story first: the more quests lead up to one, the later it comes.
    if (tab == Tab::Completed) {
        std::map<std::string, int> depths;
        const std::function<int(const std::string&)> depth = [&](const std::string& id) -> int {
            if (const auto it = depths.find(id); it != depths.end()) return it->second;
            depths[id] = 0; // guards against a loop in the data
            int d = 0;
            if (const game::QuestDef* def = game::GetContent().FindQuest(id)) {
                for (const std::string& before : def->requiresQuests) d = std::max(d, depth(before) + 1);
            }
            return depths[id] = d;
        };
        std::stable_sort(list.begin(), list.end(), [&](const Quest* a, const Quest* b) {
            if (a->completedOrder != b->completedOrder) return a->completedOrder > b->completedOrder;
            return depth(a->id) > depth(b->id);
        });
    }
    return list;
}

void QuestJournal::SelectFirst(const QuestLog& quests)
{
    m_detail = {};
    const auto list = Listed(quests, m_tab);
    m_selected = list.empty() ? std::string() : list.front()->id;
}

void QuestJournal::Open(const QuestLog& quests)
{
    m_open = true;
    m_detail = {};
    m_scroll = 0.0f;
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

std::optional<std::string> QuestJournal::TakeAbandoned()
{
    std::optional<std::string> id = std::move(m_abandoned);
    m_abandoned.reset();
    return id;
}

bool QuestJournal::CancelConfirm()
{
    if (m_confirming.empty()) return false;
    m_confirming.clear();
    return true;
}

bool QuestJournal::HandleClick(glm::vec2 p, const QuestLog& quests)
{
    if (!m_open) {
        return false;
    }
    // While asking "are you sure?", only the two answers do anything (a click anywhere else keeps the quest).
    if (!m_confirming.empty()) {
        if (Inside(p, m_yesMin, m_yesMax)) {
            m_abandoned = m_confirming;
        }
        m_confirming.clear();
        return true;
    }
    if (!Contains(p)) {
        return false;
    }
    if (Inside(p, m_abandonMin, m_abandonMax) && !m_selected.empty()) {
        m_confirming = m_selected;
        return true;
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
                m_scroll = 0.0f;
                SelectFirst(quests);
            }
            return true;
        }
    }
    for (const Row& row : m_rows) {
        if (Inside(p, row.min, row.max) && Inside(p, m_listMin, m_listMax)) { // not a row scrolled out of sight
            if (m_selected != row.id) m_detail = {};
            m_selected = row.id;
            return true;
        }
    }
    return true; // somewhere else on the journal: still ours
}

bool QuestJournal::HandleWheel(glm::vec2 p, float steps)
{
    if (!m_open || !m_confirming.empty() || !Contains(p)) return false;
    if (m_detail.view.Contains(p)) m_detail.Move(-steps * 64 * m_fontScale);
    if (Inside(p, m_listMin, m_listMax)) m_scroll = std::clamp(m_scroll - steps * 64.0f * std::max(m_fontScale, 0.5f), 0.0f, m_maxScroll);
    return true;
}

void QuestJournal::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, const game::Character& reader)
{
    const QuestLog& quests = reader.quests;
    if (!m_open) {
        return;
    }
    const Viewport screen(screenWidth, screenHeight);
    const float w = screen.size.x, h = screen.size.y;
    const float s = screen.Scale();
    if (std::abs(s - m_fontScale) > 0.04f) {
        LoadFonts(s);
    }
    if (!m_titleFont || !m_headingFont || !m_bodyFont || !m_smallFont) {
        return;
    }

    const auto panel = screen.Centre({960 * s, 620 * s}, 20 * s);
    m_panelMin = panel.min;
    m_panelMax = panel.max;
    const auto size = panel.max - panel.min;

    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {w, h}, kBackdrop);
    Panel(canvas, m_panelMin, m_panelMax, s, 16.0f);

    // Header: title on the left, close button on the right, a hairline beneath.
    Emblem(canvas, m_panelMin + glm::vec2(46, 42) * s, 19.0f * s);
    Title(canvas, *m_titleFont, {m_panelMin.x + 86.0f * s, m_panelMin.y + 26.0f * s}, "Quest Log", s);
    const float cb = 32.0f * s;
    m_closeMin = glm::vec2(m_panelMax.x - 20.0f * s - cb, m_panelMin.y + 22.0f * s);
    m_closeMax = m_closeMin + cb;
    CloseButton(canvas, m_closeMin, m_closeMax, mouse, s);
    const float headerBottom = m_panelMin.y + 84.0f * s;
    canvas.Rect({m_panelMin.x + 1.0f, headerBottom}, {m_panelMax.x - 1.0f, headerBottom + 1.0f * s}, kDivider);

    // The list on the left, the chosen quest on the right, split by a hairline.
    const float split = m_panelMin.x + size.x * 0.36f;
    const glm::vec2 leftMin(m_panelMin.x + 8.0f * s, headerBottom), leftMax(split, m_panelMax.y - 8.0f * s);
    const glm::vec2 rightMin(split, headerBottom), rightMax = m_panelMax - 8.0f * s;
    canvas.Gradient({m_panelMin.x + 2 * s, headerBottom + s}, {split, leftMax.y}, kCard, WithAlpha(kCard, 0.1f));
    canvas.Rect({split, headerBottom + 1.0f * s}, {split + 1.0f * s, m_panelMax.y - 1.0f}, kDivider);

    // --- Left: tabs and the list of quests ---------------------------------------------------
    const float pad = 18.0f * s;
    const auto active = Listed(quests, Tab::Active);
    const auto completed = Listed(quests, Tab::Completed);
    const float tabTop = leftMin.y + 16.0f * s;
    const float tabWidth = (leftMax.x - leftMin.x - pad * 2.0f) * 0.5f;
    // Segmented control.
    canvas.Rect({leftMin.x + pad, tabTop}, {leftMax.x - pad, tabTop + 36.0f * s}, kCard, 9.0f * s);
    for (int i = 0; i < 2; ++i) {
        const bool selected = (i == 0) == (m_tab == Tab::Active);
        const std::string label = (i == 0 ? "Active  " + std::to_string(active.size()) : "Completed  " + std::to_string(completed.size()));
        m_tabMin[i] = {leftMin.x + pad + tabWidth * static_cast<float>(i), tabTop};
        m_tabMax[i] = m_tabMin[i] + glm::vec2(tabWidth, 36.0f * s);
        const bool hover = Inside(mouse, m_tabMin[i], m_tabMax[i]);
        if (selected) {
            canvas.Rect(m_tabMin[i] + 3.0f * s, m_tabMax[i] - 3.0f * s, kCardHover, 7.0f * s, 1.0f * s, kBorder);
        }
        TextCentred(canvas, *m_smallFont, (m_tabMin[i] + m_tabMax[i]) * 0.5f, label, selected ? kText : (hover ? kTextDim : kTextFaint));
    }

    m_rows.clear();
    const auto& list = m_tab == Tab::Active ? active : completed;
    float y = tabTop + 52.0f * s;
    const float rowHeight = 60.0f * s;
    if (list.empty()) {
        const std::string empty = m_tab == Tab::Active ? "You have no active quests." : "No quests completed yet.";
        TextCentred(canvas, *m_bodyFont, {(leftMin.x + leftMax.x) * 0.5f, y + 30.0f * s}, empty, kTextFaint);
    }
    // The list scrolls between the tabs and the hint at the bottom.
    m_listMin = {leftMin.x, y - 4.0f * s};
    m_listMax = {leftMax.x, leftMax.y - 44.0f * s};
    const float listHeight = static_cast<float>(list.size()) * (rowHeight + 4.0f * s);
    m_maxScroll = std::max(0.0f, listHeight - (m_listMax.y - y));
    m_scroll = std::clamp(m_scroll, 0.0f, m_maxScroll);
    const float listTop = y;
    y -= m_scroll;
    canvas.PushClip(m_listMin, m_listMax);
    for (const Quest* q : list) {
        Row row{{leftMin.x + pad - 6.0f * s, y}, {leftMax.x - pad + 6.0f * s, y + rowHeight}, q->id};
        const bool selected = q->id == m_selected;
        const bool hover = Inside(mouse, row.min, row.max);
        if (selected || hover) {
            canvas.Rect(row.min, row.max, selected ? kCardHover : kCard, 10.0f * s);
        }
        if (selected) {
            canvas.Rect({row.min.x, row.min.y + 14.0f * s}, {row.min.x + 3.0f * s, row.max.y - 14.0f * s}, kAccent, 1.5f * s);
        }
        // A gold dot for a quest under way, a green one for one that's done.
        const glm::vec2 c(row.min.x + 20.0f * s, y + rowHeight * 0.5f);
        const glm::vec4 dot = q->stage == QuestStage::Complete ? kSuccess : kAccent;
        Stud(canvas, c, 8 * s, selected ? kStar : dot);
        const float tx = row.min.x + 38.0f * s;
        const float tw = row.max.x - tx - 10.0f * s;
        canvas.TextFit(*m_headingFont, {tx, y + 11.0f * s}, q->title, selected ? kText : kTextDim, tw);
        const std::string sub = q->xpReward > 0 ? q->location + "  \xC2\xB7  " + std::to_string(q->xpReward) + " XP" : q->location;
        canvas.TextFit(*m_smallFont, {tx, y + 14.0f * s + m_headingFont->LineHeight()}, sub, kTextFaint, tw);
        m_rows.push_back(row);
        y += rowHeight + 4.0f * s;
    }
    canvas.PopClip();
    // A slim scrollbar when there's more than fits, and soft fades where rows run under the edges.
    if (m_maxScroll > 0.0f) {
        const float trackTop = listTop, trackBottom = m_listMax.y - 4.0f * s;
        const float visible = trackBottom - trackTop;
        const float thumb = std::max(28.0f * s, visible * visible / listHeight);
        const float thumbTop = trackTop + (visible - thumb) * (m_scroll / m_maxScroll);
        const float x = leftMax.x - 7.0f * s;
        canvas.Rect({x, trackTop}, {x + 3.0f * s, trackBottom}, WithAlpha(kBorder, 0.6f), 1.5f * s);
        canvas.Rect({x - 0.5f * s, thumbTop}, {x + 3.5f * s, thumbTop + thumb}, Inside(mouse, m_listMin, m_listMax) ? kTextDim : kTextFaint, 2.0f * s);
        if (m_scroll > 1.0f) canvas.Shadow({leftMin.x + pad, listTop - 10.0f * s}, {leftMax.x - pad, listTop - 6.0f * s}, WithAlpha(kShadow, 0.9f), 2.0f * s, 8.0f * s);
    }

    const std::string hint = "Q or Esc to close";
    TextCentred(canvas, *m_smallFont, {(leftMin.x + leftMax.x) * 0.5f, leftMax.y - 22.0f * s}, hint, kTextFaint);

    // --- Right: the chosen quest ---------------------------------------------------------------
    const Quest* q = m_selected.empty() ? nullptr : quests.Find(m_selected);
    if (q && q->stage == QuestStage::NotStarted) { // just abandoned: show another
        SelectFirst(quests);
        q = m_selected.empty() ? nullptr : quests.Find(m_selected);
    }
    m_abandonMin = m_abandonMax = glm::vec2(0.0f);
    const float rx = rightMin.x + 36.0f * s;
    const float rw = rightMax.x - rx - 36.0f * s;
    if (!q) {
        const std::string none = "Speak with the people you meet. Some of them will have work for you.";
        float ty = (rightMin.y + rightMax.y) * 0.5f - m_bodyFont->LineHeight();
        for (const std::string& line : WrapText(*m_bodyFont, none, rw * 0.8f)) {
            TextCentred(canvas, *m_bodyFont, {(rightMin.x + rightMax.x) * 0.5f, ty}, line, kTextFaint);
            ty += m_bodyFont->LineHeight() * 1.2f;
        }
        canvas.End();
        return;
    }

    const bool done = q->stage == QuestStage::Complete;
    const Bounds detail{rightMin, rightMax - glm::vec2(0, done ? 0 : 68 * s)};
    canvas.PushClip(detail.min, detail.max);
    y = rightMin.y + 28.0f * s - m_detail.offset;
    // A small status pill above the title.
    {
        const std::string status = done ? "Completed" : "In progress";
        const glm::vec4 colour = done ? kSuccess : kAccent;
        const glm::vec2 pMin(rx, y);
        const glm::vec2 pMax = pMin + glm::vec2(m_smallFont->Measure(status) + 20.0f * s, m_smallFont->LineHeight() + 6.0f * s);
        canvas.Rect(pMin, pMax, WithAlpha(colour, 0.14f), (pMax.y - pMin.y) * 0.5f, 1.0f * s, WithAlpha(colour, 0.5f));
        TextCentred(canvas, *m_smallFont, (pMin + pMax) * 0.5f, status, colour);
        y = pMax.y + 14.0f * s;
    }
    for (const auto& line : WrapText(*m_titleFont, q->title, rw)) {
        canvas.Text(*m_titleFont, {rx, y}, line, kText);
        y += m_titleFont->LineHeight();
    }
    y += 4 * s;
    for (const auto& line : WrapText(*m_smallFont, "Given by " + q->giver + "  \xC2\xB7  " + q->location, rw)) {
        canvas.Text(*m_smallFont, {rx, y}, line, kTextFaint);
        y += m_smallFont->LineHeight();
    }
    y += 22 * s;

    const std::string finished = done ? game::CompletedStory(reader, q->id) : std::string();
    const std::string& story = finished.empty() ? q->description : finished;
    for (const std::string& line : WrapText(*m_bodyFont, story, rw)) {
        canvas.Text(*m_bodyFont, {rx, y}, line, kTextDim);
        y += m_bodyFont->LineHeight() * 1.3f;
    }

    const auto heading = [&](const std::string& text) {
        y += 24.0f * s;
        canvas.Text(*m_smallFont, {rx, y}, text, kAccent);
        y += m_smallFont->LineHeight() + 12.0f * s;
    };
    heading("OBJECTIVES");
    for (const QuestObjective& o : q->objectives) {
        const glm::vec2 box(rx + 9.0f * s, y + m_bodyFont->LineHeight() * 0.5f);
        if (o.done) {
            canvas.Rect(box - 9.0f * s, box + 9.0f * s, kSuccess, 5.0f * s);
            // A tick from two short strokes of dots.
            for (int i = 0; i <= 4; ++i) {
                const float f = static_cast<float>(i);
                const glm::vec2 a = box + glm::vec2(-4.5f + f * 0.9f, f * 0.9f) * s;
                canvas.Rect(a - 1.2f * s, a + 1.2f * s, kOnAccent, 1.2f * s);
            }
            for (int i = 0; i <= 7; ++i) {
                const float f = static_cast<float>(i);
                const glm::vec2 a = box + glm::vec2(-0.9f + f * 0.9f, 3.6f - f * 1.1f) * s;
                canvas.Rect(a - 1.2f * s, a + 1.2f * s, kOnAccent, 1.2f * s);
            }
        } else {
            canvas.Rect(box - 9.0f * s, box + 9.0f * s, glm::vec4(0.0f), 5.0f * s, 1.5f * s, kBorderStrong);
        }
        float oy = y;
        for (const std::string& line : WrapText(*m_bodyFont, o.text, rw - 34.0f * s)) {
            canvas.Text(*m_bodyFont, {rx + 32.0f * s, oy}, line, o.done ? kTextFaint : kText);
            oy += m_bodyFont->LineHeight() * 1.2f;
        }
        y = oy + 8.0f * s;
    }

    // What it's worth.
    if (q->xpReward > 0) {
        heading("REWARD");
        const glm::vec2 cMin(rx, y), cMax(rx + std::min(rw, 260.0f * s), y + 48.0f * s);
        canvas.Rect(cMin, cMax, kCard, 10.0f * s, 1.0f * s, kBorder);
        const glm::vec2 c(cMin.x + 24.0f * s, (cMin.y + cMax.y) * 0.5f);
        canvas.Rect(c - 7.0f * s, c + 7.0f * s, kAccent, 7.0f * s);
        const std::string reward = std::to_string(q->xpReward) + " experience" + (done ? " (received)" : "");
        canvas.TextFit(*m_bodyFont, {cMin.x + 44 * s, c.y - m_bodyFont->LineHeight() * 0.5f},
            reward, done ? kTextFaint : kText, cMax.x - cMin.x - 52 * s);
        y = cMax.y;
    }
    canvas.PopClip();
    m_detail.Arrange(detail, y + m_detail.offset - detail.min.y + 16 * s);
    if (m_detail.limit > 0) {
        const auto thumb = m_detail.Thumb(s);
        canvas.Rect(thumb.min, thumb.max, kTextDim, 2 * s);
    }

    // Giving up a quest under way: a quiet button in the corner of the page, red only when you reach for it.
    if (!done) {
        const std::string label = "Abandon Quest";
        const glm::vec2 bSize(m_smallFont->Measure(label) + 32.0f * s, 34.0f * s);
        m_abandonMax = glm::vec2(rightMax.x - 28.0f * s, rightMax.y - 20.0f * s);
        m_abandonMin = m_abandonMax - bSize;
        const bool hover = m_confirming.empty() && Inside(mouse, m_abandonMin, m_abandonMax);
        canvas.Rect(m_abandonMin, m_abandonMax, hover ? WithAlpha(kDanger, 0.16f) : kCard, 8.0f * s, 1.0f * s,
            hover ? WithAlpha(kDanger, 0.6f) : kBorder);
        TextCentred(canvas, *m_smallFont, (m_abandonMin + m_abandonMax) * 0.5f, label, hover ? kDanger : kTextDim);
    }

    // "Are you sure?" over the whole journal.
    if (const Quest* asked = m_confirming.empty() ? nullptr : quests.Find(m_confirming)) {
        canvas.Rect(m_panelMin, m_panelMax, WithAlpha(kBackdrop, 1.4f), 16.0f * s);
        const glm::vec2 cSize(440.0f * s, 0.0f);
        const float cw = cSize.x - 56.0f * s;
        const std::vector<std::string> lines =
            WrapText(*m_bodyFont, "Your progress on it will be lost, and anything you were given for it handed back. You can take it up again later.", cw);
        const float ch = 30.0f * s + m_headingFont->LineHeight() + 16.0f * s + static_cast<float>(lines.size()) * m_bodyFont->LineHeight() * 1.3f +
                         24.0f * s + 40.0f * s + 28.0f * s;
        const glm::vec2 centre = (m_panelMin + m_panelMax) * 0.5f;
        const glm::vec2 cMin = centre - glm::vec2(cSize.x, ch) * 0.5f, cMax = centre + glm::vec2(cSize.x, ch) * 0.5f;
        Panel(canvas, cMin, cMax, s, 14.0f);
        float cy = cMin.y + 30.0f * s;
        const float cx = cMin.x + 28.0f * s;
        canvas.TextFit(*m_headingFont, {cx, cy}, "Abandon \"" + asked->title + "\"?", kText, cw);
        cy += m_headingFont->LineHeight() + 16.0f * s;
        for (const std::string& line : lines) {
            canvas.Text(*m_bodyFont, {cx, cy}, line, kTextDim);
            cy += m_bodyFont->LineHeight() * 1.3f;
        }
        cy += 24.0f * s;
        const float bw = (cw - 12.0f * s) * 0.5f;
        m_noMin = {cx, cy};
        m_noMax = m_noMin + glm::vec2(bw, 40.0f * s);
        m_yesMin = {cx + bw + 12.0f * s, cy};
        m_yesMax = m_yesMin + glm::vec2(bw, 40.0f * s);
        Button(canvas, *m_bodyFont, m_noMin, m_noMax, "Keep Quest", mouse, ButtonStyle::Secondary, s);
        const bool yesHover = Inside(mouse, m_yesMin, m_yesMax);
        canvas.Rect(m_yesMin, m_yesMax, yesHover ? WithAlpha(kDanger, 0.95f) : WithAlpha(kDanger, 0.75f), 8.0f * s);
        TextCentred(canvas, *m_bodyFont, (m_yesMin + m_yesMax) * 0.5f, "Abandon", kOnAccent);
    }
    canvas.End();
}

} // namespace mv
