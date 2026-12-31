#pragma once

// The game's own mouse cursors.

#include <SDL3/SDL.h>

namespace mv {

// A little sword for the cursor, point up and to the left (where the click lands), drawn pixel by pixel.
SDL_Cursor* MakeSwordCursor();

// A speech bubble for the cursor, over someone you can talk to: a rounded cream bubble with a tail, and three dots.
SDL_Cursor* MakeTalkCursor();

// A loot bag for the cursor, over a corpse with something on it: a tied leather sack with a coin peeking out.
SDL_Cursor* MakeLootCursor();

} // namespace mv
