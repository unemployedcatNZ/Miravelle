#pragma once

#include "miravelle/shared/progression/Experience.h"

#include <string>
#include <vector>

namespace mv {

// A skill the player trains by doing (Lumbering: cutting down trees). Each has its own level,
// 1 to 100, on the same curve as the character's level.
struct Skill {
    std::string id;
    std::string name;
    std::string description;
    bool unlocked = false; // discovered yet; locked skills aren't shown
    Experience xp;
};

class SkillBook {
public:
    SkillBook()
    {
        m_skills.push_back({"lumbering", "Lumbering", "Felling trees for logs. Higher levels fell trees faster.", false, {}});
        m_skills.push_back({"mining", "Mining", "Breaking rock for stone and ore. Higher levels break rocks faster.", false, {}});
        m_skills.push_back({"fishing", "Fishing", "Catching fish with a rod and line. Higher levels catch fish more often.", false, {}});
        m_skills.push_back({"cooking", "Cooking", "Cooking raw food over a fire so it can be eaten. Higher levels cook faster.", false, {}});
    }

    Skill* Find(const std::string& id)
    {
        for (Skill& s : m_skills) {
            if (s.id == id) {
                return &s;
            }
        }
        return nullptr;
    }
    const Skill* Find(const std::string& id) const { return const_cast<SkillBook*>(this)->Find(id); }

    int Level(const std::string& id) const
    {
        const Skill* s = Find(id);
        return s ? s->xp.Level() : 1;
    }

    const std::vector<Skill>& All() const { return m_skills; }

private:
    std::vector<Skill> m_skills;
};

} // namespace mv
