#pragma once

// The game's rules: what a character owns and knows, and what happens when they talk to someone or chop a tree.
//
// The world server runs these for every player, so nobody can give themselves items or experience. The client
// runs the very same code only when it's playing offline. Either way, each change is reported as a list of
// events ("you received logs", "quest complete") that the client turns into messages and banners.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Chopping.h"
#include "miravelle/shared/game/Conversations.h"
#include "miravelle/shared/game/Cooking.h"
#include "miravelle/shared/game/DevSetup.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Examining.h"
#include "miravelle/shared/game/Fishing.h"
#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/GroundItems.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/game/QuestProgress.h"
#include "miravelle/shared/game/Smelting.h"
#include "miravelle/shared/game/StorageAccess.h"
#include "miravelle/shared/game/StoryPhases.h"
#include "miravelle/shared/game/Trees.h"
