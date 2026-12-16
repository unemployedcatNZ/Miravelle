#include "ReportWindow.h"

#include "ChatBox.h"
#include "TextInput.h"
#include "Theme.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Reports.h"

#include <algorithm>
#include <cmath>

namespace mv {

using namespace ui;

ReportWindow::ReportWindow(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void ReportWindow::LoadFonts(float scale)
{
    const std::string dir = m_assets + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, std::round(22.0f * scale));
    m_labelFont = Font::Load(dir + kFontSemiBold, std::round(13.0f * scale));
    m_bodyFont = Font::Load(dir + kFontRegular, std::round(15.0f * scale));
    m_buttonFont = Font::Load(dir + kFontMedium, std::round(14.5f * scale));
    m_fontScale = scale;
}

void ReportWindow::Open(const std::string& name)
{
    m_open = true;
    m_name.SetText(name);
    m_description.Clear();
    m_category = -1;
    m_focus = name.empty() ? Focus::Name : Focus::Description;
    m_submitted.reset();
}

bool ReportWindow::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_min, m_max);
}

bool ReportWindow::Ready() const
{
    return !game::TidyName(m_name.Text()).empty() && m_category >= 0 && !game::CleanReportText(m_description.Text()).empty();
}

void ReportWindow::Submit()
{
    if (!Ready()) return;
    m_submitted = net::SubmitReport{game::TidyName(m_name.Text()), static_cast<game::ReportCategory>(m_category),
        game::CleanReportText(m_description.Text())};
    MV_INFO("Report about {} ready to send", m_submitted->reported);
    m_open = false;
}

std::optional<net::SubmitReport> ReportWindow::TakeSubmitted()
{
    std::optional<net::SubmitReport> out = std::move(m_submitted);
    m_submitted.reset();
    return out;
}

bool ReportWindow::HandleClick(glm::vec2 p)
{
    if (!m_open) return false;
    if (Inside(p, m_closeMin, m_closeMax) || Inside(p, m_cancelMin, m_cancelMax)) {
        m_open = false;
        return true;
    }
    if (Inside(p, m_sendMin, m_sendMax)) {
        Submit();
        return true;
    }
    if (Inside(p, m_nameMin, m_nameMax)) {
        m_focus = Focus::Name;
        return true;
    }
    if (Inside(p, m_descMin, m_descMax)) {
        m_focus = Focus::Description;
        return true;
    }
    for (std::size_t i = 0; i < m_categoryRects.size(); ++i) {
        const glm::vec4& r = m_categoryRects[i];
        if (Inside(p, {r.x, r.y}, {r.z, r.w})) {
            m_category = static_cast<int>(i);
            return true;
        }
    }
    return Contains(p);
}

bool ReportWindow::HandleEvent(const SDL_Event& event)
{
    if (!m_open) return false;
    if (event.type == SDL_EVENT_KEY_DOWN) {
        const SDL_Keycode key = event.key.key;
        if (key == SDLK_ESCAPE) {
            m_open = false;
            return true;
        }
        if (key == SDLK_TAB) {
            m_focus = m_focus == Focus::Name ? Focus::Description : Focus::Name;
            return true;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (m_focus == Focus::Name) {
                m_focus = Focus::Description;
            } else if ((event.key.mod & SDL_KMOD_CTRL) != 0) {
                Submit(); // Ctrl+Enter sends from the description
            }
            return true;
        }
    }
    TextField& field = m_focus == Focus::Name ? m_name : m_description;
    const bool used = EditText(field, event);
    if (m_focus == Focus::Description) m_description.MoveEnd(); // the description's caret stays at the end
    return used || event.type == SDL_EVENT_KEY_DOWN;
}

void ReportWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, double time)
{
    if (!m_open) return;
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float s = std::clamp(std::min(h / 820.0f, w / 1300.0f), 0.75f, 2.5f);
    if (std::abs(s - m_fontScale) > 0.04f) LoadFonts(s);
    if (!m_titleFont || !m_labelFont || !m_bodyFont || !m_buttonFont) return;

    const float width = 560.0f * s, height = 560.0f * s;
    m_min = {(w - width) * 0.5f, (h - height) * 0.5f};
    m_max = m_min + glm::vec2(width, height);
    const float pad = 28.0f * s;
    const float left = m_min.x + pad, right = m_max.x - pad;
    const bool blink = std::fmod(time, 1.0) < 0.6;

    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {w, h}, kBackdrop);
    Panel(canvas, m_min, m_max, s, 16.0f);

    // Title, with the red ! beside it, and the close button.
    float y = m_min.y + pad - 4.0f * s;
    const float bang = 11.0f * s;
    const glm::vec2 bc(left + bang, y + m_titleFont->LineHeight() * 0.5f);
    canvas.Rect(bc - bang, bc + bang, WithAlpha(kDanger, 0.18f), bang, 1.5f * s, kDanger);
    TextCentred(canvas, *m_labelFont, bc, "!", kDanger);
    Title(canvas, *m_titleFont, {left + bang * 2.0f + 12.0f * s, y}, "Report a Player", s);
    m_closeMax = {m_max.x - 14.0f * s, m_min.y + 14.0f * s + 30.0f * s};
    m_closeMin = m_closeMax - glm::vec2(30.0f * s);
    m_closeMin.y = m_min.y + 14.0f * s;
    m_closeMax.y = m_closeMin.y + 30.0f * s;
    CloseButton(canvas, m_closeMin, m_closeMax, mouse, s);
    y += m_titleFont->LineHeight() + 22.0f * s;

    const std::string intro = "Tell the staff about a player breaking the rules. They won't be told who reported them.";
    for (const std::string& line : ChatBox::WrapText(*m_bodyFont, intro, right - left)) {
        canvas.Text(*m_bodyFont, {left, y}, line, kTextDim);
        y += m_bodyFont->LineHeight() * 1.15f;
    }
    y += 14.0f * s;

    // A text box: its label above, a card, the text and (when focused) a caret.
    const float boxPad = 12.0f * s;
    auto label = [&](const char* text) {
        canvas.Text(*m_labelFont, {left, y}, text, kTextDim);
        y += m_labelFont->LineHeight() + 6.0f * s;
    };

    label("PLAYER");
    m_nameMin = {left, y};
    m_nameMax = {right, y + m_bodyFont->LineHeight() + boxPad * 1.6f};
    const bool nameFocus = m_focus == Focus::Name;
    canvas.Rect(m_nameMin, m_nameMax, kCard, 8.0f * s, 1.0f * s, nameFocus ? WithAlpha(kAccent, 0.7f) : kBorder);
    const glm::vec2 nameAt(m_nameMin.x + boxPad, (m_nameMin.y + m_nameMax.y) * 0.5f - m_bodyFont->LineHeight() * 0.5f);
    if (m_name.Empty() && !nameFocus) {
        canvas.Text(*m_bodyFont, nameAt, "Their character's name", kTextFaint);
    } else {
        canvas.Text(*m_bodyFont, nameAt, m_name.Text(), kText);
    }
    if (nameFocus && blink) {
        const float cx = nameAt.x + m_bodyFont->Measure(std::string_view(m_name.Text()).substr(0, m_name.Caret()));
        canvas.Rect({cx, nameAt.y}, {cx + 1.5f * s, nameAt.y + m_bodyFont->LineHeight()}, kAccent);
    }
    y = m_nameMax.y + 18.0f * s;

    // Categories: a pill each, the chosen one gold. Wraps onto a second row as needed.
    label("WHAT KIND OF TROUBLE");
    m_categoryRects.assign(game::kReportCategoryCount, glm::vec4(0.0f));
    float x = left;
    const float pillH = 32.0f * s;
    for (int i = 0; i < game::kReportCategoryCount; ++i) {
        const std::string name = game::ReportCategoryName(static_cast<game::ReportCategory>(i));
        const float pw = m_buttonFont->Measure(name) + 28.0f * s;
        if (x + pw > right) {
            x = left;
            y += pillH + 8.0f * s;
        }
        const glm::vec2 pMin(x, y), pMax(x + pw, y + pillH);
        const bool chosen = m_category == i, hover = Inside(mouse, pMin, pMax);
        canvas.Rect(pMin, pMax, chosen ? kAccentSoft : (hover ? kCardHover : kCard), pillH * 0.5f, 1.0f * s,
            chosen ? kAccent : (hover ? kBorderStrong : kBorder));
        TextCentred(canvas, *m_buttonFont, (pMin + pMax) * 0.5f, name, chosen ? kAccent : kText);
        m_categoryRects[static_cast<std::size_t>(i)] = {pMin.x, pMin.y, pMax.x, pMax.y};
        x += pw + 8.0f * s;
    }
    y += pillH + 18.0f * s;

    // What happened: a taller box, the words wrapped, with a count of what's left.
    label("WHAT HAPPENED");
    const float buttonsH = 40.0f * s;
    m_descMin = {left, y};
    m_descMax = {right, m_max.y - pad - buttonsH - 30.0f * s};
    const bool descFocus = m_focus == Focus::Description;
    canvas.Rect(m_descMin, m_descMax, kCard, 8.0f * s, 1.0f * s, descFocus ? WithAlpha(kAccent, 0.7f) : kBorder);
    canvas.PushClip(m_descMin, m_descMax);
    const float lineH = m_bodyFont->LineHeight() * 1.15f;
    std::vector<std::string> rows = ChatBox::WrapText(*m_bodyFont, m_description.Text(), m_descMax.x - m_descMin.x - boxPad * 2.0f);
    if (rows.empty()) rows.emplace_back();
    // Keep the end (where the caret is) in view.
    const int fit = std::max(1, static_cast<int>((m_descMax.y - m_descMin.y - boxPad * 2.0f) / lineH));
    const std::size_t first = rows.size() > static_cast<std::size_t>(fit) ? rows.size() - static_cast<std::size_t>(fit) : 0;
    float ty = m_descMin.y + boxPad;
    if (m_description.Empty() && !descFocus) {
        canvas.Text(*m_bodyFont, {m_descMin.x + boxPad, ty}, "Say what they did, where and when.", kTextFaint);
    }
    for (std::size_t i = first; i < rows.size(); ++i) {
        const float end = canvas.Text(*m_bodyFont, {m_descMin.x + boxPad, ty}, rows[i], kText);
        if (i + 1 == rows.size() && descFocus && blink) {
            const float cx = m_descMin.x + boxPad + end;
            canvas.Rect({cx, ty}, {cx + 1.5f * s, ty + m_bodyFont->LineHeight()}, kAccent);
        }
        ty += lineH;
    }
    canvas.PopClip();
    std::size_t used = 0;
    for (const char c : m_description.Text()) used += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
    const std::string count = std::to_string(game::kMaxReportLength - std::min(used, game::kMaxReportLength)) + " left";
    canvas.Text(*m_labelFont, {right - m_labelFont->Measure(count), m_descMax.y + 6.0f * s}, count, kTextFaint);

    // Cancel and Send.
    m_sendMax = {right, m_max.y - pad};
    m_sendMin = m_sendMax - glm::vec2(m_buttonFont->Measure("Send report") + 44.0f * s, buttonsH);
    m_cancelMax = {m_sendMin.x - 10.0f * s, m_sendMax.y};
    m_cancelMin = m_cancelMax - glm::vec2(m_buttonFont->Measure("Cancel") + 40.0f * s, buttonsH);
    Button(canvas, *m_buttonFont, m_cancelMin, m_cancelMax, "Cancel", mouse, ButtonStyle::Secondary, s);
    Button(canvas, *m_buttonFont, m_sendMin, m_sendMax, "Send report", mouse, ButtonStyle::Primary, s, Ready());
    TextMid(canvas, *m_labelFont, left, (m_sendMin.y + m_sendMax.y) * 0.5f, "Tab: next box", kTextFaint);
    canvas.End();
}

} // namespace mv
