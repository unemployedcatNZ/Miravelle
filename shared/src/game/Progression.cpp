#include "miravelle/shared/game/Progression.h"

namespace mv::game {

void GainExperience(Character& c, std::int64_t amount, const std::string& reason, Events& events)
{
    if (amount <= 0) {
        return;
    }
    const int gained = c.experience.Add(amount);
    events.push_back({.type = EventType::Experience, .text = reason, .amount = amount, .count = gained});
}

void UnlockSkill(Character& c, const std::string& id, Events& events)
{
    Skill* skill = c.skills.Find(id);
    if (!skill || skill->unlocked) {
        return;
    }
    skill->unlocked = true;
    events.push_back({.type = EventType::SkillUnlocked, .id = id});
}

void GainSkillXp(Character& c, const std::string& id, std::int64_t amount, Events& events)
{
    Skill* skill = c.skills.Find(id);
    if (!skill || amount <= 0) {
        return;
    }
    const int gained = skill->xp.Add(amount);
    events.push_back({.type = EventType::SkillExperience, .id = id, .amount = amount, .count = gained});
}

} // namespace mv::game
