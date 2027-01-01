#include "TestFramework.h"

#include "miravelle/shared/game/Content.h"

#include <cstdio>
#include <string_view>

#ifdef _MSC_VER
#include <crtdbg.h>
#include <cstdlib>
#endif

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

int RunLoopbackCheck();
int RunDatabaseOutages(bool recover, bool queueCrash = false);
int RunShutdownPlayers(const char* port, const char* scenario);
int RunBackupCheck(std::string_view mode);

int main(int argc, char** argv)
{
    using namespace mv::test;
    std::setvbuf(stdout, nullptr, _IONBF, 0); // so a crash or a hang shows which test it was in
#ifdef _MSC_VER
    // A failed assertion is printed and ends the run, rather than waiting behind a dialog for somebody to click it.
    for (const int kind : {_CRT_ASSERT, _CRT_ERROR}) {
        _CrtSetReportMode(kind, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);
    }
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    std::vector<std::string> errors;
    if (!mv::game::LoadContent(MV_DATA_DIR, errors)) {
        for (const std::string& e : errors) std::printf("  %s\n", e.c_str());
        std::printf("The quest files have problems; tests can't run\n");
        return 1;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--loopback") return RunLoopbackCheck();
    if (argc == 4 && std::string_view(argv[1]) == "--shutdown-players") return RunShutdownPlayers(argv[2], argv[3]);
    if (argc == 2 && std::string_view(argv[1]) == "--queue-crash") return RunDatabaseOutages(false, true);
    if (argc == 2 && std::string_view(argv[1]) == "--outages") return RunDatabaseOutages(false);
    if (argc == 2 && std::string_view(argv[1]) == "--recover") return RunDatabaseOutages(true);
    if (argc == 2) {
        const std::string_view mode(argv[1]);
        if (mode == "--backup-seed" || mode == "--backup-check" || mode == "--restore-check") return RunBackupCheck(mode);
    }
    // --only <text>: just the tests with that in their name, while working on something.
    const std::string_view only = argc == 3 && std::string_view(argv[1]) == "--only" ? argv[2] : "";
    int ran = 0, failedTests = 0, skipped = 0;
    for (const TestCase& test : Registry()) {
        if (std::string_view(test.name).find(only) == std::string_view::npos) continue;
        ++ran;
        const int before = g_failures;
        try {
            test.body();
        } catch (const Skip&) {
            std::printf("[SKIP] %s\n", test.name);
            ++skipped;
            continue;
        }
        const bool ok = g_failures == before;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", test.name);
        if (!ok) ++failedTests;
    }
    std::printf("\n%d tests, %d failed, %d skipped\n", ran, failedTests, skipped);
    if (skipped && argc == 2 && std::string_view(argv[1]) == "--require-all") {
        std::printf("The isolated test run requires every test to execute. Check the [SKIP] lines above.\n");
        return 1;
    }
    return failedTests == 0 ? 0 : 1;
}
