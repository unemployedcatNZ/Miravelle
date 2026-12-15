#include "TestFramework.h"

#include <cstdio>

namespace mv::test {

namespace {
int g_failures = 0;
}

std::vector<TestCase>& Registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

void ReportFailure(const char* file, int line, const std::string& message)
{
    ++g_failures;
    std::printf("    FAILED %s:%d: %s\n", file, line, message.c_str());
}

} // namespace mv::test

int main()
{
    using namespace mv::test;
    int failedTests = 0;
    for (const TestCase& test : Registry()) {
        const int before = g_failures;
        test.body();
        const bool ok = g_failures == before;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", test.name);
        if (!ok) ++failedTests;
    }
    std::printf("\n%zu tests, %d failed\n", Registry().size(), failedTests);
    return failedTests == 0 ? 0 : 1;
}
