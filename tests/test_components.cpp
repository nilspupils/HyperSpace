// A01–A10: component-level mathematical tests (no JUCE).

#include <algorithm>
#include <complex>

#include "TestFramework.h"
#include "hyperspace/AllpassLattice.h"
#include "hyperspace/AxisMixer.h"
#include "hyperspace/DelayLine.h"
#include "hyperspace/LoopDamping.h"
#include "hyperspace/ParamSmoother.h"
#include "hyperspace/Parameters.h"
#include "hyperspace/StereoProjection.h"

using namespace hyperspace;
using hstest::Rng;

namespace {
constexpr double kPi = 3.14159265358979323846;

std::complex<double> dtft(const std::vector<double>& h, double w)
{
    std::complex<double> acc(0.0);
    for (std::size_t n = 0; n < h.size(); ++n) acc += h[n] * std::polar(1.0, -w * static_cast<double>(n));
    return acc;
}

void mixerMatrix(const AxisMixerCoeffs& c, double A[16][16])
{
    for (int j = 0; j < 16; ++j) {
        float v[16] = {};
        v[j] = 1.0f;
        mixAxes(v, c);
        for (int i = 0; i < 16; ++i) A[i][j] = v[i];
    }
}
} // namespace

HS_TEST(A01, "DelayLine: exact delay for lengths 1/2/max, wraparound, reset")
{
    DelayLine d;
    const int cap = 1000;
    d.allocate(cap);
    for (int len : {1, 2, 7, cap}) {
        d.setLength(len);
        d.clearAll();
        const int total = 3 * len + 5;
        bool ok = true;
        for (int n = 0; n < total; ++n) {
            const float y = d.read();
            const float expect = n >= len ? static_cast<float>(n - len + 1) : 0.0f;
            if (y != expect) ok = false;
            d.write(static_cast<float>(n + 1));
        }
        HS_CHECK_MSG(ok, "length " + std::to_string(len));
        HS_CHECK(d.length() == len);
        d.clearAll();
        bool zero = true;
        for (int n = 0; n < len + 3; ++n) { if (d.read() != 0.0f) zero = false; d.write(0.0f); }
        HS_CHECK_MSG(zero, "reset clears length " + std::to_string(len));
    }
    d.setLength(cap + 50);
    HS_CHECK(d.length() == cap);
    d.setLength(0);
    HS_CHECK(d.length() == 1);
    // incremental clearing
    d.setLength(100);
    for (int n = 0; n < 100; ++n) { d.read(); d.write(1.0f); }
    int pos = 0;
    while (pos < 100) pos = d.clearRange(pos, 7);
    HS_CHECK(d.energy() == 0.0);
}

HS_TEST(A02, "AxisMixer: A^T A = I for D grid and random D (float, <= 2e-6)")
{
    std::vector<float> ds = {1.0f, 1.01f, 1.25f, 1.5f, 1.99f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f};
    Rng rng(1234);
    for (int i = 0; i < 200; ++i) ds.push_back(rng.uniform(1.0f, 4.0f));
    double worst = 0.0;
    for (float d : ds) {
        double A[16][16];
        mixerMatrix(AxisMixerCoeffs::fromCoupling(couplingForDimension(d)), A);
        for (int i = 0; i < 16; ++i)
            for (int j = 0; j < 16; ++j) {
                double s = 0.0;
                for (int k = 0; k < 16; ++k) s += A[k][i] * A[k][j];
                worst = std::max(worst, std::fabs(s - (i == j ? 1.0 : 0.0)));
            }
    }
    ctx.measure("max |A^T A - I| over 210 dimensions", worst, "<= 2e-6");
    HS_CHECK(worst <= 2e-6);
    // D = 1: only X pairs coupled at 45 degrees, everything else identity.
    double A[16][16];
    mixerMatrix(AxisMixerCoeffs::fromCoupling(couplingForDimension(1.0f)), A);
    bool blockOk = true;
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j)
            if ((i ^ j) > 1 && A[i][j] != 0.0) blockOk = false;
    HS_CHECK_MSG(blockOk, "D=1 matrix couples only X pairs");
    HS_CHECK(std::fabs(A[0][1] - std::sqrt(0.5)) < 1e-7);
}

HS_TEST(A03, "AxisMixer: norm preservation with sample-varying D, per layer and full")
{
    Rng rng(99);
    double worstFull = 0.0, worstLayer = 0.0;
    for (int it = 0; it < 20000; ++it) {
        const float d = rng.uniform(1.0f, 4.0f);
        float v[16];
        double n0 = 0.0;
        for (float& x : v) { x = rng.next(); n0 += static_cast<double>(x) * x; }
        float w[16];
        std::copy(v, v + 16, w);
        mixAxes(w, AxisMixerCoeffs::fromCoupling(couplingForDimension(d)));
        double n1 = 0.0;
        for (float x : w) n1 += static_cast<double>(x) * x;
        worstFull = std::max(worstFull, std::fabs(n1 - n0) / n0);
        // single layer k
        const int k = it % 4;
        AxisCoupling g{{0, 0, 0, 0}};
        g.g[k] = rng.uniform(0.0f, 1.0f);
        std::copy(v, v + 16, w);
        mixAxes(w, AxisMixerCoeffs::fromCoupling(g));
        double n2 = 0.0;
        for (float x : w) n2 += static_cast<double>(x) * x;
        worstLayer = std::max(worstLayer, std::fabs(n2 - n0) / n0);
    }
    ctx.measure("max relative squared-norm error, full mixer", worstFull, "<= 1e-5");
    ctx.measure("max relative squared-norm error, single layer", worstLayer, "<= 1e-5");
    HS_CHECK(worstFull <= 1e-5);
    HS_CHECK(worstLayer <= 1e-5);
}

HS_TEST(A04, "Reachability: only 2/4/8 lines excited at D=1/2/3, all 16 at D=4")
{
    struct Case { float d; int reachable; };
    for (Case c : {Case{1.0f, 2}, Case{1.5f, 4}, Case{2.0f, 4}, Case{2.5f, 8}, Case{3.0f, 8}, Case{3.2f, 16}, Case{4.0f, 16}}) {
        Parameters p;
        p.dimension = c.d;
        p.dispersion = 50; p.diffusion = 70; p.damping = 35; p.mix = 100; p.wMotion = 60;
        HyperSpaceReverb rv;
        const auto in = hstest::impulse(48000 * 2);
        std::vector<float> inR(in.size(), 0.0f); // left-only: excites both M and S
        rv.setParameters(p);
        rv.prepare({48000.0, 256});
        auto out = hstest::render(p, in, inR, 48000.0, 256, &rv);
        const FdnEngine& e = rv.engine(rv.diagnostics().activeEngine);
        double maxUnreached = 0.0, minReached = 1e300;
        for (int i = 0; i < 16; ++i) {
            const double en = e.lineEnergy(i);
            if (i < c.reachable) minReached = std::min(minReached, en);
            else maxUnreached = std::max(maxUnreached, en);
        }
        ctx.measure("D=" + std::to_string(c.d) + " max energy of unreachable lines", maxUnreached, "<= 1e-12 (exact 0 expected)");
        ctx.measure("D=" + std::to_string(c.d) + " min energy of reachable lines", minReached, "> 0");
        HS_CHECK(maxUnreached <= 1e-12);
        HS_CHECK(minReached > 0.0);
    }
}

HS_TEST(A05, "AllpassLattice: static response equals (a+z^-m)/(1+a z^-m), |H| error <= 0.1 dB")
{
    const double fs = 48000.0;
    double worstDb = 0.0, worstComplex = 0.0;
    for (int m : {1, 2, 4})
        for (double a : {-0.95, -0.91, -0.5, 0.0, 0.3, 0.9}) {
            AllpassLattice ap;
            ap.setStride(m);
            const auto c = LatticeCoeff::make(static_cast<float>(a));
            std::vector<double> h(20000);
            for (std::size_t n = 0; n < h.size(); ++n) h[n] = ap.process(n == 0 ? 1.0f : 0.0f, c);
            for (int k = 0; k < 60; ++k) {
                const double f = 50.0 * std::pow(0.45 * fs / 50.0, k / 59.0);
                const double w = 2.0 * kPi * f / fs;
                const auto H = dtft(h, w);
                const auto z = std::polar(1.0, -w * m);
                const std::complex<double> ref = (static_cast<double>(c.a) + z) / (1.0 + static_cast<double>(c.a) * z);
                worstDb = std::max(worstDb, std::fabs(20.0 * std::log10(std::abs(H))));
                worstComplex = std::max(worstComplex, std::abs(H - ref));
            }
        }
    ctx.measure("max |20 log10 |H|| over 50 Hz..0.45 fs", worstDb, "<= 0.1 dB");
    ctx.measure("max |H - H_ref| (complex)", worstComplex, "<= 1e-4");
    HS_CHECK(worstDb <= 0.1);
    HS_CHECK(worstComplex <= 1e-4);
}

HS_TEST(A06, "AllpassLattice: energy identity with time-varying coefficient")
{
    Rng rng(7);
    double worst = 0.0;
    for (int m : {1, 2, 4}) {
        AllpassLattice ap;
        ap.setStride(m);
        for (int n = 0; n < 100000; ++n) {
            const float x = rng.next();
            const auto c = LatticeCoeff::make(rng.uniform(-0.95f, 0.95f));
            const double before = ap.energy() + static_cast<double>(x) * x;
            const float y = ap.process(x, c);
            const double after = ap.energy() + static_cast<double>(y) * y;
            worst = std::max(worst, std::fabs(after - before) / std::max(before, 1e-12));
        }
    }
    ctx.measure("max relative |x^2+s^2 - y^2-s'^2|", worst, "<= 1e-5");
    HS_CHECK(worst <= 1e-5);
}

HS_TEST(A07, "Allpass dispersion: group delay matches formula; negative a delays LF more than HF")
{
    const double fs = 48000.0;
    double worst = 0.0;
    for (int m : {1, 2})
        for (double a : {-0.91, -0.68, -0.5}) {
            AllpassLattice ap;
            ap.setStride(m);
            const auto c = LatticeCoeff::make(static_cast<float>(a));
            std::vector<double> h(20000);
            for (std::size_t n = 0; n < h.size(); ++n) h[n] = ap.process(n == 0 ? 1.0f : 0.0f, c);
            double lf = 0, hf = 0;
            for (double f : {100.0, 500.0, 1000.0, 4000.0, 10000.0}) {
                const double w = 2.0 * kPi * f / fs, dw = 1e-4;
                const double ph1 = std::arg(dtft(h, w - dw)), ph2 = std::arg(dtft(h, w + dw));
                double dph = ph2 - ph1;
                while (dph > kPi) dph -= 2 * kPi;
                while (dph < -kPi) dph += 2 * kPi;
                const double measured = -dph / (2 * dw);
                const double formula = AllpassLattice::groupDelay(c.a, m, w);
                worst = std::max(worst, std::fabs(measured - formula) / formula);
                if (f == 100.0) lf = measured;
                if (f == 10000.0) hf = measured;
            }
            HS_CHECK_MSG(lf > hf, "a=" + std::to_string(a));
        }
    ctx.measure("max relative group-delay error vs formula", worst, "<= 1e-3");
    HS_CHECK(worst <= 1e-3);
    // Cascade used at dispersion=100 % (48 kHz): report LF/HF group delay.
    double lf = 0, hf = 0;
    for (float a : HyperSpaceReverb::kDispersionCoeffsAt100) {
        lf += AllpassLattice::groupDelay(a, 1, 2 * kPi * 100 / fs);
        hf += AllpassLattice::groupDelay(a, 1, 2 * kPi * 8000 / fs);
    }
    ctx.measure("4-stage cascade @100% group delay at 100 Hz [ms]", lf / fs * 1000, "info");
    ctx.measure("4-stage cascade @100% group delay at 8 kHz [ms]", hf / fs * 1000, "info");
}

HS_TEST(A08, "LoopDamping: |H| <= g, DC gain = g, more damping -> lower HF gain")
{
    const double fs = 48000.0;
    const float g = 0.9f;
    double prevHf = 1e9;
    for (double damping : {0.0, 35.0, 70.0, 100.0}) {
        LoopDamping ld;
        const auto c = DampingCoeffs::make(damping, fs);
        std::vector<double> h(8192);
        for (std::size_t n = 0; n < h.size(); ++n) h[n] = ld.process(n == 0 ? 1.0f : 0.0f, g, c);
        double maxMag = 0;
        for (int k = 0; k <= 400; ++k) maxMag = std::max(maxMag, std::abs(dtft(h, kPi * k / 400.0)));
        const double dc = std::abs(dtft(h, 0.0));
        const double hf = std::abs(dtft(h, 2 * kPi * 10000.0 / fs));
        ctx.measure("damping " + std::to_string(static_cast<int>(damping)) + "% max |H|", maxMag, "<= g=0.9 + 1e-5");
        ctx.measure("damping " + std::to_string(static_cast<int>(damping)) + "% |H(10 kHz)|", hf, "decreasing");
        HS_CHECK(maxMag <= g + 1e-5);
        HS_CHECK(std::fabs(dc - g) <= 1e-5);
        if (damping > 0) HS_CHECK(hf < prevHf);
        prevHf = hf;
    }
}

HS_TEST(A09, "StereoProjection: normalised, cM.cS = 0, W weights vanish for D <= 3")
{
    double worstNorm = 0, worstDot = 0;
    for (float d : {1.0f, 1.3f, 2.0f, 2.7f, 3.0f, 3.01f, 3.5f, 4.0f})
        for (float wm : {0.0f, 0.5f, 1.0f})
            for (float lfo : {-1.0f, 0.0f, 0.7f, 1.0f}) {
                const auto p = StereoProjection::compute(couplingForDimension(d), wm, lfo);
                double nm = 0, ns = 0, dot = 0;
                for (int i = 0; i < 16; ++i) {
                    nm += static_cast<double>(p.cM[i]) * p.cM[i];
                    ns += static_cast<double>(p.cS[i]) * p.cS[i];
                    dot += static_cast<double>(p.cM[i]) * p.cS[i];
                }
                worstNorm = std::max({worstNorm, std::fabs(nm - 1), std::fabs(ns - 1)});
                worstDot = std::max(worstDot, std::fabs(dot));
                HS_CHECK(p.compensation >= 1.0f && p.compensation <= std::sqrt(8.0f) + 1e-6f);
                if (d == 1.0f) HS_CHECK(p.compensation == 1.0f);
                if (d == 4.0f) HS_CHECK(std::fabs(p.compensation - std::sqrt(8.0f)) < 1e-6f);
                if (d <= 3.0f)
                    for (int i = 8; i < 16; ++i) HS_CHECK(p.cM[i] == 0.0f && p.cS[i] == 0.0f);
                if (d <= 1.0f)
                    for (int i = 2; i < 16; ++i) HS_CHECK(p.cM[i] == 0.0f);
            }
    ctx.measure("max |norm^2 - 1|", worstNorm, "<= 1e-6");
    ctx.measure("max |cM . cS|", worstDot, "<= 1e-6");
    HS_CHECK(worstNorm <= 1e-6);
    HS_CHECK(worstDot <= 1e-6);
}

HS_TEST(A10, "Parameter sanitation and smoothing: NaN/Inf/range, exact endpoints, callback independence")
{
    const float nan = std::nanf(""), inf = INFINITY;
    for (int i = 0; i < kNumParams; ++i) {
        const auto id = static_cast<ParamId>(i);
        const auto& info = paramInfo(id);
        HS_CHECK(sanitizeParam(id, nan) == info.defaultValue);
        HS_CHECK(sanitizeParam(id, inf) == info.defaultValue);
        HS_CHECK(sanitizeParam(id, -inf) == info.defaultValue);
        HS_CHECK(sanitizeParam(id, info.maxValue + 1000.0f) == info.maxValue);
        HS_CHECK(sanitizeParam(id, info.minValue - 1000.0f) == info.minValue);
        HS_CHECK(sanitizeParam(id, info.minValue) == info.minValue);
        HS_CHECK(sanitizeParam(id, info.maxValue) == info.maxValue);
        HS_CHECK(paramIndexFromId(info.id) == i);
    }
    // Smoother: exact endpoint after the ramp, and skip(n) == n x next().
    LinearSmoother a, b;
    a.setRampSamples(4800); b.setRampSamples(4800);
    a.reset(0.2f); b.reset(0.2f);
    a.setTarget(0.7f); b.setTarget(0.7f);
    for (int i = 0; i < 4800; ++i) a.next();
    b.skip(4800);
    HS_CHECK(a.current() == 0.7f && b.current() == 0.7f && !a.isRamping());
    a.setTarget(0.7f); // same target: no new ramp
    HS_CHECK(!a.isRamping());

    // Invalid parameters through the reverb remain finite; setParameters call count is irrelevant.
    Parameters bad;
    bad.dimension = nan; bad.decay = -inf; bad.size = 1e9f; bad.mix = nan; bad.output = inf;
    HyperSpaceReverb rv;
    rv.prepare({48000.0, 512});
    rv.setParameters(bad);
    HS_CHECK(rv.parameters().dimension == 2.5f && rv.parameters().decay == 4.0f && rv.parameters().size == 100.0f);
    const auto in = hstest::impulse(48000);
    std::vector<float> l(in.size()), r(in.size());
    rv.process(in.data(), nullptr, l.data(), r.data(), static_cast<unsigned>(in.size()));
    bool finite = true;
    for (std::size_t i = 0; i < l.size(); ++i) finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]);
    HS_CHECK(finite);

    // Same targets delivered once vs. once per sample -> identical output.
    Parameters p; p.mix = 80; p.dimension = 3.3f;
    HyperSpaceReverb r1, r2;
    r1.prepare({48000.0, 4096}); r2.prepare({48000.0, 4096});
    Parameters p0; // defaults at prepare, then change -> smoothing ramps
    r1.setParameters(p0); r2.setParameters(p0); r1.reset(); r2.reset();
    std::vector<float> l1(in.size()), r1o(in.size()), l2(in.size()), r2o(in.size());
    r1.setParameters(p);
    r1.process(in.data(), nullptr, l1.data(), r1o.data(), static_cast<unsigned>(in.size()));
    for (std::size_t i = 0; i < in.size(); ++i) {
        r2.setParameters(p);
        r2.process(in.data() + i, nullptr, l2.data() + i, r2o.data() + i, 1);
    }
    ctx.measure("max |diff| 1 call vs 48000 calls", hstest::maxAbsDiff(l1, l2), "== 0");
    HS_CHECK(hstest::maxAbsDiff(l1, l2) == 0.0 && hstest::maxAbsDiff(r1o, r2o) == 0.0);
}
