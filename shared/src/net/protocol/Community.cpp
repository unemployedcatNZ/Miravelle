#include "miravelle/shared/net/protocol/Community.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

namespace mv::net {

// Chat text: up to kMaxChatLength code points, which is at most four bytes each.
constexpr std::size_t kMaxChatBytes = kMaxChatLength * 4;

std::vector<std::uint8_t> Encode(const ChatSay& m)
{
    ByteWriter w = Begin(MessageType::ChatSay);
    w.PutString(m.text);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ChatSay& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ChatSay, r)) return false;
    m.text = r.GetString(kMaxChatBytes);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const ChatLine& m)
{
    ByteWriter w = Begin(MessageType::ChatLine);
    w.Put(static_cast<std::uint8_t>(m.channel));
    w.PutString(m.from);
    w.PutString(m.text);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ChatLine& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ChatLine, r)) return false;
    const auto channel = r.Get<std::uint8_t>();
    m.channel = static_cast<ChatChannel>(channel);
    m.from = r.GetString(64);
    m.text = r.GetString(kMaxChatBytes);
    return Finish(r) && channel <= static_cast<std::uint8_t>(ChatChannel::System);
}

namespace {

constexpr std::size_t kMaxReportBytes = game::kMaxReportLength * 4;

} // namespace

std::vector<std::uint8_t> Encode(const OpenedReports&) { return Begin(MessageType::OpenedReports).Take(); }

bool Decode(std::span<const std::uint8_t> data, OpenedReports&)
{
    return DecodeEmpty(data, MessageType::OpenedReports);
}

std::vector<std::uint8_t> Encode(const SubmitReport& m)
{
    ByteWriter w = Begin(MessageType::SubmitReport);
    w.PutString(m.reported);
    w.Put(static_cast<std::uint8_t>(m.category));
    w.PutString(m.description);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, SubmitReport& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::SubmitReport, r)) return false;
    m.reported = r.GetString(64);
    const auto category = r.Get<std::uint8_t>();
    m.category = static_cast<game::ReportCategory>(category);
    m.description = r.GetString(kMaxReportBytes);
    return Finish(r) && category < game::kReportCategoryCount;
}

std::vector<std::uint8_t> Encode(const RequestReports&) { return Begin(MessageType::RequestReports).Take(); }

bool Decode(std::span<const std::uint8_t> data, RequestReports&)
{
    return DecodeEmpty(data, MessageType::RequestReports);
}

std::vector<std::uint8_t> Encode(const ReportList& m)
{
    ByteWriter w = Begin(MessageType::ReportList);
    const auto count = PutCount<std::uint16_t, kMaxReportsListed>(w, m.reports.size());
    for (std::size_t i = 0; i < count; ++i) {
        const ReportEntry& e = m.reports[i];
        w.Put(e.id);
        w.PutString(e.reporter);
        w.PutString(e.reported);
        w.Put(static_cast<std::uint8_t>(e.category));
        w.Put(static_cast<std::uint8_t>(e.status));
        w.PutString(e.description);
        w.PutString(e.note);
        w.PutString(e.handledBy);
        w.PutString(e.created);
        w.PutString(e.updated);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ReportList& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ReportList, r)) return false;
    const auto count = r.Get<std::uint16_t>();
    if (count > kMaxReportsListed) return false;
    m.reports.resize(count);
    for (ReportEntry& e : m.reports) {
        e.id = r.Get<std::int64_t>();
        e.reporter = r.GetString(64);
        e.reported = r.GetString(64);
        const auto category = r.Get<std::uint8_t>();
        const auto status = r.Get<std::uint8_t>();
        if (category >= game::kReportCategoryCount || status >= game::kReportStatusCount) return false;
        e.category = static_cast<game::ReportCategory>(category);
        e.status = static_cast<game::ReportStatus>(status);
        e.description = r.GetString(kMaxReportBytes);
        e.note = r.GetString(kMaxReportBytes);
        e.handledBy = r.GetString(64);
        e.created = r.GetString(32);
        e.updated = r.GetString(32);
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const UpdateReport& m)
{
    ByteWriter w = Begin(MessageType::UpdateReport);
    w.Put(m.id);
    w.Put(static_cast<std::uint8_t>(m.status));
    w.PutString(m.note);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, UpdateReport& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::UpdateReport, r)) return false;
    m.id = r.Get<std::int64_t>();
    const auto status = r.Get<std::uint8_t>();
    m.status = static_cast<game::ReportStatus>(status);
    m.note = r.GetString(kMaxReportBytes);
    return Finish(r) && status < game::kReportStatusCount;
}

} // namespace mv::net
