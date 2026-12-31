#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/world/WorldClock.h"

#include <algorithm>
#include <cmath>
#include <string>

// The daily lives of the people of the world, as we see them. Where each of them should be comes from
// game::DailyLife, the same for everyone; this adds what's only between them and us: stopping for a word and hurrying
// on afterwards, stepping round people, a look in our direction, and the poses and tools for what they're doing.
namespace mv {

namespace {

constexpr float kStopsWithin = 12.0f;  // they notice us coming over for a word from here
constexpr float kMovesWithin = 90.0f;  // beyond this they're too small to see move
constexpr double kHurry = 1.5;         // how much faster they go to make up time

// Things nobody gets up from just because someone says hello.
bool StaysPut(game::Doing doing) { return doing == game::Doing::Sit || doing == game::Doing::Drink || doing == game::Doing::Kneel; }

glm::vec2 Flat(const glm::vec3& p) { return {p.x, p.z}; }

} // namespace

void MiravelleClient::LiveNpcs(float dt)
{
    const double clock = WorldClock();
    const glm::vec2 player = Flat(m_player.position);
    const std::string speaker = m_dialogue->IsOpen() && m_talkingTo >= 0 ? m_dialogue->CurrentTag() : std::string();
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        Npc& n = m_npcs[static_cast<std::size_t>(i)];
        // Fallen, or (if the story is undone) back at what they were doing.
        if (const bool dead = game::NpcDead(m_character, n.id); dead != n.dead) {
            n.dead = dead;
            n.position = n.home;
            n.yaw = n.restingYaw;
            n.indoors = n.walking = false;
            n.model->SetCooking(!dead && n.id == "rona");
            n.model->SetFishing(!dead && n.id == "tobin");
            n.model->SetDoing(game::Doing::Stand);
            n.model->SetHeld(nullptr, CharacterModel::Hold::RightHand);
            n.model->SetLantern(nullptr);
            if (dead && m_selectedNpc == i) m_selectedNpc = -1;
        }
        if (n.dead) {
            n.model->SetTalking(false);
            n.model->Animate(0.0f, true, dt);
            continue;
        }

        const float away = glm::distance(player, Flat(n.position));
        const bool attending = i == m_talkingTo || i == m_followUpNpc || (i == m_talkTarget && away < kStopsWithin);
        float yaw = n.restingYaw, speed = 0.0f;
        const glm::vec3 before = n.position;
        FollowRoutine(n, attending, clock, dt, yaw, speed);
        const bool near = glm::distance(player, Flat(n.position)) < kMovesWithin;
        if (near) GiveWay(n, dt);
        if (i == m_talkingTo && !StaysPut(n.doing)) {
            const glm::vec2 toPlayer = player - Flat(n.position);
            yaw = std::atan2(toPlayer.x, toPlayer.y);
        }
        n.speed += (speed - n.speed) * std::min(1.0f, dt * 6.0f);
        if (glm::distance(before, n.position) > 2.0f) n.yaw = yaw; // they were somewhere else altogether: just arrived
        n.yaw += AngleDelta(n.yaw, yaw) * std::min(1.0f, dt * (n.walking ? 6.0f : 4.0f));

        // Whoever's page it is moves their mouth: the one we're talking to, or someone else there who speaks up.
        const bool speaking = m_dialogue->Speaking() && (speaker.empty() ? i == m_talkingTo : speaker == n.id);
        n.model->SetTalking(speaking || (!m_dialogue->IsOpen() && m_time < n.talkUntil));
        if (!near) continue;

        // A glance at whoever is close by, if they're anywhere in front.
        float look = 0.0f;
        const glm::vec2 toPlayer = player - Flat(n.position);
        const bool busy = n.doing == game::Doing::Read || n.doing == game::Doing::Write || n.doing == game::Doing::Kneel || n.model->IsChopping();
        if (const float d = glm::length(toPlayer); d > 0.2f && (attending || (d < 4.5f && !busy))) {
            const float turn = AngleDelta(n.yaw, std::atan2(toPlayer.x, toPlayer.y));
            if (std::abs(turn) < 1.9f) look = std::clamp(turn, -1.0f, 1.0f);
        }
        n.model->SetLook(look);
        ActNpc(n, attending, dt);
        n.model->Animate(n.speed / n.scale, true, dt);
    }
}

// Where their day has them now. They keep a clock of their own: it stops while someone has their attention, and runs
// fast afterwards until they've caught up, so they're always somewhere along their own way.
void MiravelleClient::FollowRoutine(Npc& n, bool attending, double clock, float dt, float& yaw, float& speed)
{
    const double behind = clock - n.clock;
    if (n.clock == 0.0 || behind < -5.0 || behind > game::kTalkAllowanceSeconds) n.clock = clock;
    auto now = m_lives.At(n.id, n.clock);
    if (!now) { // someone who keeps to one spot
        n.clock = 0.0;
        n.position = n.home;
        n.walking = n.indoors = false;
        n.doing = n.post;
        return;
    }
    double pace = 1.0;
    if (attending) {
        pace = 0.0;
    } else if (behind <= static_cast<double>(dt) * kHurry) {
        n.clock = clock;
    } else if (now->walking) {
        pace = kHurry;
        n.clock = std::min(clock, n.clock + static_cast<double>(dt) * kHurry);
    } else { // cut the stay short
        n.clock = std::min(clock, std::max(n.clock + static_cast<double>(dt), now->until));
    }
    if (!attending) now = m_lives.At(n.id, n.clock);

    n.position = now->position;
    n.walking = now->walking;
    n.doing = now->doing;
    n.carrying = now->carrying;
    n.indoors = !now->walking && now->doing == game::Doing::Indoors;
    speed = now->walking ? now->speed * static_cast<float>(pace) : 0.0f;
    yaw = attending && now->walking ? n.yaw : now->yaw;
}

// Steps aside for the player, other players and each other, and back again once past.
void MiravelleClient::GiveWay(Npc& n, float dt)
{
    glm::vec2 want(0.0f);
    if (!n.indoors && (n.walking || !StaysPut(n.doing))) {
        const glm::vec2 at = Flat(n.position);
        const glm::vec2 ahead(std::sin(n.yaw), std::cos(n.yaw)), side(ahead.y, -ahead.x);
        const auto avoid = [&](glm::vec2 other, float room) {
            const glm::vec2 apart = at - other;
            const float d = glm::length(apart);
            if (d >= room) return;
            if (n.walking) {
                if (glm::dot(apart, ahead) > 0.35f) return; // behind already
                const float which = glm::dot(apart, side);
                want += side * ((which >= -0.05f ? 1.0f : -1.0f) * (room - d) * 0.9f); // both keep to the same hand when they meet head on
            } else {
                want += (d > 0.05f ? apart / d : side) * (room - d);
            }
        };
        if (n.walking) {
            avoid(Flat(m_player.position), 1.5f);
            for (const auto& [id, character] : m_remoteCharacters) avoid(Flat(character.shown.position), 1.5f);
        }
        for (const Npc& other : m_npcs) {
            if (&other == &n || std::abs(other.home.y - n.home.y) > 40.0f || !NpcShown(other)) continue;
            const glm::vec2 theirs = Flat(other.position);
            if (std::abs(theirs.x - at.x) > 1.5f || std::abs(theirs.y - at.y) > 1.5f) continue;
            if (n.walking) avoid(theirs, 1.2f);
            else if (!other.walking && &other < &n) avoid(theirs, 0.85f); // two at the same spot: the later one makes room
        }
        if (const float l = glm::length(want); l > 0.8f) want *= 0.8f / l;
    }
    n.sidestep += (want - n.sidestep) * std::min(1.0f, dt * 5.0f);
    if (glm::length(n.sidestep) < 0.01f) return;
    // Not through a wall, though.
    const glm::vec2 from = Flat(n.position);
    const glm::vec2 to = m_scene->collision->ResolveCircle(from + n.sidestep, Npc::kRadius * 0.8f, n.position.y, Npc::kHeight, 0.45f);
    if (glm::distance(to, from) < 1.0f) {
        n.position = {to.x, m_scene->collision->GroundHeight(to.x, to.y, n.position.y, 0.45f), to.y};
    }
}

void MiravelleClient::ActNpc(Npc& n, bool attending, float dt)
{
    using game::Carrying;
    using game::Doing;
    using Hold = CharacterModel::Hold;
    CharacterModel& model = *n.model;
    const NpcProps& props = *m_npcProps;
    // Work is put down for a word.
    const Doing doing = n.walking || (attending && !StaysPut(n.doing)) ? Doing::Stand : n.doing;
    model.SetDoing(doing);
    model.SetCarrying(n.walking ? n.carrying : Carrying::Nothing);

    if (m_lives.At(n.id, n.clock)) { // (Tobin's rod and Rona's fish are theirs all day)
        const bool hammering = doing == Doing::Hammer, chopping = doing == Doing::Chop, training = doing == Doing::Train;
        model.SetHoldingPickaxe(hammering); // the smith's hammer
        model.SetHoldingAxe(n.doing == Doing::Chop);
        model.SetSwingingPickaxe(hammering);
        model.SetSwingingSword(training);
        if (model.IsChopping() != (hammering || chopping || training)) model.SetChopping(hammering || chopping || training);
        model.SetCooking(doing == Doing::Cook);
        if (doing == Doing::Cast && (n.castWait -= dt) <= 0.0f) {
            model.StartCast();
            n.castWait = 3.0f + 2.0f * std::abs(std::sin(m_time + n.home.x));
        }
    }

    // What's in their hands.
    const Mesh* held = nullptr;
    Hold how = Hold::RightHand;
    if (n.walking) {
        switch (n.carrying) {
        case Carrying::Bucket: held = &props.bucket; break;
        case Carrying::Basket: held = &props.basket, how = Hold::BothHands; break;
        case Carrying::Firewood: held = &props.firewood, how = Hold::BothHands; break;
        case Carrying::Sack: held = &props.sack, how = Hold::Back; break;
        case Carrying::Nothing:
        case Carrying::Count: break;
        }
    } else {
        switch (doing) {
        case Doing::Sweep: held = &props.broom; break;
        case Doing::Hoe: held = &props.hoe; break;
        case Doing::Drink: held = &props.mug; break;
        case Doing::Read:
        case Doing::Write: held = &props.book, how = Hold::BothHands; break;
        case Doing::Music: held = &props.lute, how = Hold::Chest; break;
        default: break;
        }
    }
    model.SetHeld(held, how);
    // A light to walk by after dark, for whoever has a hand free.
    const float hour = TimeOfDay() * 24.0f;
    const bool dark = hour < 5.3f || hour > 19.3f;
    model.SetLantern(dark && n.walking && n.carrying == Carrying::Nothing && !model.HasStaff() ? &props.lantern : nullptr);
}

} // namespace mv
