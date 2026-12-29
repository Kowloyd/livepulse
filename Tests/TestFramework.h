#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct TestCase { std::string name; std::function<void()> run; };
inline std::vector<TestCase>& testCases() { static std::vector<TestCase> t; return t; }
inline int& failures() { static int n = 0; return n; }
struct TestRegistrar { TestRegistrar (const char* n, std::function<void()> f) { testCases().push_back ({ n, std::move (f) }); } };

#define LP_CONCAT2(a, b) a##b
#define LP_CONCAT(a, b) LP_CONCAT2 (a, b)
#define TEST(name) \
    static void LP_CONCAT (testFn, __LINE__)(); \
    static TestRegistrar LP_CONCAT (testReg, __LINE__) (name, LP_CONCAT (testFn, __LINE__)); \
    static void LP_CONCAT (testFn, __LINE__)()
#define CHECK(cond) \
    do { if (! (cond)) { ++failures(); std::printf ("      FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (false)
#define CHECK_NEAR(a, b, tol) \
    do { const double va = double (a), vb = double (b); \
         if (! (std::abs (va - vb) <= double (tol))) { ++failures(); \
             std::printf ("      FAILED %s:%d: %s = %.6g, expected %.6g +/- %.3g\n", __FILE__, __LINE__, #a, va, vb, double (tol)); } } while (false)

inline int runAllTests()
{
    int failedCases = 0;
    for (auto& t : testCases())
    {
        const int before = failures();
        t.run();
        const bool ok = failures() == before;
        failedCases += ok ? 0 : 1;
        std::printf ("[%s] %s\n", ok ? " OK " : "FAIL", t.name.c_str());
    }
    std::printf ("\n%d of %d test cases passed\n", int (testCases().size()) - failedCases, int (testCases().size()));
    return failedCases == 0 ? 0 : 1;
}
