#include "miravelle/shared/game/Character.h"

#include "miravelle/shared/game/Content.h"

namespace mv::game {

Character NewCharacter()
{
    Character c;
    RefreshQuests(c.quests); // every quest in the content, none started
    return c;
}

} // namespace mv::game
