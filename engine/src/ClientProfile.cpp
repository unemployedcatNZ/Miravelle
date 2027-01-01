#include "miravelle/engine/ClientProfile.h"

#include <glad/glad.h>
#include <nlohmann/json.hpp>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace mv::profile {
namespace {

struct Query {
    GLuint id = 0;
    bool pending = false;
};

struct Capture {
    Clock::time_point entry, renderStart, lastSwap{}, routeStart{};
    double duration = 0;
    int width = 0, height = 0;
    std::string screen, previous;
    std::map<std::string, double, std::less<>> marks;
    std::mutex mutex;
    std::map<std::string, std::vector<double>> samples;
    std::array<Query, 8> queries{};
    Query* active = nullptr;
    bool complete = false;
    std::size_t skipped = 0;
};

std::unique_ptr<Capture> capture;

double Millis(Clock::duration d)
{
    return std::chrono::duration<double, std::milli>(d).count();
}

void Sample(const char* name, double ms)
{
    std::lock_guard lock(capture->mutex);
    auto& values = capture->samples[name];
    if (values.size() < 100000) values.push_back(ms);
}

void Collect(Query& q)
{
    GLuint64 nanos = 0;
    glGetQueryObjectui64v(q.id, GL_QUERY_RESULT, &nanos);
    Sample("gpu_render", static_cast<double>(nanos) / 1e6);
    q.pending = false;
}

} // namespace

void Start(Clock::time_point entry, double seconds)
{
    capture = std::make_unique<Capture>();
    capture->entry = entry;
    capture->duration = seconds;
}

bool Enabled() { return capture != nullptr; }

void Mark(const char* name)
{
    if (capture && !capture->marks.contains(name)) capture->marks.emplace(name, Millis(Clock::now() - capture->entry));
}

Span::Span(const char* name) : m_name(Enabled() ? name : nullptr)
{
    if (m_name) m_start = Clock::now();
}

Span::~Span() { Finish(); }

void Span::Finish()
{
    if (!m_name) return;
    Sample(m_name, Millis(Clock::now() - m_start));
    m_name = nullptr;
}

void Frame(const char* screen, int width, int height)
{
    if (!capture) return;
    capture->screen = screen;
    capture->width = width;
    capture->height = height;
}

void BeginRender()
{
    auto& c = *capture;
    c.renderStart = Clock::now();
    if (c.routeStart == Clock::time_point{}) return;
    // Poll older frames without synchronising the CPU with the graphics driver.
    for (auto& q : c.queries) {
        if (q.pending) {
            GLint ready = 0;
            glGetQueryObjectiv(q.id, GL_QUERY_RESULT_AVAILABLE, &ready);
            if (!ready) continue;
            Collect(q);
        }
        if (!q.id) glGenQueries(1, &q.id);
        c.active = &q;
        glBeginQuery(GL_TIME_ELAPSED, q.id);
        return;
    }
    ++c.skipped;
}

void EndRender()
{
    auto& c = *capture;
    if (c.active) {
        glEndQuery(GL_TIME_ELAPSED);
        c.active->pending = true;
        c.active = nullptr;
    }
    if (c.routeStart != Clock::time_point{}) Sample("render_thread", Millis(Clock::now() - c.renderStart));
}

bool Presented()
{
    auto& c = *capture;
    const auto now = Clock::now();
    const double elapsed = Millis(now - c.entry);
    c.marks.try_emplace("first_present", elapsed);
    if (c.previous != c.screen) {
        c.marks.try_emplace(c.screen + "_present", elapsed);
        c.previous = c.screen;
    }
    const bool menu = c.screen == "menu" || c.screen == "characters";
    const bool play = c.screen == "island" || c.screen == "mainland" || c.screen == "burned";
    if (play) c.marks.try_emplace("first_control", elapsed);
    if (c.routeStart == Clock::time_point{}) {
        if (play || (menu && c.duration > 0)) c.routeStart = now;
    } else {
        Sample("frame", Millis(now - c.lastSwap));
    }
    c.lastSwap = now;
    c.complete = c.duration > 0 && c.routeStart != Clock::time_point{} &&
        Millis(now - c.routeStart) >= c.duration * 1000;
    return c.complete;
}

double RouteSeconds()
{
    if (!capture || capture->routeStart == Clock::time_point{}) return 0;
    return Millis(Clock::now() - capture->routeStart) / 1000;
}

void ReleaseQueries()
{
    // Only wait for outstanding GPU results after the measured loop ends.
    for (auto& q : capture->queries) {
        if (q.pending) Collect(q);
        if (q.id) glDeleteQueries(1, &q.id);
    }
}

bool Save()
{
    if (!capture) return true;
    auto& c = *capture;
    nlohmann::json result = {{"version", 1}, {"marks_ms", c.marks}, {"complete", c.complete},
        {"width", c.width}, {"height", c.height}, {"skipped_gpu_queries", c.skipped}};
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS memory{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory))) result["peak_bytes"] = memory.PeakWorkingSetSize;
#endif
    for (auto& [name, values] : c.samples) {
        std::sort(values.begin(), values.end());
        const auto percentile = [&](std::size_t p) { return values[(values.size() * p - 1) / 100]; };
        double total = 0;
        for (const double value : values) total += value;
        result["samples_ms"][name] = {{"count", values.size()}, {"total", total}, {"max", values.back()},
            {"p50", percentile(50)}, {"p95", percentile(95)}, {"p99", percentile(99)},
            {"over_50", std::count_if(values.begin(), values.end(), [](double ms) { return ms > 50; })}};
    }
    std::ofstream output("client-profile.json");
    output << result.dump(2) << '\n';
    output.close();
    return output.good();
}

} // namespace mv::profile
