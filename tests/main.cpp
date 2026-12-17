// Test runner. Usage:
//   hyperspace_tests            run all tests
//   hyperspace_tests A01        run one test (CTest does this per ID)
//   hyperspace_tests --list
//   hyperspace_tests --check-registry ID...   verify every listed ID is implemented

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <new>
#include <set>

#include "TestFramework.h"

// ---- global allocation counter for A12 ----
namespace {
std::atomic<std::size_t> g_allocations{0};
}

void* operator new(std::size_t n)
{
    g_allocations.fetch_add(1, std::memory_order_relaxed);
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n)
{
    g_allocations.fetch_add(1, std::memory_order_relaxed);
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace hstest {

std::vector<TestCase>& registry()
{
    static std::vector<TestCase> r;
    return r;
}

std::size_t allocationCount() { return g_allocations.load(std::memory_order_relaxed); }

Stereo render(const hyperspace::Parameters& p, const std::vector<float>& inL, const std::vector<float>& inR,
              double fs, int block, hyperspace::HyperSpaceReverb* reuse)
{
    hyperspace::HyperSpaceReverb local;
    hyperspace::HyperSpaceReverb& rv = reuse ? *reuse : local;
    rv.setParameters(p);
    if (!reuse) rv.prepare({fs, static_cast<unsigned>(block)});
    Stereo out;
    out.l.resize(inL.size());
    out.r.resize(inL.size());
    for (std::size_t pos = 0; pos < inL.size(); pos += static_cast<std::size_t>(block)) {
        const auto n = static_cast<unsigned>(std::min<std::size_t>(static_cast<std::size_t>(block), inL.size() - pos));
        rv.setParameters(p);
        rv.process(inL.data() + pos, inR.empty() ? nullptr : inR.data() + pos, out.l.data() + pos, out.r.data() + pos, n);
    }
    return out;
}

std::vector<float> impulse(std::size_t n, float amp)
{
    std::vector<float> v(n, 0.0f);
    if (n) v[0] = amp;
    return v;
}

double maxAbsDiff(const std::vector<float>& a, const std::vector<float>& b)
{
    double m = a.size() == b.size() ? 0.0 : 1e30;
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) m = std::max(m, std::fabs(static_cast<double>(a[i]) - b[i]));
    return m;
}

hyperspace::Parameters neutralParams(float dimension)
{
    hyperspace::Parameters p;
    p.dimension = dimension;
    p.size = 50; p.decay = 4; p.dispersion = 0; p.diffusion = 0; p.damping = 0;
    p.mix = 100; p.preDelay = 0; p.output = 0; p.width = 100; p.wMotion = 0;
    return p;
}

} // namespace hstest

int main(int argc, char** argv)
{
    auto& reg = hstest::registry();
    if (argc >= 2 && std::strcmp(argv[1], "--list") == 0) {
        for (auto& t : reg) std::printf("%s  %s\n", t.id.c_str(), t.description.c_str());
        return 0;
    }
    if (argc >= 2 && std::strcmp(argv[1], "--check-registry") == 0) {
        std::set<std::string> ids;
        for (auto& t : reg) ids.insert(t.id);
        int missing = 0;
        for (int i = 2; i < argc; ++i)
            if (!ids.count(argv[i])) { std::printf("missing test %s\n", argv[i]); ++missing; }
        std::printf("%zu tests registered, %d missing\n", reg.size(), missing);
        return missing ? 1 : 0;
    }
    int failedTests = 0, run = 0;
    for (auto& t : reg) {
        if (argc >= 2 && t.id != argv[1]) continue;
        ++run;
        std::printf("[%s] %s\n", t.id.c_str(), t.description.c_str());
        hstest::Context ctx;
        t.fn(ctx);
        std::printf("[%s] %s (%d checks, %d failures)\n", t.id.c_str(), ctx.failures ? "FAILED" : "PASSED", ctx.checks, ctx.failures);
        if (ctx.failures || ctx.checks == 0) ++failedTests; // a test without checks is a failure
        std::fflush(stdout);
    }
    if (run == 0) { std::printf("no test matched '%s'\n", argc >= 2 ? argv[1] : ""); return 2; }
    std::printf("%d/%d tests passed\n", run - failedTests, run);
    return failedTests ? 1 : 0;
}
