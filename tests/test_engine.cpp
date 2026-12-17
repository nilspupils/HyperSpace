// A11 (lossless diagnostic network) and A12 (real-time allocation instrumentation).

#include <algorithm>

#include "TestFramework.h"
#include "hyperspace/FdnEngine.h"
#include "hyperspace/Presets.h"

using namespace hyperspace;

HS_TEST(A11, "Lossless diagnostic FDN: energy drift <= 0.5 % over 5 s at 48 kHz")
{
    // Test-only configuration: unit loop gains, h = 0 (damping bypassed), frozen lattices,
    // fixed delays, orthogonal rotations. Not reachable through the production API.
    const double fs = 48000.0;
    for (int stride : {1, 2})
        for (int mode = 0; mode < 2; ++mode) { // 0: static D = 4, 1: D varies every sample
            FdnEngine e;
            e.prepare(maxLineLengths(fs), stride);
            e.setLengthsAndClear(computeLineLengths(fs, 50.0, 50.0));
            hstest::Rng rng(42u + static_cast<unsigned>(stride * 10 + mode));
            for (int i = 0; i < kNumLines; ++i) {
                DelayLine& l = e.lineForTest(i);
                for (int n = 0; n < l.length(); ++n) l.data()[n] = rng.next() * 0.1f;
            }
            DispersionCoeffs disp;
            for (int i = 0; i < kNumLines; ++i)
                for (int k = 0; k < kDispersionStages; ++k)
                    disp.ap[i][k] = LatticeCoeff::make(HyperSpaceReverb::kDispersionCoeffsAt100[static_cast<std::size_t>(k)] * 0.8f);
            LoopGains unity;
            std::fill(std::begin(unity.g), std::end(unity.g), 1.0f);
            const DampingCoeffs noDamp{0.0f, 0.5f};
            const double e0 = e.stateEnergy();
            float taps[kNumLines];
            const int n = static_cast<int>(5.0 * fs);
            double worst = 0.0;
            for (int s = 0; s < n; ++s) {
                const float d = mode == 0 ? 4.0f : 2.5f + 1.5f * static_cast<float>(std::sin(s * 2e-4));
                e.process(0.0f, 0.0f, disp, unity, noDamp, AxisMixerCoeffs::fromCoupling(couplingForDimension(d)), taps);
                if (s % 4800 == 0 || s == n - 1) worst = std::max(worst, std::fabs(e.stateEnergy() - e0) / e0);
            }
            ctx.measure("stride " + std::to_string(stride) + (mode ? " varying D" : " static D=4") + " relative energy drift", worst, "<= 0.005");
            HS_CHECK(worst <= 0.005);
        }
}

HS_TEST(A12, "No heap allocation in process()/setParameters(), incl. retune and automation")
{
    HyperSpaceReverb rv;
    rv.prepare({48000.0, 2048});
    std::vector<float> in(2048), l(2048), r(2048);
    hstest::Rng rng(5);
    for (auto& v : in) v = 0.1f * rng.next();
    const std::size_t before = hstest::allocationCount();
    Parameters p;
    for (int blk = 0; blk < 600; ++blk) {
        // Automation every block: size and wSize faster than retuning, dimension sweep,
        // presets, W motion, pre-delay jumps, mixed block sizes and mono/stereo.
        if (blk % 50 == 0) p = factoryPreset((blk / 50) % numFactoryPresets()).params;
        p.size = static_cast<float>((blk * 37) % 101);
        p.wSize = static_cast<float>((blk * 53) % 101);
        p.dimension = 1.0f + 3.0f * static_cast<float>(blk % 40) / 39.0f;
        p.preDelay = static_cast<float>((blk * 13) % 200);
        p.wMotion = static_cast<float>(blk % 100);
        rv.setParameters(p);
        const unsigned n = 1u + static_cast<unsigned>((blk * 97) % 2048);
        rv.process(in.data(), (blk & 1) ? nullptr : in.data(), l.data(), r.data(), n);
    }
    const std::size_t allocs = hstest::allocationCount() - before;
    ctx.measure("heap allocations during 600 automated blocks", static_cast<double>(allocs), "== 0");
    ctx.measure("full retunes started", static_cast<double>(rv.diagnostics().retunes), "> 0 (retune path exercised)");
    HS_CHECK(allocs == 0);
    HS_CHECK(rv.diagnostics().retunes > 0);
}
