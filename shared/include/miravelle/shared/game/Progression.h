#pragma once

// Experience, and skills being learnt and levelled.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <cstdint>
#include <string>

namespace mv::game {

void GainExperience(Character& c, std::int64_t amount, const std::string& reason, Events& events);
void UnlockSkill(Character& c, const std::string& skill, Events& events);
void GainSkillXp(Character& c, const std::string& skill, std::int64_t amount, Events& events);

} // namespace mv::game
