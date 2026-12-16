#include "miravelle/shared/game/Chat.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/net/Protocol.h"

namespace mv::game {

bool CanChat(const Character& c)
{
    return c.quests.Stage(kChatQuest) != QuestStage::NotStarted;
}

std::string CleanChat(std::string_view typed)
{
    return CleanText(typed, net::kMaxChatLength);
}

std::string CleanText(std::string_view typed, std::size_t maxCodepoints)
{
    std::string out;
    std::size_t codepoints = 0;
    bool space = false;
    for (std::size_t i = 0; i < typed.size(); ++i) {
        const auto c = static_cast<unsigned char>(typed[i]);
        if (c < 0x20 || c == 0x7f || c == ' ') {
            space = !out.empty(); // spaces and control characters become one space between words
            continue;
        }
        const bool starts = (c & 0xC0) != 0x80; // not a UTF-8 continuation byte
        if (starts) {
            if (codepoints + (space ? 1 : 0) >= maxCodepoints) break;
            if (space) {
                out += ' ';
                ++codepoints;
                space = false;
            }
            ++codepoints;
        }
        out += static_cast<char>(c);
    }
    // Don't leave half a character at the end if the input was cut mid-sequence.
    while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0xC0) out.pop_back();
    return out;
}

bool CreditChat(Character& c)
{
    bool changed = false;
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            if (def.objectives[i].type != ObjectiveDef::Type::Chat) continue;
            changed = c.quests.SetObjectiveDone(def.id, i, true) || changed;
        }
    }
    return changed;
}

} // namespace mv::game
