#include "player/CharacterPoses.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

// 0 for most of every `period` seconds, rising smoothly to 1 and back over `length` of them.
float NowAndThen(float time, float period, float length, float offset = 0.0f)
{
    const float t = std::fmod(time + offset, period);
    if (t > length) return 0.0f;
    const float k = std::min(1.0f, std::min(t, length - t) / (length * 0.3f));
    return k * k * (3.0f - 2.0f * k);
}

} // namespace

BodyPose PoseFor(game::Doing doing, float t)
{
    using game::Doing;
    BodyPose p;
    auto& right = p.arms[0];
    auto& left = p.arms[1];
    const auto seated = [&] {
        p.drop = 0.19f;
        for (int i = 0; i < 2; ++i) {
            const float idle = i ? 0.05f * std::sin(t * 0.4f) : 0.0f;
            p.legs[static_cast<std::size_t>(i)] = {1.0f, -1.2f + idle, 1.25f + idle};
            p.arms[static_cast<std::size_t>(i)] = {1.0f, -0.55f, -0.06f, 0.85f}; // hands in the lap
        }
    };
    // Weight shifting, a look about now and then.
    p.headYaw = 0.35f * std::sin(t * 0.31f) * NowAndThen(t, 9.0f, 5.0f);
    p.twist = 0.03f * std::sin(t * 0.5f);

    switch (doing) {
    case Doing::Stand:
        break;
    case Doing::Guard:
        p.headYaw = 0.55f * std::sin(t * 0.37f) * NowAndThen(t, 11.0f, 7.0f);
        left = {0.8f, 0.12f, 0.42f, 1.0f}; // a hand at the belt
        break;
    case Doing::LookAbout: {
        const float look = NowAndThen(t, 8.0f, 4.5f);
        p.headYaw = 0.5f * std::sin(t * 0.6f) * look;
        p.headPitch = 0.14f * look;
        p.lean = 0.07f * look;
        const float chin = NowAndThen(t, 13.0f, 5.0f, 4.0f); // a hand to the chin, considering
        right = {chin, -0.85f, -0.3f, 2.1f};
        left = {0.7f, 0.12f, 0.4f, 1.0f};
        break;
    }
    case Doing::Chat: {
        const float a = NowAndThen(t, 5.3f, 2.4f), b = NowAndThen(t, 7.1f, 2.6f, 3.0f), both = NowAndThen(t, 17.0f, 1.8f, 9.0f);
        right = {std::max(a, both), -0.55f + 0.12f * std::sin(t * 5.0f), 0.22f, 1.25f + 0.2f * std::sin(t * 4.1f)};
        left = {std::max(b, both), -0.5f + 0.12f * std::sin(t * 4.6f), 0.22f, 1.2f + 0.2f * std::sin(t * 5.2f)};
        p.headPitch = 0.05f * std::sin(t * 1.9f);
        p.headYaw = 0.0f;
        p.twist = 0.06f * std::sin(t * 0.7f);
        break;
    }
    case Doing::Sit:
        seated();
        break;
    case Doing::Drink: {
        seated();
        const float sip = NowAndThen(t, 8.5f, 2.8f, 2.0f);
        right = {1.0f, glm::mix(-0.75f, -1.05f, sip), glm::mix(0.0f, -0.22f, sip), glm::mix(0.95f, 1.75f, sip)};
        p.toolPitch = -0.75f * sip;
        p.headPitch = -0.12f * sip;
        break;
    }
    case Doing::Kneel:
        p.drop = 0.35f;
        p.legs[0] = p.legs[1] = {1.0f, 0.0f, 1.55f};
        right = left = {1.0f, -0.72f, -0.24f, 1.5f};
        p.headPitch = 0.34f + 0.05f * std::sin(t * 0.5f);
        p.headYaw = 0.0f;
        p.lean = 0.1f;
        break;
    case Doing::Sweep: {
        const float s = std::sin(t * 2.3f);
        p.twist = 0.32f * s;
        p.lean = 0.14f;
        p.headPitch = 0.22f;
        p.headYaw = 0.0f;
        right = {1.0f, -0.62f, -0.12f, 0.55f};
        left = {1.0f, -0.85f, -0.3f, 1.05f};
        p.toolPitch = -0.38f;
        p.toolRoll = 0.3f * s;
        break;
    }
    case Doing::Read:
    case Doing::Write: {
        right = {1.0f, -0.62f, -0.18f, 1.15f};
        left = {1.0f, -0.62f, -0.18f, 1.15f};
        p.headPitch = 0.3f;
        p.headYaw = 0.1f * std::sin(t * 0.9f); // along the lines
        p.toolPitch = -0.6f;
        if (doing == Doing::Write) {
            const float busy = 1.0f - NowAndThen(t, 9.0f, 3.0f); // stopping to look up and think
            right.pitch += 0.05f * std::sin(t * 9.0f) * busy;
            right.roll += 0.07f * std::sin(t * 1.3f) * busy;
            p.headPitch = 0.32f * busy - 0.05f;
        } else {
            right.roll += 0.3f * NowAndThen(t, 11.0f, 1.1f); // turning the page
        }
        break;
    }
    case Doing::Music:
        right = {1.0f, -0.42f + 0.07f * std::sin(t * 9.4f), -0.28f, 1.35f + 0.12f * std::sin(t * 9.4f)};
        left = {1.0f, -0.78f, 0.2f + 0.05f * std::sin(t * 1.6f), 1.05f + 0.06f * std::sin(t * 3.1f)};
        p.twist = 0.1f * std::sin(t * 1.55f);
        p.headPitch = 0.08f * std::sin(t * 3.1f);
        p.headYaw = 0.25f * std::sin(t * 0.4f);
        p.drop = 0.012f * (1.0f + std::sin(t * 6.2f)); // tapping along at the knees
        break;
    case Doing::Hoe: {
        // Up slowly, down with a jab, a drag back.
        const float f = std::fmod(t, 2.4f) / 2.4f;
        const float up = f < 0.45f ? glm::smoothstep(0.0f, 0.45f, f) : 1.0f - glm::smoothstep(0.45f, 0.6f, f);
        p.lean = 0.36f - 0.18f * up;
        p.headPitch = 0.12f;
        p.headYaw = 0.0f;
        right = {1.0f, -0.55f - 0.75f * up, -0.18f, 0.35f};
        left = {1.0f, -0.85f - 0.75f * up, -0.25f, 0.5f};
        p.toolPitch = -0.7f - 0.75f * up;
        break;
    }
    case Doing::Tend: { // hands busy with whatever is in front of them
        const float rest = NowAndThen(t, 12.0f, 3.0f, 5.0f);
        right = {1.0f, -0.75f + 0.16f * std::sin(t * 2.1f), -0.08f + 0.12f * std::sin(t * 1.3f), 0.6f + 0.2f * std::sin(t * 2.7f)};
        left = {1.0f, -0.75f + 0.16f * std::sin(t * 1.8f + 2.0f), -0.08f + 0.12f * std::sin(t * 1.1f), 0.6f + 0.2f * std::sin(t * 2.3f + 1.0f)};
        right.weight = left.weight = 1.0f - 0.7f * rest;
        p.lean = 0.13f * (1.0f - rest);
        p.headPitch = 0.26f * (1.0f - rest);
        p.headYaw = 0.12f * std::sin(t * 0.8f) + 0.4f * rest;
        break;
    }
    case Doing::WarmHands:
        right = {1.0f, -0.95f + 0.04f * std::sin(t * 3.0f), -0.14f, 0.35f};
        left = {1.0f, -0.95f + 0.04f * std::sin(t * 3.0f + 1.6f), -0.14f, 0.35f};
        p.lean = 0.1f;
        p.headPitch = 0.12f;
        break;
    case Doing::Call: { // drawing in the crowd: a wave, then a hand to the mouth
        const float wave = NowAndThen(t, 7.0f, 2.6f), shout = NowAndThen(t, 7.0f, 2.2f, 3.4f);
        right = {std::max(wave, 0.0f), -2.45f, 0.25f + 0.3f * std::sin(t * 7.0f), 0.35f};
        left = {shout, -1.25f, -0.2f, 1.95f};
        p.headPitch = -0.08f * std::max(wave, shout);
        p.twist = 0.18f * std::sin(t * 0.8f);
        break;
    }
    case Doing::Play: { // a child who can't keep still
        const float hop = std::abs(std::sin(t * 5.2f));
        p.drop = -0.13f * hop;
        right = {1.0f, -2.3f + 0.4f * std::sin(t * 5.2f), 0.45f, 0.3f};
        left = {1.0f, -2.3f - 0.4f * std::sin(t * 5.2f), 0.45f, 0.3f};
        p.legs[0] = p.legs[1] = {hop, -0.25f, 0.5f};
        p.twist = 0.3f * std::sin(t * 2.6f);
        break;
    }
    case Doing::Cast:
        p.headPitch = -0.05f;
        break;
    case Doing::Hammer: // these have movements of their own (CharacterModel::SetChopping, SetCooking)
    case Doing::Chop:
    case Doing::Train:
    case Doing::Cook:
        p.headYaw = p.twist = 0.0f;
        break;
    case Doing::Indoors:
    case Doing::Count:
        break;
    }
    return p;
}

BodyPose PoseCarrying(game::Carrying carrying)
{
    BodyPose p;
    switch (carrying) {
    case game::Carrying::Bucket: // full, and heavy: leaning away from it
        p.arms[0] = {1.0f, -0.05f, 0.2f, 0.06f};
        p.arms[1] = {0.5f, 0.0f, 0.5f, 0.3f};
        p.toolRoll = 0.0f;
        break;
    case game::Carrying::Basket:
    case game::Carrying::Firewood:
        p.arms[0] = p.arms[1] = {1.0f, -0.55f, -0.04f, 1.0f};
        break;
    case game::Carrying::Sack: // over the right shoulder
        p.arms[0] = {1.0f, -0.95f, 0.05f, 2.1f};
        p.lean = 0.16f;
        p.headPitch = 0.05f;
        break;
    case game::Carrying::Nothing:
    case game::Carrying::Count:
        break;
    }
    return p;
}

void HoldLantern(BodyPose& pose) { pose.arms[1] = {1.0f, -0.75f, 0.12f, 0.55f}; }

BodyPose Blend(const BodyPose& a, const BodyPose& b, float k)
{
    BodyPose p;
    p.drop = glm::mix(a.drop, b.drop, k);
    p.lean = glm::mix(a.lean, b.lean, k);
    p.twist = glm::mix(a.twist, b.twist, k);
    p.headPitch = glm::mix(a.headPitch, b.headPitch, k);
    p.headYaw = glm::mix(a.headYaw, b.headYaw, k);
    p.toolPitch = glm::mix(a.toolPitch, b.toolPitch, k);
    p.toolRoll = glm::mix(a.toolRoll, b.toolRoll, k);
    for (std::size_t i = 0; i < 2; ++i) {
        // A limb coming into use, or going out of it, keeps to the pose that uses it.
        const auto &aa = a.arms[i], &ba = b.arms[i];
        const float ka = ba.weight < 0.01f ? 0.0f : aa.weight < 0.01f ? 1.0f : k;
        p.arms[i] = {glm::mix(aa.weight, ba.weight, k), glm::mix(aa.pitch, ba.pitch, ka), glm::mix(aa.roll, ba.roll, ka), glm::mix(aa.elbow, ba.elbow, ka)};
        const auto &al = a.legs[i], &bl = b.legs[i];
        const float kl = bl.weight < 0.01f ? 0.0f : al.weight < 0.01f ? 1.0f : k;
        p.legs[i] = {glm::mix(al.weight, bl.weight, k), glm::mix(al.pitch, bl.pitch, kl), glm::mix(al.knee, bl.knee, kl)};
    }
    return p;
}

} // namespace mv
