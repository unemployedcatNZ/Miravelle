#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/Log.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

// NPCs: walking up to them, and talking. (What they do with their day is in NpcLives.cpp.)
namespace mv {

int MiravelleClient::PickNpc(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // Something solid in front of them (a wall) blocks the click.
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    int best = -1;
    float bestDistance = blocked;
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        if (!NpcShown(m_npcs[static_cast<std::size_t>(i)])) continue;
        const float t = m_npcs[static_cast<std::size_t>(i)].RayHit(origin, direction);
        if (t > 0.0f && t < bestDistance) {
            best = i;
            bestDistance = t;
        }
    }
    return best;
}

void MiravelleClient::TalkTo(int npc)
{
    const Npc& n = m_npcs[static_cast<std::size_t>(npc)];
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 at(n.position.x, n.position.z);
    if (glm::distance(here, at) <= Npc::kTalkDistance) {
        StartConversation(npc);
        return;
    }
    // Walk up to them, stopping a pace away on our side.
    m_dialogue->Close();
    m_talkingTo = -1;
    m_talkTarget = npc;
    m_talkSpot = at;
    m_followedAt = m_time;
    const glm::vec2 spot = at + glm::normalize(here - at) * (n.Radius() + 0.85f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, n.position.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartConversation(int npc)
{
    Npc& n = m_npcs[static_cast<std::size_t>(npc)];
    m_talkTarget = -1;
    m_talkingTo = npc;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    // Turn to face each other.
    const glm::vec2 toNpc = glm::vec2(n.position.x, n.position.z) - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(toNpc) > 0.01f) {
        m_playerYaw = std::atan2(toNpc.x, toNpc.y);
    }
    // A teller, once you have an account: straight to the bank (unless there's a quest to see to with them first).
    if (game::IsTeller(n.id) && game::HasBank(m_character) && game::QuestMarkerFor(m_character, n.id).empty()) {
        m_talkingTo = -1;
        OpenBank(npc);
        return;
    }
    // Others may speak up in the conversation ("@id: words"): everyone's names, and the player's own.
    std::map<std::string, std::string> names{{"you", m_characterName.empty() ? std::string("Traveller") : m_characterName}};
    for (const Npc& other : m_npcs) names[other.id] = other.name;
    m_dialogue->SetNames(std::move(names));
    m_dialogue->Open(n.name, game::DialogueFor(m_character, n.id), game::QuestionsFor(m_character, n.id));
    // Taking up a class is for good, so it's asked.
    if (const auto offered = game::ClassOffered(m_character, n.id); offered != game::CharacterClass::None) {
        m_dialogue->Offer(std::string("Become a ") + game::ClassName(offered));
    }
    MV_INFO("Talking to {}", n.name);
}

void MiravelleClient::UpdateNpcs(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Arrived next to the NPC we were walking to.
    if (m_talkTarget >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_talkTarget)];
        const float apart = glm::distance(here, glm::vec2(n.position.x, n.position.z));
        if (!NpcShown(n)) {
            m_talkTarget = -1; // gone in for the night
        } else if (apart <= Npc::kTalkDistance) {
            StartConversation(m_talkTarget);
        } else if (n.walking && m_time - m_followedAt > 0.8f && glm::distance(glm::vec2(n.position.x, n.position.z), m_talkSpot) > 1.5f) {
            TalkTo(m_talkTarget); // they've moved on: after them
        } else if (!m_destination && apart <= Npc::kTalkDistance + 1.2f) {
            StartConversation(m_talkTarget); // as near as we can get: across a counter, say
        } else if (!m_destination) {
            m_talkTarget = -1; // couldn't get there
        }
    }

    // The bank closes when you walk away from the counter.
    if (m_bankWindow->IsOpen() && m_bankTeller >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_bankTeller)];
        if (glm::distance(here, glm::vec2(n.position.x, n.position.z)) > game::kTalkLeaveDistance) m_bankWindow->Close();
    }
    if (!m_bankWindow->IsOpen()) m_bankTeller = -1;

    // The conversation ends when it's finished or you walk away.
    if (m_talkingTo >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_talkingTo)];
        const bool keptTooLong = !PlayingOffline() && n.clock > 0.0 && WorldClock() - n.clock > game::kLongestTalkSeconds;
        if (!m_dialogue->IsOpen() || keptTooLong || glm::distance(here, glm::vec2(n.position.x, n.position.z)) > 5.0f) {
            const bool finished = !m_dialogue->IsOpen() && m_dialogue->Finished();
            m_dialogue->Close();
            m_talkingTo = -1;
            if (finished) {
                FinishConversation(n);
            }
        }
    }

    LiveNpcs(deltaSeconds);
    UpdateChatter();
    // --talk-to, now that the day has put them where they should be; then --ask.
    if (const auto asked = std::ranges::find(m_npcs, m_options.talkTo, &Npc::id); !m_options.talkTo.empty() && asked != m_npcs.end()) {
        m_options.talkTo.clear();
        TalkTo(static_cast<int>(asked - m_npcs.begin()));
    }
    if (!m_options.ask.empty() && m_dialogue->IsOpen()) {
        if (m_dialogue->Ask(m_options.ask)) m_dialogue->Advance(); // shown whole
        m_options.ask.clear();
    }
    m_dialogue->Update(deltaSeconds);
    // One conversation leading into the next: Kylia giving new orders as soon as you've reported, say.
    if (m_followUpNpc >= 0 && !m_dialogue->IsOpen()) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_followUpNpc)];
        // Online, the server's answer takes a moment: until it arrives they'd only repeat themselves.
        const bool somethingNew = game::DialogueFor(m_character, n.id) != m_followUpRead;
        if (somethingNew && game::QuestMarkerFor(m_character, n.id) == "!" && glm::distance(n.position, m_player.position) < Npc::kTalkDistance + 1.5f) {
            const int npc = m_followUpNpc;
            m_followUpNpc = -1;
            StartConversation(npc);
        } else if (m_time > m_followUpUntil) {
            m_followUpNpc = -1;
        }
    }
    constexpr float kBannerSeconds = 4.0f;
    m_progressTime += deltaSeconds;
    if (!m_banners.empty() && (m_bannerTime += deltaSeconds) > kBannerSeconds) {
        m_banners.pop_front();
        m_bannerTime = 0.0f;
    }
    // The XP bar fills smoothly rather than jumping.
    const float xpTarget = static_cast<float>(m_character.experience.Level()) + m_character.experience.Progress();
    m_xpBarShown += (xpTarget - m_xpBarShown) * std::min(1.0f, deltaSeconds * 4.0f);
    if (std::abs(xpTarget - m_xpBarShown) < 0.0005f) {
        m_xpBarShown = xpTarget;
    }
    if (m_questLogHintTime >= 0.0f) {
        m_questLogHintTime += deltaSeconds;
    }
}

void MiravelleClient::FinishConversation(const Npc& npc)
{
    // Online the result comes back from the server, so give it a moment before giving up on a follow-up.
    m_followUpNpc = static_cast<int>(&npc - m_npcs.data());
    m_followUpUntil = m_time + 2.0f;
    m_followUpRead = game::DialogueFor(m_character, npc.id);
    if (PlayingOffline()) {
        game::Events events;
        game::FinishConversation(m_character, npc.id, events);
        ApplyGameEvents(events);
    } else {
        m_net.FinishTalk(npc.id); // the server answers with what happened
    }
}

} // namespace mv
