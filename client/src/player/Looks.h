#pragma once

#include "player/CharacterModel.h"

#include "miravelle/shared/game/Accounts.h"

#include <algorithm>

namespace mv {

// The colours a player can pick for their character, in the order the character screen shows them.
inline glm::vec4 SkinTone(int i)
{
    static const glm::vec4 tones[game::Appearance::kSkinTones] = {
        {0.93f, 0.76f, 0.62f, 1.0f}, {0.42f, 0.28f, 0.20f, 1.0f}, {0.78f, 0.57f, 0.42f, 1.0f},
        {0.60f, 0.42f, 0.30f, 1.0f}, {0.27f, 0.17f, 0.11f, 1.0f}};
    return tones[std::clamp(i, 0, game::Appearance::kSkinTones - 1)];
}

inline glm::vec4 HairColour(int i)
{
    static const glm::vec4 colours[game::Appearance::kHairColours] = {
        {0.07f, 0.045f, 0.03f, 1.0f}, {0.30f, 0.18f, 0.09f, 1.0f}, {0.72f, 0.55f, 0.30f, 1.0f},
        {0.55f, 0.20f, 0.08f, 1.0f}, {0.62f, 0.62f, 0.60f, 1.0f}, {0.02f, 0.02f, 0.025f, 1.0f}};
    return colours[std::clamp(i, 0, game::Appearance::kHairColours - 1)];
}

inline CharacterAppearance LookFor(const game::Appearance& a)
{
    CharacterAppearance look;
    look.female = a.female;
    look.skin = SkinTone(a.skin);
    look.hair = HairColour(a.hair);
    return look;
}

} // namespace mv
