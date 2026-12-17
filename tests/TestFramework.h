#pragma once
// Minimal self-registering test harness. Each test has a fixed ID from TEST_PLAN.md and is
// run as a separate CTest case (`hyperspace_tests <ID>`). Checks are never compiled out.

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "hyperspace/HyperSpaceReverb.h"

namespace hstest {

struct Context {
    int failures = 0;
    int checks = 0;
    void check(bool ok, const char* expr, const char* file, int line, const std::string& msg = {})
    {
        ++checks;
        if (!ok) {
            ++failures;
            std::printf("  FAIL %s:%d: %s %s\n", file, line, expr, msg.c_str());
        }
    }
    /// Prints a measured value with its threshold (collected into TEST_RESULTS.md).
    void measure(const std::string& what, double value, const std::string& criterion)
    {
        std::printf("  measured %-58s = %-14.6g [%s]\n", what.c_str(), value, criterion.c_str());
    }
    void note(const std::string& s) { std::printf("  note %s\n", s.c_str()); }
};

struct TestCase {
    std::string id;
    std::string description;
    std::function<void(Context&)> fn;
};

std::vector<TestCase>& registry();

struct Registrar {
    Registrar(const char* id, const char* desc, void (*fn)(Context&)) { registry().push_back({id, desc, fn}); }
};

/// Heap allocation counter (operator new is replaced in main.cpp).
std::size_t allocationCount();

// ---- shared helpers ----
struct Stereo {
    std::vector<float> l, r;
};

/// Renders `input` (mono if inR empty) with fixed parameters and fixed block size.
Stereo render(const hyperspace::Parameters& p, const std::vector<float>& inL, const std::vector<float>& inR,
              double fs, int block, hyperspace::HyperSpaceReverb* reuse = nullptr);

std::vector<float> impulse(std::size_t n, float amp = 0.25f);

double maxAbsDiff(const std::vector<float>& a, const std::vector<float>& b);

/// Parameters with all colouring off (for acoustic measurements).
hyperspace::Parameters neutralParams(float dimension);

/// Deterministic xorshift32 uniform in [-1, 1].
struct Rng {
    unsigned state;
    explicit Rng(unsigned s) : state(s ? s : 1u) {}
    float next()
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return static_cast<float>(state) / 4294967295.0f * 2.0f - 1.0f;
    }
    float uniform(float lo, float hi) { return lo + (next() * 0.5f + 0.5f) * (hi - lo); }
};

} // namespace hstest

#define HS_CHECK(cond) ctx.check((cond), #cond, __FILE__, __LINE__)
#define HS_CHECK_MSG(cond, msg) ctx.check((cond), #cond, __FILE__, __LINE__, (msg))
#define HS_TEST(id, desc)                                                         \
    static void hs_test_##id(hstest::Context& ctx);                               \
    static hstest::Registrar hs_reg_##id(#id, desc, &hs_test_##id);               \
    static void hs_test_##id(hstest::Context& ctx)
