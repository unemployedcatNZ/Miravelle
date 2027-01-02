#include "StaffReportsWindow.h"

#include "ChatBox.h"
#include "TextInput.h"
#include "Theme.h"

#include "miravelle/shared/game/Reports.h"

#include <algorithm>
#include <cmath>

namespace mv {

using namespace ui;

namespace {

glm::vec4 StatusColour(game::ReportStatus status)
{
    switch (status) {
    case game::ReportStatus::Open: return kDanger;
    case game::ReportStatus::InReview: return kAccent;
    case game::ReportStatus::Resolved: return kSuccess;
    case game::ReportStatus::Dismissed: return kTextDim;
    }
    return kTextDim;
}

const char* FilterName(int i)
{
    static const char* const names[] = {"Open", "In review", "Closed", "All"};
    return names[i];
}

} // namespace

StaffReportsWindow::StaffReportsWindow(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void StaffReportsWindow::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, std::round(27.0f * scale));
    m_headingFont = Font::Load(dir + kFontSemiBold, std::round(19.0f * scale));
    m_labelFont = Font::Load(dir + kFontSemiBold, std::round(15.0f * scale));
    m_bodyFont = Font::Load(dir + kFontRegular, std::round(17.5f * scale));
    m_buttonFont = Font::Load(dir + kFontMedium, std::round(17.0f * scale));
    m_fontScale = scale;
}

void StaffReportsWindow::Open()
{
    m_open = true;
    m_loaded = false;
    m_refresh = true;
    m_scroll = 0.0f;
}

int StaffReportsWindow::OpenCount() const
{
    return static_cast<int>(std::count_if(m_reports.begin(), m_reports.end(), [](const net::ReportEntry& e) { return e.status == game::ReportStatus::Open; }));
}

bool StaffReportsWindow::TakeRefresh()
{
    const bool r = m_refresh;
    m_refresh = false;
    return r;
}

std::optional<net::UpdateReport> StaffReportsWindow::TakeUpdate()
{
    std::optional<net::UpdateReport> out = std::move(m_update);
    m_update.reset();
    return out;
}

void StaffReportsWindow::SetReports(std::vector<net::ReportEntry> reports)
{
    m_reports = std::move(reports);
    m_loaded = true;
    const net::ReportEntry* chosen = Selected();
    if (!chosen) {
        const auto listed = Listed();
        Select(listed.empty() ? nullptr : listed.front());
    } else if (!m_dirty) {
        Select(chosen); // pick up what the server now has
    }
}

std::vector<const net::ReportEntry*> StaffReportsWindow::Listed() const
{
    std::vector<const net::ReportEntry*> out;
    for (const net::ReportEntry& e : m_reports) {
        const bool closed = e.status == game::ReportStatus::Resolved || e.status == game::ReportStatus::Dismissed;
        if (m_filter == Filter::All || (m_filter == Filter::Open && e.status == game::ReportStatus::Open) ||
            (m_filter == Filter::InReview && e.status == game::ReportStatus::InReview) || (m_filter == Filter::Closed && closed)) {
            out.push_back(&e);
        }
    }
    return out;
}

const net::ReportEntry* StaffReportsWindow::Selected() const
{
    for (const net::ReportEntry& e : m_reports) {
        if (e.id == m_selected) return &e;
    }
    return nullptr;
}

void StaffReportsWindow::Select(const net::ReportEntry* e)
{
    m_selected = e ? e->id : 0;
    m_status = e ? e->status : game::ReportStatus::Open;
    m_note.SetText(e ? e->note : std::string{});
    m_noteFocus = false;
    m_dirty = false;
}

bool StaffReportsWindow::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_min, m_max);
}

bool StaffReportsWindow::HandleClick(glm::vec2 p)
{
    if (!m_open) return false;
    auto in = [&](const Hit& h) { return Inside(p, h.min, h.max); };
    if (in(m_close)) {
        m_open = false;
        return true;
    }
    if (in(m_refreshButton)) {
        m_refresh = true;
        return true;
    }
    for (std::size_t i = 0; i < m_filterTabs.size(); ++i) {
        if (in(m_filterTabs[i])) {
            m_filter = static_cast<Filter>(i);
            m_scroll = 0.0f;
            return true;
        }
    }
    for (const auto& [hit, id] : m_rows) {
        if (in(hit)) {
            for (const net::ReportEntry& e : m_reports) {
                if (e.id == id) Select(&e);
            }
            return true;
        }
    }
    if (Selected()) {
        for (std::size_t i = 0; i < m_statusPills.size(); ++i) {
            if (in(m_statusPills[i])) {
                m_status = static_cast<game::ReportStatus>(i);
                m_dirty = true;
                return true;
            }
        }
        if (in(m_noteBox)) {
            m_noteFocus = true;
            return true;
        }
        if (in(m_save) && m_dirty) {
            m_update = net::UpdateReport{m_selected, m_status, game::CleanReportText(m_note.Text())};
            m_dirty = false;
            m_noteFocus = false;
            return true;
        }
    }
    m_noteFocus = false;
    return Contains(p);
}

bool StaffReportsWindow::HandleWheel(glm::vec2 p, float amount)
{
    if (!m_open || !Inside(p, m_listMin, m_listMax)) return false;
    m_scroll = std::max(0.0f, m_scroll - amount * 40.0f * m_fontScale);
    return true;
}

bool StaffReportsWindow::HandleEvent(const SDL_Event& event)
{
    if (!m_open) return false;
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
        if (m_noteFocus) {
            m_noteFocus = false;
        } else {
            m_open = false;
        }
        return true;
    }
    if (!m_noteFocus) return false;
    const std::string before = m_note.Text();
    const bool used = EditText(m_note, event);
    m_note.MoveEnd();
    if (m_note.Text() != before) m_dirty = true;
    return used || event.type == SDL_EVENT_KEY_DOWN;
}

void StaffReportsWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, double time)
{
    if (!m_open) return;
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    if (std::abs(s - m_fontScale) > 0.04f) LoadFonts(s);
    if (!m_titleFont || !m_headingFont || !m_labelFont || !m_bodyFont || !m_buttonFont) return;

    const float width = std::min(1040.0f * s, w - 40.0f * s), height = std::min(640.0f * s, h - 120.0f * s);
    m_min = {(w - width) * 0.5f, (h - height) * 0.5f - 20.0f * s};
    m_max = m_min + glm::vec2(width, height);
    const float pad = 26.0f * s;

    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {w, h}, kBackdrop);
    WindowFrame(canvas, m_min, m_max, kCobalt, "menu_staff", s);

    // Title, a count of open ones, Refresh and close.
    Title(canvas, *m_titleFont, {m_min.x + pad, m_min.y + pad - 6.0f * s}, "Reports", s);
    int open = 0;
    for (const net::ReportEntry& e : m_reports) open += e.status == game::ReportStatus::Open ? 1 : 0;
    const float titleEnd = m_min.x + pad + m_titleFont->Measure("Reports") + 16.0f * s;
    const float titleMid = m_min.y + pad - 6.0f * s + m_titleFont->LineHeight() * 0.5f;
    TextMid(canvas, *m_bodyFont, titleEnd, titleMid, m_loaded ? std::to_string(open) + " open" : "Loading\xE2\x80\xA6", kTextDim);
    m_close = {{m_max.x - 44.0f * s, m_min.y + 14.0f * s}, {m_max.x - 14.0f * s, m_min.y + 44.0f * s}};
    CloseButton(canvas, m_close.min, m_close.max, mouse, s);
    const float rw = m_buttonFont->Measure("Refresh") + 32.0f * s;
    m_refreshButton = {{m_close.min.x - 10.0f * s - rw, titleMid - 16.0f * s}, {m_close.min.x - 10.0f * s, titleMid + 16.0f * s}};
    Button(canvas, *m_buttonFont, m_refreshButton.min, m_refreshButton.max, "Refresh", mouse, ButtonStyle::Secondary, s);

    // Left: filter tabs over the list, each with how many it holds.
    int counts[4] = {0, 0, 0, static_cast<int>(m_reports.size())};
    for (const net::ReportEntry& r : m_reports) {
        if (r.status == game::ReportStatus::Open) ++counts[0];
        else if (r.status == game::ReportStatus::InReview) ++counts[1];
        else ++counts[2];
    }
    const float top = m_min.y + pad + m_titleFont->LineHeight() + 24.0f * s;
    const float listW = std::min(400.0f * s, width * 0.42f);
    const float listLeft = m_min.x + pad, listRight = listLeft + listW;
    m_filterTabs.clear();
    float x = listLeft;
    for (int i = 0; i < 4; ++i) {
        const std::string number = std::to_string(counts[i]);
        const float nw = std::max(20.0f * s, m_labelFont->Measure(number) + 12.0f * s);
        const float tw = m_buttonFont->Measure(FilterName(i)) + nw + 30.0f * s;
        const Hit tab{{x, top}, {x + tw, top + 30.0f * s}};
        const bool on = static_cast<int>(m_filter) == i, hover = Inside(mouse, tab.min, tab.max);
        canvas.Rect(tab.min, tab.max, on ? kAccentSoft : (hover ? kCardHover : glm::vec4(0.0f)), 15.0f * s);
        const float mid = (tab.min.y + tab.max.y) * 0.5f;
        const float lw = TextMid(canvas, *m_buttonFont, tab.min.x + 12.0f * s, mid, FilterName(i), on ? kAccent : kTextDim);
        // The count in a small pill: red for open ones waiting, otherwise quiet.
        const glm::vec2 pMin(tab.min.x + 12.0f * s + lw + 6.0f * s, mid - 9.0f * s), pMax(pMin.x + nw, mid + 9.0f * s);
        const bool urgent = i == 0 && counts[0] > 0;
        canvas.Rect(pMin, pMax, urgent ? kDanger : (on ? WithAlpha(kAccent, 0.25f) : kTrack), 9.0f * s);
        TextCentred(canvas, *m_labelFont, (pMin + pMax) * 0.5f, number, urgent ? glm::vec4(1.0f) : (on ? kAccent : kTextDim));
        m_filterTabs.push_back(tab);
        x += tw + 4.0f * s;
    }

    m_listMin = {listLeft, top + 42.0f * s};
    m_listMax = {listRight, m_max.y - pad};
    canvas.Rect(m_listMin, m_listMax, WithAlpha(kCard, 0.6f), 10.0f * s, 1.0f * s, kBorder);
    const std::vector<const net::ReportEntry*> listed = Listed();
    const float rowH = m_bodyFont->LineHeight() * 2.0f + 22.0f * s;
    const float maxScroll = std::max(0.0f, static_cast<float>(listed.size()) * rowH - (m_listMax.y - m_listMin.y) + 8.0f * s);
    m_scroll = std::min(m_scroll, maxScroll);
    m_rows.clear();
    canvas.PushClip(m_listMin, m_listMax);
    float y = m_listMin.y + 4.0f * s - m_scroll;
    for (const net::ReportEntry* e : listed) {
        const Hit row{{m_listMin.x + 4.0f * s, y}, {m_listMax.x - 4.0f * s, y + rowH - 4.0f * s}};
        if (row.max.y > m_listMin.y && row.min.y < m_listMax.y) {
            const bool chosen = e->id == m_selected, hover = Inside(mouse, row.min, row.max) && Inside(mouse, m_listMin, m_listMax);
            if (chosen || hover) canvas.Rect(row.min, row.max, chosen ? kAccentSoft : kCardHover, 8.0f * s);
            const float lx = row.min.x + 12.0f * s;
            const float ly = row.min.y + 9.0f * s;
            const float nw = canvas.Text(*m_headingFont, {lx, ly}, e->reported, kText);
            canvas.Text(*m_bodyFont, {lx + nw + 8.0f * s, ly + 1.0f * s}, "#" + std::to_string(e->id), kTextFaint);
            canvas.Text(*m_bodyFont, {lx, ly + m_headingFont->LineHeight() + 3.0f * s},
                std::string(game::ReportCategoryName(e->category)) + "  \xC2\xB7  " + e->created, kTextDim);
            // Status on the right as a coloured dot and word.
            const std::string status = game::ReportStatusName(e->status);
            const float sw = m_labelFont->Measure(status);
            const glm::vec4 colour = StatusColour(e->status);
            const float sx = row.max.x - 12.0f * s - sw;
            canvas.Text(*m_labelFont, {sx, ly + 2.0f * s}, status, colour);
            const glm::vec2 dot(sx - 9.0f * s, ly + 2.0f * s + m_labelFont->LineHeight() * 0.5f);
            canvas.Rect(dot - 3.5f * s, dot + 3.5f * s, colour, 3.5f * s);
            m_rows.push_back({row, e->id});
        }
        y += rowH;
    }
    if (listed.empty()) {
        TextCentred(canvas, *m_bodyFont, (m_listMin + m_listMax) * 0.5f, m_loaded ? "Nothing here." : "Loading\xE2\x80\xA6", kTextFaint);
    }
    canvas.PopClip();

    // Right: the chosen report.
    const float dl = listRight + pad, dr = m_max.x - pad;
    const net::ReportEntry* e = Selected();
    m_statusPills.clear();
    m_save = {};
    m_noteBox = {};
    if (!e) {
        TextCentred(canvas, *m_bodyFont, {(dl + dr) * 0.5f, (top + m_max.y) * 0.5f}, "Choose a report to see it.", kTextFaint);
        canvas.End();
        return;
    }
    y = top;
    canvas.Text(*m_headingFont, {dl, y}, "Report #" + std::to_string(e->id), kText);
    y += m_headingFont->LineHeight() + 14.0f * s;

    // Who, what and when, as label and value pairs in two columns.
    const float colW = (dr - dl) * 0.5f;
    auto field = [&](float fx, float fy, const char* name, const std::string& value) {
        canvas.Text(*m_labelFont, {fx, fy}, name, kTextFaint);
        canvas.TextFit(*m_bodyFont, {fx, fy + m_labelFont->LineHeight() + 3.0f * s}, value.empty() ? "\xE2\x80\x94" : value, kText, colW - 12.0f * s);
    };
    const float pairH = m_labelFont->LineHeight() + m_bodyFont->LineHeight() + 14.0f * s;
    field(dl, y, "REPORTED PLAYER", e->reported);
    field(dl + colW, y, "REPORTED BY", e->reporter);
    y += pairH;
    field(dl, y, "CATEGORY", game::ReportCategoryName(e->category));
    field(dl + colW, y, "SENT", e->created);
    y += pairH;
    field(dl, y, "LAST CHANGED BY", e->handledBy);
    field(dl + colW, y, "LAST CHANGED", e->updated);
    y += pairH + 4.0f * s;

    // What they said.
    canvas.Text(*m_labelFont, {dl, y}, "WHAT HAPPENED", kTextFaint);
    y += m_labelFont->LineHeight() + 6.0f * s;
    const float buttonsH = 38.0f * s;
    const float noteH = m_bodyFont->LineHeight() * 3.0f + 24.0f * s;
    const float bottomBlock = m_labelFont->LineHeight() + 6.0f * s + 32.0f * s + 16.0f * s + m_labelFont->LineHeight() + 6.0f * s + noteH + 14.0f * s + buttonsH;
    const float descBottom = m_max.y - pad - bottomBlock - 16.0f * s;
    const Hit desc{{dl, y}, {dr, std::max(y + 40.0f * s, descBottom)}};
    canvas.Rect(desc.min, desc.max, kCard, 8.0f * s, 1.0f * s, kBorder);
    canvas.PushClip(desc.min, desc.max);
    float ty = desc.min.y + 10.0f * s;
    for (const std::string& line : ChatBox::WrapText(*m_bodyFont, e->description, desc.max.x - desc.min.x - 24.0f * s)) {
        canvas.Text(*m_bodyFont, {desc.min.x + 12.0f * s, ty}, line, kText);
        ty += m_bodyFont->LineHeight() * 1.15f;
    }
    canvas.PopClip();
    y = desc.max.y + 16.0f * s;

    // Status pills.
    canvas.Text(*m_labelFont, {dl, y}, "STATUS", kTextFaint);
    y += m_labelFont->LineHeight() + 6.0f * s;
    x = dl;
    for (int i = 0; i < game::kReportStatusCount; ++i) {
        const auto status = static_cast<game::ReportStatus>(i);
        const std::string name = game::ReportStatusName(status);
        const float pw = m_buttonFont->Measure(name) + 28.0f * s;
        const Hit pill{{x, y}, {x + pw, y + 32.0f * s}};
        const bool on = m_status == status, hover = Inside(mouse, pill.min, pill.max);
        const glm::vec4 colour = StatusColour(status);
        canvas.Rect(pill.min, pill.max, on ? WithAlpha(colour, 0.18f) : (hover ? kCardHover : kCard), 16.0f * s, 1.0f * s,
            on ? colour : (hover ? kBorderStrong : kBorder));
        TextCentred(canvas, *m_buttonFont, (pill.min + pill.max) * 0.5f, name, on ? colour : kText);
        m_statusPills.push_back(pill);
        x += pw + 8.0f * s;
    }
    y += 32.0f * s + 16.0f * s;

    // The staff note.
    canvas.Text(*m_labelFont, {dl, y}, "STAFF NOTE", kTextFaint);
    y += m_labelFont->LineHeight() + 6.0f * s;
    m_noteBox = {{dl, y}, {dr, y + noteH}};
    canvas.Rect(m_noteBox.min, m_noteBox.max, kCard, 8.0f * s, 1.0f * s, m_noteFocus ? WithAlpha(kAccent, 0.7f) : kBorder);
    canvas.PushClip(m_noteBox.min, m_noteBox.max);
    std::vector<std::string> rows = ChatBox::WrapText(*m_bodyFont, m_note.Text(), dr - dl - 24.0f * s);
    if (rows.empty()) rows.emplace_back();
    const float lineH = m_bodyFont->LineHeight() * 1.15f;
    const std::size_t fit = static_cast<std::size_t>(std::max(1.0f, (noteH - 20.0f * s) / lineH));
    const std::size_t first = rows.size() > fit ? rows.size() - fit : 0;
    ty = m_noteBox.min.y + 10.0f * s;
    if (m_note.Empty() && !m_noteFocus) canvas.Text(*m_bodyFont, {dl + 12.0f * s, ty}, "What was done, for the next person to read.", kTextFaint);
    for (std::size_t i = first; i < rows.size(); ++i) {
        const float end = canvas.Text(*m_bodyFont, {dl + 12.0f * s, ty}, rows[i], kText);
        if (i + 1 == rows.size() && m_noteFocus && std::fmod(time, 1.0) < 0.6) {
            canvas.Rect({dl + 12.0f * s + end, ty}, {dl + 13.5f * s + end, ty + m_bodyFont->LineHeight()}, kAccent);
        }
        ty += lineH;
    }
    canvas.PopClip();

    // Save.
    const float sw = m_buttonFont->Measure("Save changes") + 40.0f * s;
    m_save = {{dr - sw, m_max.y - pad - buttonsH}, {dr, m_max.y - pad}};
    Button(canvas, *m_buttonFont, m_save.min, m_save.max, "Save changes", mouse, ButtonStyle::Primary, s, m_dirty);
    if (m_dirty) TextMid(canvas, *m_labelFont, dl, (m_save.min.y + m_save.max.y) * 0.5f, "Unsaved changes", kAccent);
    canvas.End();
}

} // namespace mv
