#include "app/MiravelleClient.h"

#include "miravelle/shared/world/WorldClock.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

// Things people say as you pass: a greeting, a remark about their day, a few words between two of them. They show in
// a bubble over their heads and nowhere else, and only we hear them.
namespace mv {

namespace {

constexpr float kEarshot = 13.0f;           // near enough to overhear
constexpr float kGreetsWithin = 4.0f;
constexpr float kGreetAgain = 240.0f;       // seconds before someone greets us again
constexpr float kRemarkAgain = 75.0f;       // or has something else to say for themselves
constexpr float kQuietBetween = 7.0f;       // between one thing said and the next, so it's never a babble
constexpr float kSameTalkAgain = 420.0f;

template <std::size_t N>
std::string Pick(const std::array<const char*, N>& lines, unsigned roll) { return lines[roll % N]; }

} // namespace

void MiravelleClient::NpcSay(Npc& npc, const std::string& text)
{
    m_npcSpeech[npc.id] = {text, m_time};
    npc.spokeAt = m_lastRemark = m_time;
    npc.talkUntil = m_time + std::min(4.5f, 0.8f + 0.05f * static_cast<float>(text.size()));
}

std::string MiravelleClient::GreetingFrom(const Npc& npc, unsigned roll) const
{
    const auto& forecast = PlayingOffline() ? m_offlineWeather.Current() : m_net.Forecast();
    const float hour = TimeOfDay() * 24.0f;
    if (npc.scale < 0.9f) return Pick(std::array{"Hello!", "Are you a hero? A REAL one?", "Hi! Bye!"}, roll);
    if (forecast.target.rain > 0.4f && roll % 3 != 0) return Pick(std::array{"Wet one today.", "Mind the puddles.", "You'll catch your death in this."}, roll / 3);
    if (npc.post == game::Doing::Guard) return Pick(std::array{"Citizen.", "Keep out of trouble.", "Safe travels.", "All's well."}, roll);
    if (hour < 5.0f || hour >= 21.5f) return Pick(std::array{"You're out late.", "Mind how you go in the dark.", "Can't sleep either?"}, roll);
    if (hour < 7.5f) return Pick(std::array{"Good morning.", "Up early, I see.", "Morning! Sleep well?"}, roll);
    if (hour < 12.0f) return Pick(std::array{"Good morning.", "Morning!", "Out and about, I see."}, roll);
    if (hour < 17.5f) return Pick(std::array{"Good day to you.", "Afternoon.", "Hello there."}, roll);
    return Pick(std::array{"Good evening.", "Evening!", "Long day, was it?"}, roll);
}

void MiravelleClient::UpdateChatter()
{
    if (m_inAccountScreens) return;
    const auto find = [&](const std::string& id) -> Npc* {
        const auto it = std::find_if(m_npcs.begin(), m_npcs.end(), [&](const Npc& n) { return n.id == id; });
        return it == m_npcs.end() ? nullptr : &*it;
    };
    const auto free = [&](const Npc& n) {
        const auto index = static_cast<int>(&n - m_npcs.data());
        return !n.dead && NpcShown(n) && index != m_talkingTo && index != m_talkTarget;
    };
    const auto together = [&](const Npc& a, const Npc& b) {
        return free(a) && free(b) && !a.walking && !b.walking && glm::distance(a.position, b.position) < 4.0f &&
               glm::distance(a.position, m_player.position) < kEarshot;
    };

    // Two people part way through a few words. It breaks off if one of them has to go.
    if (m_overheard) {
        Npc *first = find(m_overheard->chat.first), *second = find(m_overheard->chat.second);
        if (!first || !second || !together(*first, *second) || m_overheard->line >= m_overheard->chat.lines.size()) {
            m_overheard.reset();
        } else if (m_time >= m_overheard->next) {
            const std::string& line = m_overheard->chat.lines[m_overheard->line];
            NpcSay(m_overheard->line % 2 == 0 ? *first : *second, line);
            ++m_overheard->line;
            m_overheard->next = m_time + 2.2f + 0.045f * static_cast<float>(line.size());
        }
        return;
    }
    if (m_time < m_chatterAt || m_dialogue->IsOpen()) return;
    m_chatterAt = m_time + 0.5f;

    // Someone we walk right up to says hello.
    for (Npc& n : m_npcs) {
        if (glm::distance(n.position, m_player.position) > kGreetsWithin || !free(n) || m_time - n.greetedAt < kGreetAgain) continue;
        if (m_time - m_lastRemark < 2.0f || !m_lives.At(n.id, WorldClock())) continue;
        n.greetedAt = m_time;
        NpcSay(n, GreetingFrom(n, static_cast<unsigned>(m_chatterRandom())));
        return;
    }
    if (m_time - m_lastRemark < kQuietBetween) return;

    // Two who are together and have something to say to each other.
    std::vector<const game::Exchange*> ready;
    std::vector<std::pair<Npc*, const game::Routine*>> thinking;
    for (const game::Settlement& s : *game::GetContent().settlements) {
        for (const game::Exchange& chat : s.chats) {
            if (const auto it = m_overheardAt.find(chat.lines.front()); it != m_overheardAt.end() && m_time - it->second < kSameTalkAgain) continue;
            const Npc *a = find(chat.first), *b = find(chat.second);
            if (a && b && together(*a, *b)) ready.push_back(&chat);
        }
        for (const game::Routine& r : s.people) {
            if (r.says.empty()) continue;
            Npc* n = find(r.npc);
            if (n && free(*n) && m_time - n->spokeAt > kRemarkAgain && glm::distance(n->position, m_player.position) < kEarshot) thinking.push_back({n, &r});
        }
    }
    if (!ready.empty()) {
        const game::Exchange& chat = *ready[m_chatterRandom() % ready.size()];
        m_overheardAt[chat.lines.front()] = m_time;
        m_overheard = Overheard{chat, 0, m_time};
        return;
    }
    // Or a remark from someone near, now and then.
    if (thinking.empty() || m_chatterRandom() % 8 != 0) return;
    auto& [npc, routine] = thinking[m_chatterRandom() % thinking.size()];
    NpcSay(*npc, routine->says[m_chatterRandom() % routine->says.size()]);
}

} // namespace mv
