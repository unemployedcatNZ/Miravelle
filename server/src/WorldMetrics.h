#pragma once

#include <algorithm>
#include <cstddef>
#include <string>

namespace mv {

// One wall-clock reporting interval. All counters belong to the simulation thread.
struct WorldMetrics {
    std::size_t ticks = 0, overruns = 0, disconnects = 0, logouts = 0, replacements = 0;
    std::size_t dbPeak = 0, journalPeak = 0, failed = 0, retries = 0;
    double totalMs = 0, maxMs = 0, oldestPeak = 0;

    void Record(double ms, double budgetMs, std::size_t jobs, double oldestSeconds)
    {
        ++ticks;
        if (ms > budgetMs) ++overruns;
        totalMs += ms;
        maxMs = std::max(maxMs, ms);
        dbPeak = std::max(dbPeak, jobs);
        oldestPeak = std::max(oldestPeak, oldestSeconds);
    }

    std::string Alerts(double budgetMs, unsigned rttP95) const
    {
        std::string flags;
        auto add = [&](const char* flag) {
            if (!flags.empty()) flags += ',';
            flags += flag;
        };
        if (ticks && (overruns * 20 >= ticks || maxMs >= 2 * budgetMs)) add("tick");
        if (rttP95 >= 150) add("rtt");
        if (oldestPeak >= 5) add("backlog");
        if (failed) add("save");
        return flags.empty() ? "none" : flags;
    }
};

} // namespace mv
