#pragma once

#include "miravelle/shared/game/Game.h"

#include <string>
#include <string_view>

namespace mv::game {

// Chat opens with Father Joshua's quest "Speak Up": the chat box appears once it's been accepted.
inline constexpr const char* kChatQuest = "speak_up";
bool CanChat(const Character& c);

// Tidies a line someone typed: control characters dropped, runs of spaces squeezed to one, the ends trimmed,
// and cut to net::kMaxChatLength characters. Empty if nothing is left to say.
std::string CleanChat(std::string_view typed);

// Ticks off "chat" objectives (say something in the chat box). True if any changed.
bool CreditChat(Character& c);

} // namespace mv::game
