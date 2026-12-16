#pragma once

#include "miravelle/shared/game/Game.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace mv::game {

// Reporting players opens with Father Abraham's quest "Keeping the Peace": the red ! menu button appears once it's
// been accepted.
inline constexpr const char* kReportQuest = "keeping_the_peace";
bool CanReport(const Character& c);

// What a report is about. Stored in the database as the number, so only ever add to the end.
enum class ReportCategory : std::uint8_t { Harassment = 0, Cheating, OffensiveName, Spam, Other };
inline constexpr int kReportCategoryCount = 5;
const char* ReportCategoryName(ReportCategory category); // "Harassment / abuse"

// Where staff have got to with a report. Stored as the number, so only ever add to the end.
enum class ReportStatus : std::uint8_t { Open = 0, InReview, Resolved, Dismissed };
inline constexpr int kReportStatusCount = 4;
const char* ReportStatusName(ReportStatus status); // "In review"

// Descriptions and staff notes are at most this many characters (UTF-8 code points).
inline constexpr std::size_t kMaxReportLength = 500;

// Tidies a description or note: control characters dropped, runs of spaces squeezed to one, the ends trimmed,
// and cut to kMaxReportLength characters. Empty if nothing is left.
std::string CleanReportText(std::string_view typed);

// Ticks off "open_reports" objectives (open the report window). True if any changed.
bool CreditOpenReports(Character& c);

} // namespace mv::game
