#pragma once

// Every message the client and the world server send each other.
//
// Raise kProtocolVersion whenever a message changes shape: a client and server with different
// versions refuse to talk (the client is told to update) instead of misreading each other.

#include "miravelle/shared/net/protocol/Accounts.h"
#include "miravelle/shared/net/protocol/Activities.h"
#include "miravelle/shared/net/protocol/Combat.h"
#include "miravelle/shared/net/protocol/Common.h"
#include "miravelle/shared/net/protocol/Community.h"
#include "miravelle/shared/net/protocol/Items.h"
#include "miravelle/shared/net/protocol/Movement.h"
#include "miravelle/shared/net/protocol/Progress.h"
#include "miravelle/shared/net/protocol/Session.h"
#include "miravelle/shared/net/protocol/World.h"
