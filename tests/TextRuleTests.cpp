#include "TestFramework.h"

#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/protocol/Community.h"

// What players may write.
using namespace mv;

MV_TEST("Report descriptions are tidied and kept short")
{
    MV_CHECK(game::CleanReportText("  they   kept\nshouting  ") == "they kept shouting");
    MV_CHECK(game::CleanReportText(std::string(900, 'a')).size() == game::kMaxReportLength);
    MV_CHECK(std::string(game::ReportCategoryName(game::ReportCategory::Other)) == "Other");
    MV_CHECK(std::string(game::ReportStatusName(game::ReportStatus::InReview)) == "In review");
}

MV_TEST("Chat lines are tidied before anyone hears them")
{
    MV_CHECK(game::CleanChat("  hello   there  ") == "hello there");
    MV_CHECK(game::CleanChat("line\nbreak\tand\x01 bell") == "line break and bell");
    MV_CHECK(game::CleanChat("   ").empty() && game::CleanChat("").empty());
    MV_CHECK(game::CleanChat("caf\xc3\xa9") == "caf\xc3\xa9"); // UTF-8 kept whole
    const std::string longLine(500, 'a');
    MV_CHECK(game::CleanChat(longLine).size() == net::kMaxChatLength);
    std::string accents;
    for (int i = 0; i < 300; ++i) accents += "\xc3\xa9";
    MV_CHECK(game::CleanChat(accents).size() == net::kMaxChatLength * 2); // counted in characters, not bytes
}
