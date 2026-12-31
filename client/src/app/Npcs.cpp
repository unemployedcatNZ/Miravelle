#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/Log.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

// NPCs: their daily lives, walking up to them, and talking.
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
        if (!game::NpcPresent(m_character, m_npcs[static_cast<std::size_t>(i)].id)) continue;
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
    MV_INFO("Talking to {}", n.name);
}

void MiravelleClient::UpdateNpcs(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Arrived next to the NPC we were walking to.
    if (m_talkTarget >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_talkTarget)];
        const float apart = glm::distance(here, glm::vec2(n.position.x, n.position.z));
        if (apart <= Npc::kTalkDistance) {
            StartConversation(m_talkTarget);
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
        if (!m_dialogue->IsOpen() || glm::distance(here, glm::vec2(n.position.x, n.position.z)) > 5.0f) {
            const bool finished = !m_dialogue->IsOpen() && m_dialogue->Finished();
            m_dialogue->Close();
            m_talkingTo = -1;
            if (finished) {
                FinishConversation(n);
            }
        }
    }

    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        Npc& n = m_npcs[static_cast<std::size_t>(i)];
        const bool attending = i == m_talkingTo || i == m_talkTarget; // stop for whoever wants a word
        float target = n.restingYaw;
        float wantSpeed = 0.0f;
        if (!n.dead) LiveNpc(n, attending, deltaSeconds, target, wantSpeed);
        // Face whoever they're talking to, otherwise wherever their day takes them.
        if (i == m_talkingTo) {
            const glm::vec2 toPlayer = here - glm::vec2(n.position.x, n.position.z);
            target = std::atan2(toPlayer.x, toPlayer.y);
        }
        n.speed += (wantSpeed - n.speed) * std::min(1.0f, deltaSeconds * 4.0f);
        n.yaw += AngleDelta(n.yaw, target) * std::min(1.0f, deltaSeconds * (n.speed > 0.2f ? 4.0f : 2.5f));
        // Whoever's page it is moves their mouth: the one we're talking to, or someone else there who speaks up.
        const std::string speaker = m_dialogue->IsOpen() && m_talkingTo >= 0 ? m_dialogue->CurrentTag() : std::string();
        const bool speaking = m_dialogue->Speaking() && (speaker.empty() ? i == m_talkingTo : speaker == n.id);
        n.model->SetTalking(speaking || (!attending && n.gesture > 0.0f));
        // Fallen, or (if the story is undone) back at what they were doing.
        if (const bool dead = game::NpcDead(m_character, n.id); dead != n.dead) {
            n.dead = dead;
            n.model->SetCooking(!dead && n.id == "rona");
            n.model->SetFishing(!dead && n.id == "tobin");
            n.yaw = n.restingYaw;
            if (dead && m_selectedNpc == i) m_selectedNpc = -1;
        }
        n.model->Animate(n.speed, true, deltaSeconds);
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

void MiravelleClient::LiveNpc(Npc& n, bool attending, float dt, float& yaw, float& speed)
{
    auto roll = [&n] { // 0..1, the NPC's own dice
        n.seed = n.seed * 1664525u + 1013904223u;
        return static_cast<float>(n.seed >> 8) / 16777216.0f;
    };
    n.gesture = std::max(0.0f, n.gesture - dt);
    yaw = n.lookYaw;
    if (attending) {
        n.walking = false;
        n.wait = std::max(n.wait, 3.0f);
        return;
    }
    const CollisionWorld& world = *m_scene->collision;
    if (n.walking) {
        glm::vec2 to(n.heading.x - n.position.x, n.heading.z - n.position.z);
        const float left = glm::length(to);
        if (left < 0.15f) {
            n.walking = false;
            n.wait = 3.0f + roll() * 7.0f;
            n.lookYaw = n.yaw;
        } else {
            constexpr float kStroll = 1.1f;
            speed = kStroll * std::min(1.0f, left / 0.6f + 0.3f);
            to /= left;
            yaw = std::atan2(to.x, to.y);
            // Step along their facing (so they turn before walking off), and never through a wall or the player.
            const glm::vec2 forward(std::sin(n.yaw), std::cos(n.yaw));
            glm::vec2 next = glm::vec2(n.position.x, n.position.z) + forward * n.speed * dt * std::max(0.0f, glm::dot(forward, to));
            next = world.ResolveCircle(next, Npc::kRadius, n.position.y, Npc::kHeight, 0.4f);
            const glm::vec2 player(m_player.position.x, m_player.position.z);
            if (glm::distance(next, player) < Npc::kRadius * 2.0f) next = glm::vec2(n.position.x, n.position.z);
            if (glm::distance(next, glm::vec2(n.home.x, n.home.z)) > Npc::kWanderRadius + 0.5f) next = glm::vec2(n.position.x, n.position.z);
            n.position = glm::vec3(next.x, world.GroundHeight(next.x, next.y, n.position.y + 0.4f, 0.4f), next.y);
            if ((n.wait -= dt) < -12.0f) n.walking = false; // stuck: give up on it
        }
        return;
    }
    if ((n.wait -= dt) > 0.0f) return;
    // Something new to do.
    const float choice = roll();
    if (n.wanders && choice < 0.55f) {
        // Somewhere nearby they can walk to in a straight line.
        for (int attempt = 0; attempt < 6; ++attempt) {
            const float a = roll() * glm::two_pi<float>(), r = (0.3f + 0.7f * std::sqrt(roll())) * Npc::kWanderRadius;
            const glm::vec2 goal = glm::vec2(n.home.x, n.home.z) + glm::vec2(std::sin(a), std::cos(a)) * r;
            const glm::vec2 from(n.position.x, n.position.z);
            bool clear = true;
            for (int s = 1; s <= 6 && clear; ++s) {
                const glm::vec2 p = glm::mix(from, goal, static_cast<float>(s) / 6.0f);
                const float ground = world.GroundHeight(p.x, p.y, n.position.y + 0.4f, 0.4f);
                clear = std::abs(ground - n.home.y) < 0.6f && glm::distance(world.ResolveCircle(p, Npc::kRadius, ground, Npc::kHeight, 0.4f), p) < 0.02f;
            }
            if (clear) {
                n.heading = glm::vec3(goal.x, n.home.y, goal.y);
                n.walking = true;
                n.wait = 0.0f;
                return;
            }
        }
    }
    if (choice < 0.75f) { // glance about
        n.lookYaw = n.restingYaw + (roll() - 0.5f) * (n.wanders ? glm::two_pi<float>() : 1.4f);
        n.wait = 2.0f + roll() * 5.0f;
    } else if (choice < 0.9f && n.wanders) { // a word with the neighbours
        n.gesture = 2.0f + roll() * 3.0f;
        n.wait = n.gesture + 1.0f;
    } else { // back to how they usually stand
        n.lookYaw = n.restingYaw;
        n.wait = 3.0f + roll() * 6.0f;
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
