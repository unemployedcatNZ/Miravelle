#pragma once

// Chat, and reports about other players.

#include "miravelle/shared/game/Reports.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

// Chat. Lines are at most this many characters (UTF-8 code points); the server checks, trims and logs them.
inline constexpr std::size_t kMaxChatLength = 200;
enum class ChatChannel : std::uint8_t { Say = 0, System = 1 };

struct ChatSay {
    std::string text;
};

struct ChatLine {
    ChatChannel channel = ChatChannel::Say;
    std::string from; // who said it (empty for System)
    std::string text;
};

std::vector<std::uint8_t> Encode(const ChatSay& m);
std::vector<std::uint8_t> Encode(const ChatLine& m);
bool Decode(std::span<const std::uint8_t> data, ChatSay& m);
bool Decode(std::span<const std::uint8_t> data, ChatLine& m);

// Reporting players. Descriptions and notes are at most game::kMaxReportLength characters.
struct OpenedReports {};

struct SubmitReport {
    std::string reported; // the character's name
    game::ReportCategory category = game::ReportCategory::Other;
    std::string description;
};

struct RequestReports {};

struct ReportEntry {
    std::int64_t id = 0;
    std::string reporter, reported;
    game::ReportCategory category = game::ReportCategory::Other;
    game::ReportStatus status = game::ReportStatus::Open;
    std::string description;
    std::string note;      // the staff's
    std::string handledBy; // who last changed it (empty: nobody yet)
    std::string created;   // "2026-12-17 14:05" (server time)
    std::string updated;   // the same, or empty
};

inline constexpr std::size_t kMaxReportsListed = 100;

struct ReportList {
    std::vector<ReportEntry> reports; // newest first
};

struct UpdateReport {
    std::int64_t id = 0;
    game::ReportStatus status = game::ReportStatus::Open;
    std::string note;
};

std::vector<std::uint8_t> Encode(const OpenedReports& m);
std::vector<std::uint8_t> Encode(const SubmitReport& m);
std::vector<std::uint8_t> Encode(const RequestReports& m);
std::vector<std::uint8_t> Encode(const ReportList& m);
std::vector<std::uint8_t> Encode(const UpdateReport& m);
bool Decode(std::span<const std::uint8_t> data, OpenedReports& m);
bool Decode(std::span<const std::uint8_t> data, SubmitReport& m);
bool Decode(std::span<const std::uint8_t> data, RequestReports& m);
bool Decode(std::span<const std::uint8_t> data, ReportList& m);
bool Decode(std::span<const std::uint8_t> data, UpdateReport& m);

} // namespace mv::net
