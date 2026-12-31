#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"
#include "ui/Theme.h"

#include "miravelle/shared/game/Chat.h"

#include <algorithm>
#include <string>
#include <utility>

// The chat box, and speech bubbles over people's heads.
namespace mv {

bool MiravelleClient::CanOpenChat() const
{
    return game::CanChat(m_character) || m_characterRole == game::Role::Admin;
}

void MiravelleClient::UpdateChat()
{
    if (!CanOpenChat()) {
        if (m_chat->IsTyping()) m_chat->Close();
        return;
    }
    if (!m_chatIntroduced) {
        m_chatIntroduced = true;
        m_chat->AddLine("", game::OnMainland(m_character) ? "Press Enter to chat." : "Press Enter to chat. Everyone on the island hears what you say.",
            ChatBox::Kind::System, m_time);
    }
    if (!m_options.say.empty() && m_net.CanPlay() && m_time > 3.0f) {
        m_chat->Submit(std::exchange(m_options.say, {})); // as if typed, commands and all
    }
    std::optional<std::string> sent = m_chat->TakeSent();
    if (!sent) return;
    if (!PlayingOffline()) {
        m_net.Say(*sent); // the server sends it back to everyone, us included
        return;
    }
    // Offline there's nobody to hear it, but it still counts.
    const std::string text = game::CleanChat(*sent);
    if (text.empty()) return;
    if (text == "/weather" || text.starts_with("/weather ")) {
        m_chat->AddLine("", "Use --weather when starting offline. Admin commands require multiplayer.", ChatBox::Kind::System, m_time);
        return;
    }
    if (text.starts_with("/")) {
        m_chat->AddLine("", "Staff commands require multiplayer.", ChatBox::Kind::System, m_time);
        return;
    }
    Hear(m_characterName.empty() ? "Traveller" : m_characterName, text);
    game::CreditChat(m_character);
}

void MiravelleClient::Hear(const std::string& from, const std::string& text)
{
    m_chat->AddLine(from, text, ChatBox::Kind::Say, m_time);
    m_speech[from] = {text, m_time};
}

void MiravelleClient::DrawSpeechBubbles(int screenWidth, int screenHeight)
{
    if (!m_hudFont || (m_speech.empty() && m_creatureSpeech.empty() && m_npcSpeech.empty())) return;
    // A bubble stays up long enough to read: a few seconds, longer for more words.
    auto seconds = [](const std::string& text) { return std::min(12.0f, 4.0f + static_cast<float>(text.size()) * 0.06f); };
    std::erase_if(m_speech, [&](const auto& entry) { return m_time - entry.second.time > seconds(entry.second.text); });
    std::erase_if(m_creatureSpeech, [&](const auto& entry) { return m_time - entry.second.time > seconds(entry.second.text) || !m_creatureViews.contains(entry.first); });

    std::erase_if(m_npcSpeech, [&](const auto& entry) { return m_time - entry.second.time > seconds(entry.second.text); });

    // Who's where: us, and everyone we can see.
    std::vector<std::pair<const SpeechBubble*, glm::vec3>> shown;
    const std::string me = m_characterName.empty() ? "Traveller" : m_characterName;
    const glm::vec3 overHead(0.0f, Npc::kHeight + 0.35f, 0.0f);
    if (const auto it = m_speech.find(me); it != m_speech.end()) shown.push_back({&it->second, PlayerDrawPosition() + overHead});
    for (const auto& [id, character] : m_remoteCharacters) {
        if (const auto it = m_speech.find(character.name); it != m_speech.end() && character.name != me &&
            glm::distance(character.shown.position, m_player.position) <= kRemoteLabelDistance) {
            shown.push_back({&it->second, character.shown.position + overHead});
        }
    }
    for (const auto& [id, bubble] : m_creatureSpeech) {
        const CreatureView& v = m_creatureViews.at(id);
        // Over where it fell (its head is on the ground by now, so a little above its standing height's middle).
        shown.push_back({&bubble, CreatureFeet(v) + glm::vec3(0.0f, 0.6f * CreatureHeight(v) + 0.35f, 0.0f)});
    }
    for (const Npc& npc : m_npcs) {
        const auto it = m_npcSpeech.find(npc.id);
        if (it == m_npcSpeech.end() || !NpcShown(npc) || glm::distance(npc.position, m_player.position) > 22.0f) continue;
        shown.push_back({&it->second, npc.position + glm::vec3(0.0f, npc.Height() + 0.15f, 0.0f)});
    }
    if (shown.empty()) return;

    m_canvas->Begin(screenWidth, screenHeight);
    const Font& font = *m_hudFont;
    const float line = font.LineHeight() + 2.0f;
    const glm::vec4 fill{0.97f, 0.95f, 0.9f, 1.0f}, ink{0.12f, 0.1f, 0.08f, 1.0f};
    for (const auto& [bubble, feet] : shown) {
        const glm::vec4 clip = m_lastViewProj * glm::vec4(feet, 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 head((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float age = m_time - bubble->time, life = seconds(bubble->text);
        const float alpha = std::clamp(std::min(age / 0.15f, (life - age) / 0.5f), 0.0f, 1.0f);

        const std::vector<std::string> rows = ChatBox::WrapText(font, bubble->text, 240.0f);
        float width = 0.0f;
        for (const std::string& r : rows) width = std::max(width, font.Measure(r));
        const glm::vec2 pad(12.0f, 8.0f);
        const float height = static_cast<float>(rows.size()) * line - 2.0f;
        // Sits above their name, its tail pointing down at them.
        const glm::vec2 max(head.x + width * 0.5f + pad.x, head.y - font.LineHeight() - 14.0f);
        const glm::vec2 min(head.x - width * 0.5f - pad.x, max.y - height - pad.y * 2.0f);
        m_canvas->Shadow(min, max, ui::WithAlpha(ui::kShadow, 0.8f * alpha), 10.0f, 10.0f);
        m_canvas->Rect(min, max, ui::WithAlpha(fill, 0.95f * alpha), 10.0f, 1.0f, ui::WithAlpha(glm::vec4(0.0f, 0.0f, 0.0f, 0.25f), alpha));
        for (int k = 0; k < 4; ++k) { // the tail: a few narrowing steps
            const float hw = 6.0f - static_cast<float>(k) * 1.5f, ty = max.y + static_cast<float>(k) * 2.0f;
            m_canvas->Rect({head.x - hw, ty - 1.0f}, {head.x + hw, ty + 2.0f}, ui::WithAlpha(fill, 0.95f * alpha));
        }
        float y = min.y + pad.y;
        for (const std::string& r : rows) {
            m_canvas->Text(font, {head.x - font.Measure(r) * 0.5f, y}, r, ui::WithAlpha(ink, alpha));
            y += line;
        }
    }
    m_canvas->End();
}

} // namespace mv
