#pragma once

#include <chrono>

namespace mv::profile {

using Clock = std::chrono::steady_clock;
void Start(Clock::time_point entry, double seconds);
bool Enabled();
void Mark(const char* name);
void Frame(const char* screen, int width, int height);
void BeginRender();
void EndRender();
bool Presented();
void ReleaseQueries();
bool Save();
double RouteSeconds();

// Constant labels only. Timings can overlap, including the map worker.
class Span {
public:
    explicit Span(const char* name);
    ~Span();
    void Finish();
    Span(const Span&) = delete;
    Span& operator=(const Span&) = delete;
private:
    const char* m_name;
    Clock::time_point m_start;
};

} // namespace mv::profile
