#pragma once

#include "miravelle/shared/game/Combat.h"

namespace mv::game {

// See docs/ACTIVITIES.md. Mining and chopping share one timer and stop command.
enum class ActivityChange { BeginWork, BeginCombat, Move, Navigate, Reset };

struct ActivityState {
    Chopping& chop;
    Smelting& smelt;
    Fishing& fish;
    Cooking& cook;
    Fighter& fighter;

    static constexpr bool StopsAttack(ActivityChange change)
    {
        return change != ActivityChange::BeginCombat && change != ActivityChange::Move;
    }

    static constexpr bool StopsSpell(ActivityChange change)
    {
        return change == ActivityChange::BeginWork || change == ActivityChange::Reset;
    }

    // Apply before validating a new start. Only unsolicited movement interruptions
    // need stop events: the requesting client already predicts explicit changes.
    void Interrupt(ActivityChange change, Events* notify = nullptr) const
    {
        if (notify) {
            if (chop.tree >= 0) notify->push_back({.type = EventType::ChopStopped, .tree = static_cast<std::uint32_t>(chop.tree)});
            if (smelt.active) notify->push_back({.type = EventType::SmeltStopped});
            if (fish.active) notify->push_back({.type = EventType::FishStopped});
            if (cook.active) notify->push_back({.type = EventType::CookStopped});
        }
        chop = {};
        smelt = {};
        fish = {};
        cook = {};
        if (StopsAttack(change)) CreatureWorld::StopAttack(fighter);
        if (StopsSpell(change)) {
            fighter.queued = Spell::None;
            fighter.queuedTarget = 0;
        }
    }
};

} // namespace mv::game
