#include "AntiCheat.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace mv::anticheat {

namespace {

constexpr std::size_t kOffences = static_cast<std::size_t>(Offence::Count);

struct Rule {
    const char* name;
    double points;
};
constexpr std::array<Rule, kOffences> kRules = {{
    {"speed", 15.0},
    {"impossible movement", 10.0},
    {"invalid messages", 10.0},
    {"message flood", 10.0},
    {"acting out of reach", 4.0}, // lag, a respawn or a knock-back can cause one honestly
    {"asking for forbidden powers", 20.0},
}};

// One burst of the same thing is one offence, not dozens.
constexpr double kSameOffenceGap = 1.0;

// Movement: clocks differ a little between computers, hence the tolerance. A connection that stalls and then delivers
// everything at once is paid for by the time it was silent, up to more than the transport's timeout.
constexpr double kClockTolerance = 1.02;
constexpr double kStallCredit = 10.0;
constexpr double kAheadLimit = 3.0;

// Manual attempt intervals only. Server-driven payouts never contribute timing samples.
constexpr std::size_t kRhythmGaps = 40;
constexpr double kRhythmSpread = 0.035;
constexpr double kShortestGap = 1.0, kLongestGap = 180.0;
// Playing this long without a ten-minute break.
constexpr double kMarathon = 12.0 * 3600.0, kBreak = 600.0;

} // namespace

const char* Name(Offence offence) { return kRules[static_cast<std::size_t>(offence)].name; }

bool Watch::Bucket::Take(double now)
{
    tokens = std::min(burst, tokens + std::max(0.0, now - at) * perSecond);
    at = now;
    if (tokens < 1.0) return false;
    tokens -= 1.0;
    return true;
}

void Watch::Connected(double now)
{
    m_ahead = 0.0;
    m_movedAt = now;
}

bool Watch::Allow(bool movement, double now)
{
    if ((movement ? m_movement : m_actions).Take(now)) return true;
    Add(Offence::Flood, now);
    return false;
}

void Watch::Moved(double claimedSeconds, double now)
{
    m_ahead = std::max(-kStallCredit, m_ahead - (now - m_movedAt) * kClockTolerance) + claimedSeconds;
    m_movedAt = now;
    if (m_ahead > kAheadLimit) {
        Add(Offence::Speed, now);
        m_ahead = 0.0;
    }
}

double Watch::Score(double now) const { return std::max(0.0, m_score - (now - m_scoredAt) * kFadePerSecond); }

void Watch::Add(Offence offence, double now)
{
    const auto i = static_cast<std::size_t>(offence);
    if (now - m_lastAt[i] < kSameOffenceGap) return;
    m_lastAt[i] = now;
    m_score = Score(now) + kRules[i].points;
    m_scoredAt = now;
    ++m_counts[i];
}

Watch::Verdict Watch::Judge(double now)
{
    const double score = Score(now);
    if (score >= kKickScore) return Verdict::Kick;
    if (score <= 0.0) {
        m_counts.fill(0); // all forgotten
        m_flagged = false;
    }
    if (score >= kFlagScore && !m_flagged) {
        m_flagged = true;
        return Verdict::Flag;
    }
    return Verdict::None;
}

void Watch::InterruptWork()
{
    if (!m_work) return;
    ++m_rhythms[static_cast<std::size_t>(*m_work)].interrupted;
    m_work.reset();
}

void Watch::WorkUpdate(const game::Events& events, bool running)
{
    if (!m_work) return;
    // Continuous skills can pay out several times per start. A stopped timer
    // alone is not a completion (e.g. no room in the bag or a lost tool).
    const bool produced = std::any_of(events.begin(), events.end(), [](const game::Event& event) {
        return event.type == game::EventType::ItemReceived && event.count > 0;
    });
    if (produced) ++m_rhythms[static_cast<std::size_t>(*m_work)].completed;
    if (!running) {
        if (produced) m_work.reset();
        else InterruptWork();
    }
}

void Watch::WorkAttempt(Work work, bool accepted, double now)
{
    InterruptWork(); // BeginWork cancels the old timer even if the replacement fails
    if (accepted) {
        Active(now);
        m_work = work;
    }
    if (m_rhythmReported) return;
    Rhythm& r = m_rhythms[static_cast<std::size_t>(work)];
    if (r.last >= 0 && now - r.last > kLongestGap) r = {};
    ++r.attempts;
    if (accepted) ++r.starts;
    const double gap = now - r.last;
    if (r.last < 0) {
        r.last = now;
        return;
    }
    r.last = now;
    if (gap < kShortestGap) return;
    r.gaps.push_back(gap);
    if (r.gaps.size() < kRhythmGaps) return;
    double mean = 0.0, spread = 0.0;
    for (const double g : r.gaps) mean += g / static_cast<double>(r.gaps.size());
    for (const double g : r.gaps) spread += (g - mean) * (g - mean) / static_cast<double>(r.gaps.size());
    spread = std::sqrt(spread);
    if (spread > kRhythmSpread) {
        // The last attempt also starts the next observation window.
        r = {};
        r.last = now;
        r.attempts = 1;
        r.starts = accepted ? 1 : 0;
        return;
    }
    m_rhythmReported = true;
    constexpr std::array<const char*, static_cast<std::size_t>(Work::Count)> kNames = {"chopping or mining", "smelting", "fishing", "cooking"};
    m_rhythmReview = std::format("{}: {} attempts, {} accepted, {} failed, {} completed yields, {} interruptions. "
        "{} gaps averaging {:.2f}s (SD {:.3f}s).", kNames[static_cast<std::size_t>(work)], r.attempts,
        r.starts, r.attempts - r.starts, r.completed, r.interrupted, kRhythmGaps, mean, spread);
}

void Watch::Active(double now)
{
    if (m_activeSince < 0.0 || now - m_activeAt >= kBreak) {
        if (m_activeSince >= 0) ++m_breaks;
        m_activeSince = now;
    }
    m_activeAt = now;
    if (now - m_activeSince < kMarathon || m_marathonReported) return;
    m_marathonReported = true;
    m_marathonPending = true;
}

std::optional<std::string> Watch::TakeReview()
{
    // One slot per reason. A single staff report can carry both.
    if (m_rhythmReview.empty() && !m_marathonPending) return std::nullopt;
    std::string detail = "Timing review. ";
    if (std::exchange(m_marathonPending, false)) detail += "12h of recurring actions. ";
    if (!m_rhythmReview.empty()) detail += std::exchange(m_rhythmReview, {}) + " ";
    return detail + std::format("Breaks of 10m or more: {}.", m_breaks);
}

std::string Watch::Summary() const
{
    std::string out;
    for (std::size_t i = 0; i < kOffences; ++i) {
        if (m_counts[i]) out += std::format("{}{} x{}", out.empty() ? "" : ", ", kRules[i].name, m_counts[i]);
    }
    return out;
}

} // namespace mv::anticheat
