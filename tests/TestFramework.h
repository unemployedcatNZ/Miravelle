#pragma once

// A deliberately tiny test framework: register tests with MV_TEST, check with MV_CHECK.
// Enough for now; we can switch to a full framework if the test suite grows.

#include <functional>
#include <string>
#include <vector>

namespace mv::test {

struct TestCase {
    const char* name;
    std::function<void()> body;
};

std::vector<TestCase>& Registry();
struct Skip {};
void ReportFailure(const char* file, int line, const std::string& message);

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { Registry().push_back({name, std::move(body)}); }
};

} // namespace mv::test

#define MV_TEST_CONCAT2(a, b) a##b
#define MV_TEST_CONCAT(a, b) MV_TEST_CONCAT2(a, b)

#define MV_TEST(name)                                                                                   \
    static void MV_TEST_CONCAT(TestBody_, __LINE__)();                                                  \
    static ::mv::test::Registrar MV_TEST_CONCAT(registrar_, __LINE__)(name, &MV_TEST_CONCAT(TestBody_, __LINE__)); \
    static void MV_TEST_CONCAT(TestBody_, __LINE__)()

#define MV_CHECK(condition)                                                    \
    do {                                                                       \
        if (!(condition)) ::mv::test::ReportFailure(__FILE__, __LINE__, #condition); \
    } while (false)
