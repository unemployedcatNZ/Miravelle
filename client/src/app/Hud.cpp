#include "app/MiravelleClient.h"

#include "ui/Hud.h"
#include "ui/Theme.h"
#include "world/DayNight.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <string>

// The heads-up display: clock, XP bar, quest tracker, tips and the names over NPCs.
namespace mv {

void MiravelleClient::DrawQuestLogHint(int screenWidth, int screenHeight)
{
    // A card in the middle of the screen for new players: "Press [Q] or click the journal...",
    // with a trail of gold dots leading down to the Quest Log button. It stays until the Quest Log is
    // opened (or for half a minute), and the button keeps glowing after that.
    using namespace ui;
    constexpr float kDelay = 1.2f; // let the "Quest started" banner have its moment first
    constexpr float kHintSeconds = 30.0f;
    const float t = m_questLogHintTime - kDelay;
    if (m_questLogHintTime < 0.0f || t < 0.0f || t > kHintSeconds || !m_hintTitleFont || !m_hintFont || !m_keyFont) {
        return;
    }
    const float a = std::min(1.0f, t / 0.4f) * std::min(1.0f, (kHintSeconds - t) / 0.8f);
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);

    const std::string heading = "Your Quest Log";
    const std::string before = "Press", middle = "or click the journal icon";
    const std::string footer = "Your quests, and what to do next, are kept there.";
    const float keySize = m_hintFont->LineHeight() + 12.0f;
    const float lineWidth = m_hintFont->Measure(before) + 12.0f + keySize + 12.0f + m_hintFont->Measure(middle);
    const float width = std::max({lineWidth, m_hintTitleFont->Measure(heading), m_hudFont->Measure(footer)}) + 80.0f;
    const float height = m_hintTitleFont->LineHeight() + keySize + m_hudFont->LineHeight() + 92.0f;
    // A gentle rise and fall so it catches the eye.
    const float bob = std::sin(t * 2.5f) * 4.0f;
    const glm::vec2 min(w * 0.5f - width * 0.5f, h * 0.31f + bob);
    const glm::vec2 max = min + glm::vec2(width, height);

    m_canvas->Begin(screenWidth, screenHeight);

    // Gold dots running from the card to the button, flowing toward it.
    glm::vec2 buttonMin, buttonMax;
    if (m_menuBar->ButtonRect("quests", buttonMin, buttonMax)) {
        const glm::vec2 from(max.x - 30.0f, max.y);
        const glm::vec2 to((buttonMin.x + buttonMax.x) * 0.5f, buttonMin.y - 16.0f);
        const float length = glm::distance(from, to);
        const int dots = static_cast<int>(length / 22.0f);
        for (int i = 0; i < dots; ++i) {
            const float f = (static_cast<float>(i) + std::fmod(t * 1.5f, 1.0f)) / static_cast<float>(dots);
            const glm::vec2 mid(to.x, from.y);
            const glm::vec2 p = (1.0f - f) * (1.0f - f) * from + 2.0f * (1.0f - f) * f * mid + f * f * to;
            const float r = 2.5f + 1.5f * f;
            m_canvas->Rect(p - r, p + r, WithAlpha(kAccent, a * (0.3f + 0.6f * f)), r);
        }
    }

    // The card: a dark panel with a soft gold glow behind it.
    const float glow = 0.5f + 0.5f * std::sin(t * 4.0f);
    m_canvas->Shadow(min, max, WithAlpha(kAccent, (0.12f + 0.1f * glow) * a), 16.0f, 24.0f);
    m_canvas->Shadow(min + glm::vec2(0.0f, 6.0f), max + glm::vec2(0.0f, 6.0f), WithAlpha(kShadow, a), 16.0f, 18.0f);
    m_canvas->Rect(min, max, WithAlpha(kPanelSolid, a), 16.0f, 1.0f, WithAlpha(kAccent, (0.35f + 0.3f * glow) * a));

    float y = min.y + 26.0f;
    TextCentred(*m_canvas, *m_hintTitleFont, {w * 0.5f, y + m_hintTitleFont->LineHeight() * 0.5f}, heading, WithAlpha(kText, a));
    y += m_hintTitleFont->LineHeight() + 6.0f;
    m_canvas->Rect({w * 0.5f - 14.0f, y}, {w * 0.5f + 14.0f, y + 2.0f}, WithAlpha(kAccent, a), 1.0f);
    y += 18.0f;

    float x = w * 0.5f - lineWidth * 0.5f;
    const float mid = y + keySize * 0.5f;
    x += TextMid(*m_canvas, *m_hintFont, x, mid, before, WithAlpha(kTextDim, a)) + 12.0f;
    // The Q key as a keycap, pulsing gently.
    const float press = glow * 2.0f;
    m_canvas->Rect({x, y + 3.0f}, {x + keySize, y + keySize + 3.0f}, WithAlpha(glm::vec4(0.0f, 0.0f, 0.0f, 0.5f), a), 8.0f);
    m_canvas->Rect({x, y + press * 0.5f}, {x + keySize, y + keySize + press * 0.5f}, WithAlpha(kAccent, a), 8.0f);
    TextCentred(*m_canvas, *m_keyFont, {x + keySize * 0.5f, mid + press * 0.5f}, "Q", WithAlpha(kOnAccent, a));
    x += keySize + 12.0f;
    TextMid(*m_canvas, *m_hintFont, x, mid, middle, WithAlpha(kTextDim, a));
    y += keySize + 16.0f;

    TextCentred(*m_canvas, *m_hudFont, {w * 0.5f, y + m_hudFont->LineHeight() * 0.5f}, footer, WithAlpha(kTextFaint, a));
    m_canvas->End();
}

float MiravelleClient::ClockSpace() const
{
    return m_hudFont && m_land == Land::Mainland ? 24.0f + m_hudFont->LineHeight() : 0.0f;
}

void MiravelleClient::DrawClock(int screenWidth)
{
    using namespace ui;
    if (!m_hudFont || m_land != Land::Mainland) return; // the island keeps no time
    const float t = TimeOfDay();
    const int minutes = static_cast<int>(t * 24.0f * 60.0f) % (24 * 60);
    const int hour = minutes / 60;
    const std::string text = std::format("{}:{:02} {}", hour % 12 == 0 ? 12 : hour % 12, minutes % 60, hour < 12 ? "AM" : "PM");
    const bool day = hour >= 6 && hour < 18;

    // A small panel centred under the minimap: the sun or moon alongside the time.
    const float cx = (m_minimap->ScreenMin(screenWidth).x + m_minimap->ScreenMax(screenWidth).x) * 0.5f;
    const float top = m_minimap->ScreenMax(screenWidth).y + 5.0f;
    const float width = std::max(m_hudFont->Measure("12:00 PM"), m_hudFont->Measure(text)) + 54.0f;
    const float height = m_hudFont->LineHeight() + 19.0f;
    const glm::vec2 min(cx - width * 0.5f, top), max(cx + width * 0.5f, top + height);
    Panel(*m_canvas, min, max, 1.0f, 12.0f);
    const glm::vec2 icon(min.x + 21.0f, top + height * 0.5f);
    if (day) {
        const glm::vec4 gold{1.0f, 0.8f, 0.28f, 1.0f};
        for (int i = 0; i < 8; ++i) { // rays
            const float a = static_cast<float>(i) * 0.7854f + m_time * 0.3f;
            const glm::vec2 p = icon + glm::vec2(std::cos(a), std::sin(a)) * 10.5f;
            m_canvas->Rect(p - 1.8f, p + 1.8f, gold, 1.8f);
        }
        m_canvas->Rect(icon - 6.5f, icon + 6.5f, gold, 6.5f);
    } else {
        // A crescent: a pale disc with a panel-coloured disc over one side.
        m_canvas->Rect(icon - 8.0f, icon + 8.0f, {0.86f, 0.88f, 1.0f, 1.0f}, 8.0f);
        const glm::vec2 bite = icon + glm::vec2(4.5f, -3.0f);
        m_canvas->Rect(bite - 7.5f, bite + 7.5f, glm::vec4(glm::vec3(kPanel), 1.0f), 7.5f);
    }
    TextCentred(*m_canvas, *m_hudFont, {cx + 14.0f, top + height * 0.5f}, text, kText);
}

void MiravelleClient::DrawExperienceBar(int screenWidth, int screenHeight)
{
    if (!m_hudFont || !m_bannerFont) return;
    const ui::Hud hud{*m_canvas, *m_hudFont, *m_bannerFont, m_plateFont.get()};
    hud.ExperienceBar(screenWidth, screenHeight, m_hud[ui::Widget::Experience], CursorPixels(), m_character.experience, m_xpBarShown);
}

void MiravelleClient::DrawQuestHud(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_hudFont || !m_bannerFont || !m_bannerTitleFont) {
        return;
    }
    m_canvas->Begin(screenWidth, screenHeight);

    // Measure once so the full tracker stays anchored as objectives change.
    struct Card {
        const Quest& quest;
        std::string objective;
        float width;
    };
    std::vector<Card> cards;
    const float h = m_bannerFont->LineHeight() + m_hudFont->LineHeight() + 4.0f;
    glm::vec2 extent(270, 0);
    if (m_settings.showQuestTracker) {
        for (const Quest& q : m_character.quests.All()) {
            if (q.stage != QuestStage::Active) continue;
            auto text = game::TrackedObjective(m_character, q.id);
            const float width = std::max(m_bannerFont->Measure(q.title), m_hudFont->Measure(text));
            extent.x = std::max(extent.x, 52 + width);
            extent.y += h + 32;
            cards.push_back({q, std::move(text), width});
        }
    }
    extent.y = std::max(74.f, extent.y);
    auto& tracker = m_hud.boxes[Index(Widget::Quests)];
    tracker = (m_editLayout ? *m_editLayout : m_settings.layout).Place(Widget::Quests,
        glm::vec2(screenWidth, screenHeight), {20, 146}, extent);
    glm::vec2 at = tracker.min + glm::vec2(36, 12);
    for (const auto& [q, objective, w] : cards) {
        const glm::vec2 cMin = at - glm::vec2(36.0f, 12.0f), cMax = at + glm::vec2(w + 16.0f, h + 12.0f);
        m_canvas->Shadow(cMin, cMax, WithAlpha(kShadow, 0.6f), 10.0f, 12.0f);
        m_canvas->Gradient(cMin, cMax, kPanelSolid, WithAlpha(kPanel, 0.78f), 7.0f, true);
        const glm::vec2 point(cMin.x + 18.0f, at.y + m_bannerFont->LineHeight() * 0.5f);
        Stud(*m_canvas, point, 8.0f, kStar);
        m_canvas->Line(point + glm::vec2(0, 11), {point.x, cMax.y - 12.0f}, 1.0f, kBorderStrong);
        m_canvas->Text(*m_bannerFont, at, q.title, kAccent);
        m_canvas->Text(*m_hudFont, at + glm::vec2(0.0f, m_bannerFont->LineHeight() + 4.0f), objective, kTextDim);
        at.y += h + 32.0f;
    }

    // "Quest started" / "Quest complete" / "Level up" across the upper middle of the screen, fading out.
    constexpr float kBannerSeconds = 4.0f;
    if (!m_banners.empty()) {
        const Banner& banner = m_banners.front();
        const float fadeIn = std::min(1.0f, m_bannerTime / 0.3f);
        const float fadeOut = std::min(1.0f, (kBannerSeconds - m_bannerTime) / 0.8f);
        const float a = fadeIn * fadeOut;
        const float rise = (1.0f - fadeIn) * 10.0f;
        const float cx = static_cast<float>(screenWidth) * 0.5f;
        const float y = static_cast<float>(screenHeight) * 0.2f + rise;
        // A wide, soft dark band behind the words so they read over any sky.
        const float tw = m_bannerTitleFont->Measure(banner.title);
        const float bandH = m_bannerFont->LineHeight() + m_bannerTitleFont->LineHeight() + (banner.detail.empty() ? 0.0f : m_hudFont->LineHeight() + 10.0f) + 30.0f;
        m_canvas->Shadow({cx - tw * 0.5f - 40.0f, y - 6.0f}, {cx + tw * 0.5f + 40.0f, y + bandH - 18.0f}, {0.0f, 0.0f, 0.0f, 0.35f * a}, 30.0f, 50.0f);
        std::string heading = banner.heading;
        for (char& ch : heading) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
        TextCentred(*m_canvas, *m_bannerFont, {cx, y + m_bannerFont->LineHeight() * 0.5f}, heading, WithAlpha(kAccent, a));
        const float titleY = y + m_bannerFont->LineHeight() + 6.0f;
        m_canvas->TextHalo(*m_bannerTitleFont, {cx - tw * 0.5f, titleY}, banner.title, WithAlpha(kText, a), {0.0f, 0.0f, 0.0f, 0.5f * a}, 2.0f);
        const float ruleY = titleY + m_bannerTitleFont->LineHeight() + 6.0f;
        const float ruleW = std::min(tw * 0.5f, 120.0f) * std::min(1.0f, m_bannerTime / 0.6f);
        m_canvas->Rect({cx - ruleW * 0.5f, ruleY}, {cx + ruleW * 0.5f, ruleY + 1.5f}, WithAlpha(kAccent, 0.8f * a), 1.0f);
        if (!banner.detail.empty()) {
            const float dw = m_hudFont->Measure(banner.detail);
            m_canvas->TextHalo(*m_hudFont, {cx - dw * 0.5f, ruleY + 10.0f}, banner.detail, WithAlpha(kTextDim, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 1.2f);
        }
    }

    // Quest progress ("Collected 2/4 Stone"), lower than the banners so both can show: pops in, then fades.
    constexpr float kProgressSeconds = 2.6f;
    if (!m_progressText.empty() && m_progressTime < kProgressSeconds) {
        const float a = std::min({1.0f, m_progressTime / 0.12f, (kProgressSeconds - m_progressTime) / 0.7f});
        const float pop = 1.0f + 0.25f * std::max(0.0f, 1.0f - m_progressTime / 0.2f);
        const float cx = static_cast<float>(screenWidth) * 0.5f;
        const float y = static_cast<float>(screenHeight) * 0.34f - 8.0f * std::min(1.0f, m_progressTime / 0.3f);
        // Done with that objective: in gold; still counting: in white.
        const auto slash = m_progressText.rfind('/');
        bool done = false;
        if (slash != std::string::npos) {
            const auto start = m_progressText.rfind(' ', slash);
            const std::string have = m_progressText.substr(start == std::string::npos ? 0 : start + 1, slash - (start == std::string::npos ? 0 : start + 1));
            const std::string need = m_progressText.substr(slash + 1, m_progressText.find(' ', slash) - slash - 1);
            done = !have.empty() && have == need;
        }
        const float tw = m_bannerTitleFont->Measure(m_progressText) * pop;
        m_canvas->Shadow({cx - tw * 0.5f - 30.0f, y - 4.0f}, {cx + tw * 0.5f + 30.0f, y + m_bannerTitleFont->LineHeight() + 4.0f}, {0.0f, 0.0f, 0.0f, 0.3f * a}, 24.0f, 40.0f);
        m_canvas->TextHalo(*m_bannerTitleFont, {cx - tw * 0.5f, y}, m_progressText, WithAlpha(done ? kAccent : kText, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 2.0f);
    }
    m_canvas->End();
}

void MiravelleClient::DrawNpcLabels(int screenWidth, int screenHeight)
{
    if (!m_hudFont) {
        return;
    }
    const bool modal = m_editLayout.has_value() || m_dragPanel || m_reportWindow->IsOpen() || m_staffWindow->IsOpen();
    const int hovered = (modal || GetWindow().IsMouseCaptured() || m_dialogue->Contains(CursorPixels()) || m_menuBar->Contains(CursorPixels()) || m_journal->Contains(CursorPixels()) || m_settingsWindow->Contains(CursorPixels()) ||
                          m_bagWindow->Contains(CursorPixels()) || m_skillsWindow->Contains(CursorPixels()))
        ? -1
        : PickNpc(CursorPixels());
    const bool overUi = modal || GetWindow().IsMouseCaptured() || m_dialogue->Contains(CursorPixels()) || m_menuBar->Contains(CursorPixels()) ||
                        m_journal->Contains(CursorPixels()) || m_settingsWindow->Contains(CursorPixels()) || m_bagWindow->Contains(CursorPixels()) ||
                        m_skillsWindow->Contains(CursorPixels());
    const int hoveredTree = hovered < 0 && !overUi ? PickTree(CursorPixels()) : -1;
    UpdateCursor(overUi, hovered >= 0);
    const std::uint32_t hoveredCreature = hovered < 0 ? m_hoveredCreature : 0;
    const std::uint32_t hoveredCorpse = hovered < 0 && hoveredCreature == 0 ? m_hoveredCorpse : 0;
    const int hoveredGate = hovered < 0 && hoveredTree < 0 && hoveredCreature == 0 && !overUi ? PickGate(CursorPixels()) : -1;
    const std::uint32_t hoveredItem = hovered < 0 && hoveredCreature == 0 && !overUi ? PickGroundItem(CursorPixels()) : 0;
    const game::GroundItem* hoveredGround = hoveredItem ? m_ground.Find(hoveredItem) : nullptr;
    const bool hoveredSmelter = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !overUi && PickSmelter(CursorPixels());
    const bool hoveredWater = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !hoveredSmelter && !overUi && PickWater(CursorPixels()).has_value();
    const bool hoveredFire = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !hoveredSmelter && !hoveredWater && !overUi && PickFire(CursorPixels());
    const game::Examinable* hoveredThing = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !overUi ? PickExaminable(CursorPixels()) : nullptr;
    m_canvas->Begin(screenWidth, screenHeight);
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        const Npc& n = m_npcs[static_cast<std::size_t>(i)];
        if (glm::distance(n.position, m_player.position) > 35.0f || !NpcShown(n)) {
            continue;
        }
        // Name above their head, in yellow.
        const glm::vec4 clip = m_lastViewProj * glm::vec4(n.position + glm::vec3(0.0f, n.Height() + 0.35f, 0.0f), 1.0f);
        if (clip.w <= 0.1f) {
            continue;
        }
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float w = m_hudFont->Measure(n.name);
        const glm::vec4 color = i == hovered ? ui::kText : ui::kAccent;
        // Only for whoever is under the cursor.
        if (m_settings.showNames && i == hovered) {
            m_canvas->TextHalo(*m_hudFont, {p.x - w * 0.5f, p.y - m_hudFont->LineHeight()}, n.name, color, {0.0f, 0.0f, 0.0f, 0.75f}, 1.6f);
            // And what they teach, under it.
            if (const auto taught = game::TrainerOf(n.id); taught != game::CharacterClass::None && m_plateFont) {
                const std::string trainer = std::string(game::ClassName(taught)) + " trainer";
                m_canvas->TextHalo(*m_plateFont, {p.x - m_plateFont->Measure(trainer) * 0.5f, p.y}, trainer, ui::kText, {0.0f, 0.0f, 0.0f, 0.75f}, 1.4f);
            }
        }
        // Quest marker above the name, bobbing gently.
        if (const std::string marker = game::QuestMarkerFor(m_character, n.id); !marker.empty() && m_bannerTitleFont) {
            const float mw = m_bannerTitleFont->Measure(marker);
            const float bob = std::sin(m_time * 3.0f) * 3.0f;
            m_canvas->TextHalo(*m_bannerTitleFont, {p.x - mw * 0.5f, p.y - m_hudFont->LineHeight() - m_bannerTitleFont->LineHeight() + bob}, marker,
                ui::kAccent, {0.0f, 0.0f, 0.0f, 0.75f}, 2.0f);
        }
    }
    // "Talk to Kyron" (or "Chop down Tree") beside the cursor while hovering someone or something.
    std::string creatureName;
    if (hoveredCreature != 0 || hoveredCorpse != 0) {
        const game::CreatureDef* def = game::GetContent().FindCreature(m_creatureViews.at(hoveredCreature != 0 ? hoveredCreature : hoveredCorpse).kind);
        creatureName = def ? def->name : "creature";
    }
    std::string groundName;
    if (hoveredGround) {
        const ItemDef* def = FindItem(hoveredGround->item);
        groundName = def ? def->name : hoveredGround->item;
        if (hoveredGround->count > 1) groundName = std::to_string(hoveredGround->count) + " " + groundName;
    }
    if (hovered >= 0 || hoveredTree >= 0 || hoveredGate >= 0 || hoveredCreature != 0 || hoveredCorpse != 0 || hoveredGround || hoveredSmelter || hoveredWater || hoveredFire || hoveredThing) {
        const std::string text = hovered >= 0       ? "Talk to " + m_npcs[static_cast<std::size_t>(hovered)].name
                                 : hoveredCreature != 0 ? "Attack " + creatureName
                                 : hoveredCorpse != 0 ? "Loot " + creatureName
                                 : hoveredGround ? "Pick up " + groundName
                                 : hoveredSmelter ? std::string("Smelt Stone")
                                 : hoveredWater ? std::string("Fish")
                                 : hoveredFire ? std::string("Cook")
                                 : hoveredThing ? "Examine " + hoveredThing->name
                                 : hoveredTree >= 0 ? std::string(IsRock(hoveredTree) ? "Mine Rock" : "Chop down Tree")
                                 : m_gates.IsOpen(static_cast<std::size_t>(hoveredGate)) ? std::string("Close Gate")
                                                                                          : std::string("Open Gate");
        const glm::vec2 at = CursorPixels() + glm::vec2(18.0f, 14.0f);
        const float w = m_hudFont->Measure(text);
        const glm::vec2 tMin = at - glm::vec2(10.0f, 5.0f), tMax = at + glm::vec2(w + 10.0f, m_hudFont->LineHeight() + 5.0f);
        m_canvas->Shadow(tMin, tMax, ui::kShadow, 7.0f, 8.0f);
        m_canvas->Rect(tMin, tMax, ui::kPanelSolid, 7.0f, 1.0f, ui::kBorderStrong);
        m_canvas->Text(*m_hudFont, at, text, ui::kText);
    }
    m_canvas->End();
}

} // namespace mv
