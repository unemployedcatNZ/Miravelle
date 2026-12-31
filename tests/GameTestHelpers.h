#pragma once

// What the tests of the game's rules share.

#include "TestFramework.h"

#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Trees.h"

namespace game_tests {

using namespace mv;

inline bool Has(const game::Events& events, game::EventType type, const std::string& id = {})
{
    for (const game::Event& e : events) {
        if (e.type == type && (id.empty() || e.id == id)) return true;
    }
    return false;
}

inline game::TreeField OneTree()
{
    return game::TreeField({{{3.0f, 0.0f, 0.0f}, 0.3f}});
}

} // namespace game_tests
