#pragma once

// How people hold themselves while they're busy with something: sitting, sweeping, praying and so on.

#include "miravelle/shared/game/Routines.h"

#include <array>

namespace mv {

// Where a pose puts each limb, over the usual standing and walking. A weight of 0 leaves the limb as it was, 1 has it all.
struct BodyPose {
    struct Arm {
        float weight = 0.0f;
        float pitch = 0.0f; // below 0 swings it forward and up
        float roll = 0.0f;  // above 0 lifts it out from the side
        float elbow = 0.0f;
    };
    struct Leg {
        float weight = 0.0f;
        float pitch = 0.0f, knee = 0.0f;
    };
    float drop = 0.0f; // how far the hips come down (m); below 0, a hop
    float lean = 0.0f, twist = 0.0f;
    float headPitch = 0.0f, headYaw = 0.0f;
    float toolPitch = 0.0f, toolRoll = 0.0f; // how what they're holding tips
    std::array<Arm, 2> arms; // right, left
    std::array<Leg, 2> legs;
};

// The pose at `time` seconds into doing it.
BodyPose PoseFor(game::Doing doing, float time);
// Arms round whatever they're carrying as they walk.
BodyPose PoseCarrying(game::Carrying carrying);
// The left arm held out with a lantern.
void HoldLantern(BodyPose& pose);
// Part of the way from one pose to another.
BodyPose Blend(const BodyPose& from, const BodyPose& to, float k);

} // namespace mv
