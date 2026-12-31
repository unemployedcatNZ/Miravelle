#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

// Telling the player things: banners, quest counts and the message feed.
namespace mv {

void MiravelleClient::ShowBanner(std::string heading, std::string title, std::string detail)
{
    if (m_banners.empty()) {
        m_bannerTime = 0.0f;
    }
    m_banners.push_back({std::move(heading), std::move(title), std::move(detail)});
}

namespace {

constexpr float kMessageSeconds = 8.0f;
constexpr std::size_t kMaxMessages = 6;

} // namespace

void MiravelleClient::ShowQuestCount(const std::string& item)
{
    const ItemDef* def = FindItem(item);
    for (const game::QuestDef& q : game::GetContent().quests) {
        if (m_character.quests.Stage(q.id) != QuestStage::Active) continue;
        for (const game::ObjectiveDef& o : q.objectives) {
            if (o.type != game::ObjectiveDef::Type::HaveItem || o.item != item) continue;
            ShowQuestProgress(std::format("Collected {}/{} {}", std::min(m_character.bag.Count(item), o.count), o.count, def ? def->name : item));
            return;
        }
    }
}

// --- Messages -----------------------------------------------------------------------------------

void MiravelleClient::ShowMessage(std::string text, glm::vec4 color)
{
    MV_INFO("Message: {}", text);
    m_messages.push_back({std::move(text), color, m_time});
    while (m_messages.size() > kMaxMessages) {
        m_messages.pop_front();
    }
}

void MiravelleClient::ShowQuestProgress(std::string text)
{
    ShowMessage(text, kRewardColor);
    m_progressText = std::move(text);
    m_progressTime = 0.0f;
}

void MiravelleClient::DrawMessages(int screenWidth, int screenHeight)
{
    while (!m_messages.empty() && m_time - m_messages.front().time > kMessageSeconds) {
        m_messages.pop_front();
    }
    if (m_messages.empty() || !m_hudFont) {
        return;
    }
    // Newest at the bottom, just above the XP bar; each fades in its last second.
    m_canvas->Begin(screenWidth, screenHeight);
    float y = static_cast<float>(screenHeight) - 74.0f - m_hudFont->LineHeight();
    for (auto it = m_messages.rbegin(); it != m_messages.rend(); ++it) {
        const float age = m_time - it->time;
        const float a = std::min({1.0f, age / 0.2f, (kMessageSeconds - age) / 1.0f});
        glm::vec4 color = it->color;
        color.a *= a;
        m_canvas->TextHalo(*m_hudFont, {24.0f, y}, it->text, color, {0.0f, 0.0f, 0.0f, 0.7f * a}, 1.6f);
        y -= m_hudFont->LineHeight() + 4.0f;
    }
    m_canvas->End();
}

} // namespace mv
