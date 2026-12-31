#include "AutosaveSchedule.h"
#include "TestFramework.h"
#include "WorldMetrics.h"

#include <algorithm>

// Spreading autosaves out, and measuring how the world is keeping up.
using namespace mv;

MV_TEST("Autosaves fill the interval without aligning simultaneous or late arrivals")
{
    AutosaveSchedule schedule(15, 20);
    MV_CHECK(schedule.Period() == 300);
    std::vector<int> slots(schedule.Period());
    std::vector<std::uint64_t> deadlines;
    for (int i = 0; i < 300; ++i) {
        const std::uint64_t now = i < 100 ? 37 : 37 + i;
        const auto deadline = schedule.Reserve(now);
        MV_CHECK(deadline > now && deadline <= now + 300);
        MV_CHECK(++slots[deadline % 300] == 1);
        deadlines.push_back(deadline);
        if (i == 99) {
            for (int quarter = 0; quarter < 4; ++quarter) {
                const auto first = slots.begin() + quarter * 75;
                MV_CHECK(std::count(first, first + 75, 1) >= 23);
            }
        }
    }
    // A departing player frees the same slot after any number of autosaves.
    schedule.Release(deadlines[42] + 3 * schedule.Period());
    MV_CHECK(schedule.Reserve(5000) % 300 == deadlines[42] % 300);
}

MV_TEST("Short autosave periods balance multiple characters per tick without extending the deadline")
{
    AutosaveSchedule schedule(0.19, 20);
    MV_CHECK(schedule.Period() == 3);
    int slots[3]{};
    for (int i = 0; i < 12; ++i) {
        const auto deadline = schedule.Reserve(12);
        MV_CHECK(deadline >= 13 && deadline <= 15);
        ++slots[deadline % 3];
    }
    for (int load : slots) MV_CHECK(load == 4);
    AutosaveSchedule singleTick(0.01, 20);
    MV_CHECK(singleTick.Reserve(77) == 78);
}

MV_TEST("World monitoring separates slow ticks, network latency, backlog and save errors")
{
    WorldMetrics window;
    for (int i = 0; i < 100; ++i) window.Record(i < 4 ? 51 : 50, 50, i == 0 ? 20 : 0, 0);
    MV_CHECK(window.overruns == 4 && window.maxMs == 51 && window.dbPeak == 20);
    MV_CHECK(window.Alerts(50, 149) == "none");
    MV_CHECK(window.Alerts(50, 150) == "rtt");
    window.Record(100, 50, 1, 5);
    window.Record(1, 50, 0, 0);
    ++window.failed;
    MV_CHECK(window.Alerts(50, 150) == "tick,rtt,backlog,save");
    window = {};
    for (int i = 0; i < 100; ++i) window.Record(i < 5 ? 51 : 10, 50, 0, 0);
    MV_CHECK(window.Alerts(50, 0) == "tick");
    MV_CHECK(window.failed == 0 && window.oldestPeak == 0 && window.dbPeak == 0);
}
