#include "ChatBox.h"

#include "Theme.h"
#include "miravelle/shared/net/Protocol.h"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <vector>

namespace mv {

namespace {

constexpr float kWidth = 440.0f;
constexpr float kPad = 12.0f;
constexpr int kShownLines = 9;           // wrapped rows shown at once
constexpr double kFadeAfterSeconds = 25.0; // when not typing, lines fade out after this long
constexpr double kFadeSeconds = 3.0;

// Breaks text into rows no wider than `width`, at spaces where it can (long words are split anywhere).
std::vector<std::string> Wrap(const Font& font, const std::string& text, float width, float firstIndent)
{
    std::vector<std::string> rows;
    std::string row;
    float limit = width - firstIndent;
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t end = text.find(' ', i);
        if (end == std::string::npos) end = text.size();
        const std::string word = text.substr(i, end - i);
        const std::string tryRow = row.empty() ? word : row + " " + word;
        if (font.Measure(tryRow) <= limit || row.empty()) {
            row = tryRow;
            // A single word too long for a row: cut it, a character at a time.
            while (font.Measure(row) > limit && row.size() > 1) {
                std::size_t cut = row.size();
                do {
                    --cut;
                } while (cut > 0 && (static_cast<unsigned char>(row[cut]) & 0xC0) == 0x80);
                std::size_t keep = cut;
                while (keep > 1 && font.Measure(row.substr(0, keep)) > limit) {
                    do {
                        --keep;
                    } while (keep > 0 && (static_cast<unsigned char>(row[keep]) & 0xC0) == 0x80);
                }
                rows.push_back(row.substr(0, keep));
                row = row.substr(keep);
                limit = width;
            }
        } else {
            rows.push_back(row);
            row = word;
            limit = width;
        }
        i = end + 1;
    }
    if (!row.empty() || rows.empty()) rows.push_back(row);
    return rows;
}

} // namespace

std::vector<std::string> ChatBox::WrapText(const Font& font, const std::string& text, float width, float firstIndent)
{
    return Wrap(font, text, width, firstIndent);
}

ChatBox::ChatBox()
    : m_field(net::kMaxChatLength)
{
}

namespace {

// The wall clock now, as "14:05".
std::string ClockNow()
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[8];
    std::strftime(text, sizeof(text), "%H:%M", &local);
    return text;
}

std::string Lower(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char* const kNoParty = "Sorry, you're not in a party.";
const char* const kNoGuild = "Sorry, you're not in a guild.";

} // namespace

void ChatBox::AddLine(const std::string& from, const std::string& text, Kind kind, double time)
{
    m_lines.push_back({from, text, kind, time, ClockNow()});
    while (m_lines.size() > kHistory) m_lines.pop_front();
}

void ChatBox::Open(const std::string& text)
{
    m_typing = true;
    m_field.Clear();
    m_field.Insert(text);
}

void ChatBox::Submit(const std::string& typed)
{
    if (typed.empty() || typed[0] != '/') {
        m_sent = typed;
        return;
    }
    const std::size_t space = typed.find(' ');
    const std::string command = Lower(typed.substr(1, space == std::string::npos ? std::string::npos : space - 1));
    const std::string rest = space == std::string::npos ? std::string() : typed.substr(space + 1);
    if (command == "weather") {
        m_sent = "/weather " + Lower(rest); // permission and interpretation belong to the world server
    } else if (command == "staff" || command == "kick" || command == "suspend" || command == "ban" || command == "unban" || command == "record" ||
               command == "level" || command == "choosepath") {
        m_sent = "/" + command + " " + rest; // likewise: the server decides who may
    } else if (command == "s" || command == "say") {
        if (!rest.empty()) m_sent = rest;
    } else if (command == "p" || command == "party") {
        AddLine("", kNoParty, Kind::Error, m_now);
    } else if (command == "g" || command == "guild") {
        AddLine("", kNoGuild, Kind::Error, m_now);
    } else if (!command.empty()) {
        AddLine("", "There's no /" + command + " command.", Kind::Error, m_now);
    }
}

void ChatBox::CheckChannelSwitch()
{
    const std::string t = Lower(m_field.Text());
    if (t == "/p " || t == "/party ") {
        AddLine("", kNoParty, Kind::Error, m_now);
        m_field.Clear();
    } else if (t == "/g " || t == "/guild ") {
        AddLine("", kNoGuild, Kind::Error, m_now);
        m_field.Clear();
    } else if (t == "/s " || t == "/say ") {
        m_field.Clear(); // already speaking to everyone
    }
}

void ChatBox::Close()
{
    m_typing = false;
    m_field.Clear();
}

bool ChatBox::HandleEvent(const SDL_Event& event)
{
    if (!m_typing) return false;
    switch (event.type) {
    case SDL_EVENT_TEXT_INPUT:
        m_field.Insert(event.text.text);
        CheckChannelSwitch();
        return true;
    case SDL_EVENT_KEY_DOWN: {
        const SDL_Keycode key = event.key.key;
        const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (event.key.repeat) return true;
            const std::string typed = m_field.Text();
            Close();
            if (!typed.empty()) Submit(typed);
        } else if (key == SDLK_ESCAPE) {
            Close();
        } else if (key == SDLK_BACKSPACE) {
            ctrl ? m_field.BackspaceWord() : m_field.Backspace();
        } else if (key == SDLK_DELETE) {
            m_field.Delete();
        } else if (key == SDLK_LEFT) {
            ctrl ? m_field.MoveWordLeft() : m_field.MoveLeft();
        } else if (key == SDLK_RIGHT) {
            ctrl ? m_field.MoveWordRight() : m_field.MoveRight();
        } else if (key == SDLK_HOME) {
            m_field.MoveHome();
        } else if (key == SDLK_END) {
            m_field.MoveEnd();
        } else if (key == SDLK_V && ctrl) {
            if (char* text = SDL_GetClipboardText()) {
                m_field.Insert(text);
                SDL_free(text);
            }
        }
        return true; // nothing typed into the chat reaches the game
    }
    case SDL_EVENT_KEY_UP:
        return true;
    default:
        return false;
    }
}

std::optional<std::string> ChatBox::TakeSent()
{
    std::optional<std::string> sent = std::move(m_sent);
    m_sent.reset();
    return sent;
}

bool ChatBox::Contains(glm::vec2 pixel) const
{
    return m_typing && ui::Inside(pixel, m_min, m_max);
}

glm::vec2 ChatBox::Size(const Font& font) const
{
    return {kWidth, (font.LineHeight() + 3) * kShownLines + kPad + font.LineHeight() + 20};
}

void ChatBox::Draw(Canvas& canvas, const Font& font, glm::vec2 bottomLeft, double time)
{
    using namespace ui;
    m_now = time;
    if (m_typing) m_openedAt = time;
    const float rowH = font.LineHeight() + 3.0f;
    const float inputH = font.LineHeight() + 14.0f;
    const float left = bottomLeft.x, bottom = bottomLeft.y;
    const float textW = kWidth - kPad * 2.0f;

    // Lay out the newest rows, newest at the bottom, each fading on its own when nobody is chatting.
    struct Row {
        std::string stamp, from, text;
        Kind kind;
        float alpha;
    };
    std::vector<Row> rows;
    for (auto it = m_lines.rbegin(); it != m_lines.rend() && static_cast<int>(rows.size()) < kShownLines; ++it) {
        const double age = time - std::max(it->time, m_openedAt);
        const float alpha = static_cast<float>(std::clamp(1.0 - (age - kFadeAfterSeconds) / kFadeSeconds, 0.0, 1.0));
        const std::string stamp = "[" + it->stamp + "] ";
        const std::string prefix = it->from.empty() ? "" : "[" + it->from + "]: ";
        const float indent = font.Measure(stamp) + (prefix.empty() ? 0.0f : font.Measure(prefix));
        std::vector<std::string> wrapped = Wrap(font, it->text, textW, indent);
        for (int k = static_cast<int>(wrapped.size()) - 1; k >= 0 && static_cast<int>(rows.size()) < kShownLines; --k) {
            rows.push_back({k == 0 ? stamp : "", k == 0 ? prefix : "", wrapped[static_cast<std::size_t>(k)], it->kind, alpha});
        }
    }

    // The panel behind: clear while typing, faint otherwise, gone once everything's faded.
    float panelAlpha = m_typing ? 1.0f : 0.0f;
    for (const Row& r : rows) panelAlpha = std::max(panelAlpha, r.alpha * 0.82f);
    const float listH = static_cast<float>(std::max(m_typing ? 3 : 1, static_cast<int>(rows.size()))) * rowH + kPad;
    const float top = bottom - listH - (m_typing ? inputH + 6.0f : 0.0f);
    m_min = {left, top};
    m_max = {left + kWidth, bottom};
    if (panelAlpha > 0.01f) {
        canvas.Shadow(m_min, m_max, WithAlpha(kShadow, 0.6f * panelAlpha), 12.0f, 14.0f);
        canvas.Rect(m_min, m_max, WithAlpha(kPanel, 0.75f * panelAlpha), 12.0f, 1.0f, WithAlpha(kBorder, panelAlpha));
    }

    float y = bottom - (m_typing ? inputH + 6.0f : 0.0f) - kPad * 0.5f - rowH;
    for (const Row& r : rows) {
        if (r.alpha <= 0.01f && !m_typing) {
            y -= rowH;
            continue;
        }
        const float a = m_typing ? 1.0f : r.alpha;
        float x = left + kPad;
        if (!r.stamp.empty()) {
            x += canvas.TextHalo(font, {x, y}, r.stamp, WithAlpha(kTextFaint, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 1.2f);
        }
        if (!r.from.empty()) {
            x += canvas.TextHalo(font, {x, y}, r.from, WithAlpha(kAccent, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 1.2f);
        }
        const glm::vec4 colour = r.kind == Kind::Error ? kDanger : r.kind == Kind::System ? kInfo : kText;
        canvas.TextHalo(font, {x, y}, r.text, WithAlpha(colour, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 1.2f);
        y -= rowH;
    }

    if (m_typing) {
        // The line being typed, with a blinking caret.
        const glm::vec2 iMin(left + 8.0f, bottom - inputH - 8.0f), iMax(left + kWidth - 8.0f, bottom - 8.0f);
        canvas.Rect(iMin, iMax, kCard, 8.0f, 1.0f, kAccentSoft);
        const glm::vec2 at(iMin.x + 10.0f, iMin.y + 7.0f);
        const std::string label = "Say: ";
        const float lw = canvas.Text(font, at, label, kTextDim);
        canvas.PushClip(iMin, iMax);
        const std::string& text = m_field.Text();
        // Keep the caret in view: scroll the text left once it's longer than the box.
        const float room = iMax.x - 10.0f - (at.x + lw);
        const float caretX = font.Measure(std::string_view(text).substr(0, m_field.Caret()));
        const float scroll = std::max(0.0f, caretX - room + 4.0f);
        canvas.Text(font, {at.x + lw - scroll, at.y}, text, kText);
        if (std::fmod(time, 1.0) < 0.6) {
            const float cx = at.x + lw + caretX - scroll;
            canvas.Rect({cx, at.y}, {cx + 1.5f, at.y + font.LineHeight()}, kAccent);
        }
        canvas.PopClip();
    }
}

} // namespace mv
