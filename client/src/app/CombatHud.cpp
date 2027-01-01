#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"
#include "ui/Hud.h"
#include "ui/Icons.h"
#include "ui/Layout.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <utility>

// The fight on screen: damage numbers, health bars, unit frames and the action bar.
namespace mv {

namespace {

const glm::vec4 kHitColor{1.0f, 0.93f, 0.7f, 1.0f};    // damage we do

// NPCs aren't fought yet, so their health is just what a player of their level would have.
int NpcMaxHealth(int level) { return 20 + 5 * (std::max(1, level) - 1); }

} // namespace

void MiravelleClient::AddFloater(glm::vec3 at, std::string text, glm::vec4 color)
{
    m_floaters.push_back({at, std::move(text), color, m_time});
}

void MiravelleClient::ShowCreatureHit(const game::Event& e)
{
    const auto it = m_creatureViews.find(e.entity);
    const glm::vec3 at = it != m_creatureViews.end() ? CreatureFeet(it->second)
                                                     : glm::vec3(e.position.x, m_scene->collision->GroundHeight(e.position.x, e.position.y, 50.0f, 0.0f), e.position.y);
    AddFloater(at + glm::vec3(0.0f, (it != m_creatureViews.end() ? CreatureHeight(it->second) : PigModel::kHeight) + 0.9f, 0.0f), std::to_string(e.amount), kHitColor);
}

void MiravelleClient::DrawCreaturePlates(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_plateFont) return;
    bool any = false;
    for (const auto& [id, v] : m_creatureViews) any = any || v.plate > 0.01f || (v.flags & net::kCreatureLootable);
    if (!any) return;
    m_canvas->Begin(screenWidth, screenHeight);

    // Corpses with something on them for us: a gold glint twinkling just above, so they're easy to spot.
    for (const auto& [id, v] : m_creatureViews) {
        if (!(v.flags & net::kCreatureLootable)) continue;
        const glm::vec3 above = CreatureFeet(v) + glm::vec3(0.0f, 0.55f, 0.0f);
        const float distance = glm::distance(m_player.position, above);
        if (distance > 45.0f) continue;
        const glm::vec4 clip = m_lastViewProj * glm::vec4(above, 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float fade = 1.0f - glm::smoothstep(35.0f, 45.0f, distance);
        const float near = std::clamp(14.0f / std::max(distance, 1.0f), 0.55f, 1.4f); // smaller further off
        const float t = m_time * 2.2f + static_cast<float>(id) * 1.3f;
        const float twinkle = 0.65f + 0.35f * std::sin(t);
        const float size = 15.0f * near * (0.8f + 0.25f * std::sin(t * 1.7f));
        const glm::vec4 gold{1.0f, 0.84f, 0.38f, 1.0f};
        // A soft glow, then a four-pointed star (long thin bars, tapering in steps), and a bright core.
        m_canvas->Shadow(p - glm::vec2(size * 0.35f), p + glm::vec2(size * 0.35f), {1.0f, 0.78f, 0.3f, 0.45f * twinkle * fade}, size * 0.35f, size * 0.9f);
        for (int step = 0; step < 3; ++step) {
            const float len = size * (1.0f - 0.3f * static_cast<float>(step));
            const float thick = std::max(1.0f, size * (0.07f + 0.05f * static_cast<float>(step)));
            const glm::vec4 col = WithAlpha(glm::mix(gold, glm::vec4(1.0f, 0.98f, 0.9f, 1.0f), 0.4f * static_cast<float>(step)), twinkle * fade);
            m_canvas->Rect(p - glm::vec2(thick, len), p + glm::vec2(thick, len), col, thick);
            m_canvas->Rect(p - glm::vec2(len * 0.8f, thick), p + glm::vec2(len * 0.8f, thick), col, thick);
        }
        // A smaller second sparkle beside it, out of step with the first.
        const float s2 = size * 0.4f * (0.5f + 0.5f * std::sin(t * 1.3f + 2.0f));
        const glm::vec2 q = p + glm::vec2(size * 0.75f, -size * 0.55f);
        m_canvas->Rect(q - glm::vec2(1.0f, s2), q + glm::vec2(1.0f, s2), WithAlpha(gold, fade * 0.9f), 1.0f);
        m_canvas->Rect(q - glm::vec2(s2, 1.0f), q + glm::vec2(s2, 1.0f), WithAlpha(gold, fade * 0.9f), 1.0f);
    }
    for (const auto& [id, v] : m_creatureViews) {
        if (v.plate <= 0.01f) continue;
        const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
        if (!def) continue;
        const glm::vec3 head = CreatureFeet(v) + glm::vec3(0.0f, CreatureHeight(v) + 0.45f, 0.0f);
        const float distance = glm::distance(m_player.position, head);
        if (distance > 40.0f) continue;
        const glm::vec4 clip = m_lastViewProj * glm::vec4(head, 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float a = v.plate * (1.0f - glm::smoothstep(32.0f, 40.0f, distance));

        // [ 3 ][■■■■■■■■■■      14 / 18 ]
        const float barW = 116.0f, barH = 17.0f, pill = barH + 5.0f, gap = 4.0f;
        const float left = p.x - (pill + gap + barW) * 0.5f;
        const glm::vec2 pillMin(left, p.y - pill * 0.5f), pillMax(left + pill, p.y + pill * 0.5f);
        const glm::vec2 barMin(pillMax.x + gap, p.y - barH * 0.5f), barMax(barMin.x + barW, p.y + barH * 0.5f);
        m_canvas->Shadow(pillMin, barMax + glm::vec2(0.0f, (pill - barH) * 0.5f), {0.0f, 0.0f, 0.0f, 0.4f * a}, 4.0f, 6.0f);

        // The level, in a badge: red if it's well above yours, gold if about even, grey if far below.
        const int gapLevels = def->level - m_character.experience.Level();
        const glm::vec4 levelColor = gapLevels >= 3 ? glm::vec4(0.95f, 0.38f, 0.3f, 1.0f) : gapLevels <= -3 ? glm::vec4(0.65f, 0.65f, 0.62f, 1.0f) : kAccent;
        m_canvas->Rect(pillMin, pillMax, WithAlpha(kPanel, 0.92f * a), 4.0f, 1.0f, WithAlpha(levelColor, 0.8f * a));
        const std::string level = std::to_string(def->level);
        const float lw = m_plateFont->Measure(level);
        m_canvas->Text(*m_plateFont, {(pillMin.x + pillMax.x - lw) * 0.5f, p.y - m_plateFont->LineHeight() * 0.5f}, level, WithAlpha(levelColor, a));

        // The bar: what's left in red over a dark track, with the numbers on it.
        const float fill = std::clamp(static_cast<float>(v.health) / static_cast<float>(std::max(1, def->health)), 0.0f, 1.0f);
        m_canvas->Rect(barMin, barMax, {0.06f, 0.05f, 0.05f, 0.85f * a}, 3.0f, 1.0f, {0.0f, 0.0f, 0.0f, 0.9f * a});
        if (fill > 0.0f) m_canvas->Rect(barMin + glm::vec2(1.0f), {barMin.x + 1.0f + (barW - 2.0f) * fill, barMax.y - 1.0f}, {0.78f, 0.2f, 0.16f, a}, 2.5f);
        const std::string hp = std::format("{} / {}", std::max(0, v.health), def->health);
        const float hw = m_plateFont->Measure(hp);
        m_canvas->TextHalo(*m_plateFont, {(barMin.x + barMax.x - hw) * 0.5f, p.y - m_plateFont->LineHeight() * 0.5f}, hp, {1.0f, 0.97f, 0.92f, a},
            {0.0f, 0.0f, 0.0f, 0.7f * a}, 1.2f);
    }
    m_canvas->End();
}

void MiravelleClient::DrawFloaters(int screenWidth, int screenHeight)
{
    if (m_floaters.empty() || !m_floaterFont) return;
    m_canvas->Begin(screenWidth, screenHeight);
    for (const Floater& f : m_floaters) {
        const float age = (m_time - f.time) / kFloaterSeconds;
        const glm::vec4 clip = m_lastViewProj * glm::vec4(f.at + glm::vec3(0.0f, 0.9f * age, 0.0f), 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float alpha = std::min(1.0f, (1.0f - age) * 3.0f);
        glm::vec4 color = f.color;
        color.a *= alpha;
        // Pops in a little larger, then settles.
        const float w = m_floaterFont->Measure(f.text);
        m_canvas->TextHalo(*m_floaterFont, {p.x - w * 0.5f, p.y - m_floaterFont->LineHeight()}, f.text, color, {0.0f, 0.0f, 0.0f, 0.85f * alpha}, 2.4f);
    }
    m_canvas->End();
}

void MiravelleClient::DrawUnitFrames(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_bannerFont || !m_hudFont) return;
    RenderFramePortraits();
    m_canvas->Begin(screenWidth, screenHeight);

    const ui::Hud hud{*m_canvas, *m_hudFont, *m_bannerFont, m_plateFont.get()};

    const float gap = 16.0f;
    const float top = 18.0f;
    const float cx = static_cast<float>(screenWidth) * 0.5f;
    const bool targeted = m_selectedNpc >= 0 || m_selectedPlayer != 0 || m_selected != 0;
    hud.Frame({cx - (targeted ? 282.0f + gap * 0.5f : 141.0f), top}, m_playerFramePortrait.Texture(), m_characterName.empty() ? "Traveller" : m_characterName,
        m_character.experience.Level(), m_health, m_maxHealth, false, false, m_mana, m_maxMana);
    // Under it: a shield of light with what it'll still take, and a song that's lifting you.
    glm::vec2 at(cx - (targeted ? 282.0f + gap * 0.5f : 141.0f) + 38.0f, top + 90.0f);
    const auto boon = [&](const char* icon, const std::string& text) {
        const float wide = 30.0f + m_hudFont->Measure(text) + 12.0f;
        m_canvas->Rect(at, at + glm::vec2(wide, 26.0f), WithAlpha(kPanel, 0.9f), 5.0f, 1.0f, WithAlpha(kGold, 0.6f));
        DrawSpellIcon(*m_canvas, icon, at + glm::vec2(15.0f, 13.0f), 20.0f);
        m_canvas->Text(*m_hudFont, at + glm::vec2(30.0f, 13.0f - m_hudFont->LineHeight() * 0.5f), text, kText);
        at.x += wide + 6.0f;
    };
    if (m_ward > 0 && m_wardLeft > 0.0f) boon("dawns_aegis", std::format("{}  \xC2\xB7  {}s", m_ward, static_cast<int>(std::ceil(m_wardLeft))));
    if (m_rallyLeft > 0.0f) boon("song_of_courage", std::format("{}s", static_cast<int>(std::ceil(m_rallyLeft))));
    if (const auto it = m_creatureViews.find(m_selected); it != m_creatureViews.end()) {
        const CreatureView& v = it->second;
        const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
        hud.Frame({cx + gap * 0.5f, top}, m_targetPortrait.Texture(), def ? def->name : v.kind, def ? def->level : 1, v.health, def ? def->health : v.health,
            (v.flags & net::kCreatureDead) != 0, (v.flags & net::kCreatureFighting) != 0);
    } else if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size())) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_selectedNpc)];
        const int health = NpcMaxHealth(n.level);
        hud.Frame({cx + gap * 0.5f, top}, m_targetPortrait.Texture(), n.name, n.level, health, health, false, false);
    } else if (const auto p = m_remoteCharacters.find(m_selectedPlayer); m_selectedPlayer != 0 && p != m_remoteCharacters.end()) {
        hud.Frame({cx + gap * 0.5f, top}, 0, p->second.name, 0, 0, 0, false, false); // another player: their name (we don't know their health)
    }
    m_canvas->End();
}

int MiravelleClient::ActionSlotAt(glm::vec2 pixel) const
{
    if (m_actionSlotSize <= 0.0f || game::KnownSpells(m_character).empty()) return -1;
    for (int i = 0; i < kActionSlots; ++i) {
        const glm::vec2 min = m_actionBarMin + glm::vec2(static_cast<float>(i) * (m_actionSlotSize + m_actionSlotGap), 0.0f);
        if (ui::Inside(pixel, min, min + glm::vec2(m_actionSlotSize))) return i;
    }
    return -1;
}

void MiravelleClient::DrawActionBar(int screenWidth, int screenHeight)
{
    using namespace ui;
    const std::vector<game::Spell> spells = game::KnownSpells(m_character);
    if (spells.empty() || !m_hudFont || !m_plateFont || !m_bannerFont) {
        m_actionSlotSize = 0.0f;
        return;
    }
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    m_actionSlotSize = 52.0f;
    m_actionSlotGap = 6.0f;
    const float total = kActionSlots * m_actionSlotSize + (kActionSlots - 1) * m_actionSlotGap;
    m_actionBarMin = {std::round((w - total) * 0.5f), h - 72.0f - m_actionSlotSize};
    const glm::vec2 mouse = CursorPixels();

    m_canvas->Begin(screenWidth, screenHeight);
    Panel(*m_canvas, m_actionBarMin - glm::vec2(10.0f), m_actionBarMin + glm::vec2(total, m_actionSlotSize) + glm::vec2(10.0f), 1.0f, 6.0f);
    int hovered = -1;
    for (int i = 0; i < kActionSlots; ++i) {
        const glm::vec2 min = m_actionBarMin + glm::vec2(static_cast<float>(i) * (m_actionSlotSize + m_actionSlotGap), 0.0f);
        const glm::vec2 max = min + glm::vec2(m_actionSlotSize);
        const bool hover = Inside(mouse, min, max);
        const bool has = i < static_cast<int>(spells.size());
        m_canvas->Rect(min, max, {0.04f, 0.03f, 0.025f, 0.95f}, 4.0f, 1.5f, hover && has ? kAccentHover : WithAlpha(kGold, has ? 0.75f : 0.3f));
        if (has) {
            if (hover) hovered = i;
            const game::Spell spell = spells[static_cast<std::size_t>(i)];
            const game::SpellDef& def = game::GetSpell(spell);
            DrawSpellIcon(*m_canvas, def.key, (min + max) * 0.5f, m_actionSlotSize * 0.82f);
            // Not enough mana: washed blue. Cooling down: dark from the top, shrinking as it comes ready.
            if (m_mana < def.mana) m_canvas->Rect(min + 2.0f, max - 2.0f, {0.05f, 0.1f, 0.35f, 0.55f}, 3.0f);
            const auto k = static_cast<std::size_t>(spell);
            const float own = k < m_spellCooldowns.size() ? m_spellCooldowns[k] : 0.0f;
            const bool ownLonger = own > m_globalCooldown;
            const float left = std::max(own, m_globalCooldown);
            const float full = ownLonger ? def.cooldown : game::kGlobalCooldown;
            if (left > 0.0f && full > 0.0f) {
                const float f = std::clamp(left / full, 0.0f, 1.0f);
                m_canvas->Rect(min + 2.0f, {max.x - 2.0f, min.y + 2.0f + (m_actionSlotSize - 4.0f) * f}, {0.0f, 0.0f, 0.0f, 0.62f}, 3.0f);
                if (left > 1.5f) TextCentred(*m_canvas, *m_bannerFont, (min + max) * 0.5f, std::format("{}", static_cast<int>(std::ceil(left))), kText);
            }
        }
        // The key that casts it.
        m_canvas->TextHalo(*m_plateFont, min + glm::vec2(5.0f, 3.0f), std::to_string(i + 1), has ? kText : kTextFaint, {0.0f, 0.0f, 0.0f, 0.8f}, 1.0f);
    }
    // What the spell under the mouse does.
    if (hovered >= 0) {
        const game::SpellDef& def = game::GetSpell(spells[static_cast<std::size_t>(hovered)]);
        const std::string cost = def.cooldown > 0.0f ? std::format("{} mana  \xC2\xB7  {} sec cooldown", def.mana, static_cast<int>(def.cooldown))
                                                     : std::format("{} mana", def.mana);
        const std::string range = def.range > 0.0f ? std::format("  \xC2\xB7  {} m range", static_cast<int>(def.range)) : std::string();
        const auto lines = WrapText(*m_hudFont, game::SpellText(m_character, def), 420.0f);
        const std::string grows = std::string("Stronger with ") + game::StatName(def.stat);
        float tw = std::max({m_bannerFont->Measure(def.name), m_hudFont->Measure(cost + range), m_hudFont->Measure(grows)});
        for (const std::string& l : lines) tw = std::max(tw, m_hudFont->Measure(l));
        const glm::vec2 slot = m_actionBarMin + glm::vec2(static_cast<float>(hovered) * (m_actionSlotSize + m_actionSlotGap), 0.0f);
        const float th = m_bannerFont->LineHeight() + m_hudFont->LineHeight() * static_cast<float>(lines.size() + 2) + 34.0f;
        const glm::vec2 tMin(std::clamp(slot.x + m_actionSlotSize * 0.5f - tw * 0.5f - 14.0f, 10.0f, w - tw - 38.0f), slot.y - 24.0f - th);
        const glm::vec2 tMax = tMin + glm::vec2(tw + 28.0f, th);
        Panel(*m_canvas, tMin, tMax, 1.0f, 6.0f);
        float y = tMin.y + 12.0f;
        m_canvas->Text(*m_bannerFont, {tMin.x + 14.0f, y}, def.name, kAccent);
        y += m_bannerFont->LineHeight() + 4.0f;
        m_canvas->Text(*m_hudFont, {tMin.x + 14.0f, y}, cost + range, kInfo);
        y += m_hudFont->LineHeight() + 4.0f;
        for (const std::string& l : lines) {
            m_canvas->Text(*m_hudFont, {tMin.x + 14.0f, y}, l, kTextDim);
            y += m_hudFont->LineHeight();
        }
        m_canvas->Text(*m_hudFont, {tMin.x + 14.0f, y + 4.0f}, grows, kSuccess);
    }
    m_canvas->End();
}

} // namespace mv
