#pragma once

#include "player/CharacterModel.h"

#include "miravelle/shared/game/Routines.h"

#include <glm/glm.hpp>

#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// A character the player can talk to.
struct Npc {
    std::string id; // as in game::TutorialNpcs()
    std::string name;
    glm::vec3 position{0.0f}; // feet
    float yaw = 0.0f;         // radians, 0 faces +Z
    float restingYaw = 0.0f;  // the way they face when nobody is talking to them
    int level = 1;
    float scale = 1.0f; // the Goblin General towers over everyone
    std::optional<CharacterModel> model;
    bool dead = false; // only their body is left (Velthymyr burned)

    // Going about their day (game::DailyLife says where they should be). They stop for whoever talks to them, and hurry
    // to catch up afterwards, so each keeps a clock of their own that can fall a little behind the world's.
    double clock = 0.0;
    bool walking = false;
    bool indoors = false;        // out of sight inside a building
    game::Doing doing = game::Doing::Stand;
    game::Carrying carrying = game::Carrying::Nothing;
    game::Doing post = game::Doing::Stand; // what someone without a routine does where they stand
    float speed = 0.0f;          // how fast they're walking just now
    glm::vec2 sidestep{0.0f};    // out of the way of someone
    float castWait = 0.0f;       // until a mage's next spell, practising
    float talkUntil = 0.0f;      // saying something of their own until then
    float spokeAt = -1000.0f, greetedAt = -1000.0f;
    glm::vec3 home{0.0f};        // where NpcDef puts them

    static constexpr float kRadius = 0.45f;
    static constexpr float kHeight = 1.75f;
    static constexpr float kTalkDistance = 2.4f; // close enough to start talking

    float Radius() const { return kRadius * scale; }
    float Height() const { return kHeight * scale; }

    // Distance along a ray to this NPC's body (an upright cylinder), or a negative number on a miss.
    float RayHit(const glm::vec3& origin, const glm::vec3& direction) const
    {
        const glm::vec2 o(origin.x - position.x, origin.z - position.z);
        const glm::vec2 d(direction.x, direction.z);
        const float a = glm::dot(d, d);
        if (a < 1e-8f) {
            return -1.0f;
        }
        const float b = 2.0f * glm::dot(o, d);
        const float c = glm::dot(o, o) - Radius() * Radius();
        const float disc = b * b - 4.0f * a * c;
        if (disc < 0.0f) {
            return -1.0f;
        }
        const float sq = std::sqrt(disc);
        for (const float t : {(-b - sq) / (2.0f * a), (-b + sq) / (2.0f * a)}) {
            const float y = origin.y + direction.y * t;
            if (t > 0.0f && y >= position.y && y <= position.y + Height()) {
                return t;
            }
        }
        return -1.0f;
    }
};

} // namespace mv
