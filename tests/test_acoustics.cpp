// C01–C03: acoustic acceptance checks (RT60 calibration, damping, dispersion).
// D01–D02: long-tail robustness and lifecycle failure handling.

#include <algorithm>

#include "Metrics.h"
#include "TestFramework.h"
#include "hyperspace/Presets.h"

using namespace hyperspace;

namespace {
metrics::IrMetrics irMetrics(const Parameters& p, double seconds, double fs = 48000.0)
{
    // Mono impulse (0.25); the decay analysis energy-averages the two output channels.
    const auto imp = hstest::impulse(static_cast<std::size_t>(seconds * fs));
    const auto a = hstest::render(p, imp, {}, fs, 512);
    return metrics::analyze(a.l, a.r, fs);
}
} // namespace

HS_TEST(C01, "Nominal RT60: T20 within +-20 % of the decay target (D >= 2, damping = dispersion = 0)")
{
    for (float decay : {1.0f, 4.0f, 10.0f})
        for (float d : {2.0f, 3.0f, 4.0f}) {
            Parameters p = hstest::neutralParams(d);
            p.decay = decay;
            const auto m = irMetrics(p, 2.0 * decay + 2.0);
            const double err = m.t20.rt60 / decay - 1.0;
            ctx.measure("D=" + std::to_string(static_cast<int>(d)) + " decay=" + std::to_string(static_cast<int>(decay)) +
                            " s: T20 [s] (r2=" + std::to_string(m.t20.r2).substr(0, 6) + ")",
                        m.t20.rt60, "target +-20 %");
            HS_CHECK(m.t20.available);
            HS_CHECK(std::fabs(err) <= 0.20);
        }
}

HS_TEST(C02, "Damping: HF-band T20 < LF-band T20; stronger damping shortens HF more")
{
    double prevRatio = 10;
    for (float damping : {0.0f, 35.0f, 70.0f}) {
        Parameters p = hstest::neutralParams(3.0f);
        p.damping = damping;
        const auto m = irMetrics(p, 10.0);
        const double lf = m.bands[0].t20.rt60, hf = m.bands[2].t20.rt60;
        ctx.measure("damping " + std::to_string(static_cast<int>(damping)) + "%: T20 250 Hz [s]", lf, "info");
        ctx.measure("damping " + std::to_string(static_cast<int>(damping)) + "%: T20 4 kHz [s]", hf, "< 250 Hz value if damping > 0");
        const double ratio = hf / lf;
        if (damping > 0) {
            HS_CHECK(m.bands[0].t20.available && m.bands[2].t20.available);
            HS_CHECK(hf < lf);
            HS_CHECK(ratio < prevRatio);
        }
        prevRatio = ratio;
    }
}

HS_TEST(C03, "Dispersion changes the time structure, not the energy balance")
{
    Parameters p0 = hstest::neutralParams(2.0f);
    Parameters p1 = p0;
    p1.dispersion = 80;
    const auto in = hstest::impulse(48000 * 6);
    const auto a = hstest::render(p0, in, {}, 48000.0, 512);
    const auto b = hstest::render(p1, in, {}, 48000.0, 512);
    double ea = 0, eb = 0, ed = 0;
    for (std::size_t i = 0; i < a.l.size(); ++i) {
        ea += a.l[i] * a.l[i];
        eb += b.l[i] * b.l[i];
        ed += (a.l[i] - b.l[i]) * (a.l[i] - b.l[i]);
    }
    const double relDiff = std::sqrt(ed / ea);
    const double energyDb = 10 * std::log10(eb / ea);
    ctx.measure("relative waveform difference dispersion 0 vs 80 %", relDiff, "> 0.5");
    ctx.measure("energy change dispersion 80 % vs 0 % [dB]", energyDb, "|x| <= 1.5 dB");
    HS_CHECK(relDiff > 0.5);
    HS_CHECK(std::fabs(energyDb) <= 1.5);
    const auto ma = metrics::analyze(a.l, a.r, 48000.0), mb = metrics::analyze(b.l, b.r, 48000.0);
    ctx.measure("T20 dispersion 0 % [s]", ma.t20.rt60, "info");
    ctx.measure("T20 dispersion 80 % [s]", mb.t20.rt60, "within 20 % of 4 s");
    HS_CHECK(std::fabs(mb.t20.rt60 / 4.0 - 1.0) <= 0.2);
}

HS_TEST(D01, "Maximum decay (60 s) at D=4, 120 s render after bounded input: no runaway")
{
    const double fs = 48000.0;
    Parameters p = hstest::neutralParams(4.0f);
    p.decay = 60; p.diffusion = 100; p.dispersion = 100; p.size = 100; p.wMotion = 100;
    std::vector<float> in(static_cast<std::size_t>(120 * fs), 0.0f);
    hstest::Rng rng(3);
    for (std::size_t i = 0; i < static_cast<std::size_t>(fs); ++i) in[i] = 0.25f * rng.next();
    HyperSpaceReverb rv;
    rv.setParameters(p);
    rv.prepare({fs, 512});
    const auto out = hstest::render(p, in, {}, fs, 512, &rv);
    auto segEnergy = [&](double t0, double t1) {
        double e = 0;
        for (auto i = static_cast<std::size_t>(t0 * fs); i < static_cast<std::size_t>(t1 * fs); ++i) e += out.l[i] * out.l[i] + out.r[i] * out.r[i];
        return e;
    };
    double pk = 0;
    bool finite = true;
    for (std::size_t i = 0; i < out.l.size(); ++i) {
        finite = finite && std::isfinite(out.l[i]) && std::isfinite(out.r[i]);
        pk = std::max(pk, static_cast<double>(std::max(std::fabs(out.l[i]), std::fabs(out.r[i]))));
    }
    const double e1 = segEnergy(2, 12), e2 = segEnergy(50, 60), e3 = segEnergy(110, 120);
    const double drop1 = 10 * std::log10(e1 / e2), drop2 = 10 * std::log10(e2 / e3);
    ctx.measure("peak |out| (input: 1 s noise, 0.25 peak)", pk, "info: wet gain calibration");
    ctx.measure("energy drop 2-12 s -> 50-60 s [dB] (expect ~48 dB for 60 s RT60)", drop1, "> 30 dB");
    ctx.measure("energy drop 50-60 s -> 110-120 s [dB]", drop2, "> 30 dB");
    HS_CHECK(finite);
    HS_CHECK(drop1 > 30.0 && drop2 > 30.0);
    HS_CHECK(rv.diagnostics().faults == 0);
}

HS_TEST(D02, "Lifecycle: unprepared passthrough, invalid prepare keeps object safe")
{
    HyperSpaceReverb rv;
    std::vector<float> in = {0.1f, -0.2f, 0.3f}, l(3), r(3);
    rv.process(in.data(), nullptr, l.data(), r.data(), 3);
    HS_CHECK(l == in && r == in);
    HS_CHECK(!rv.prepare({-48000.0, 512}));
    rv.process(in.data(), nullptr, l.data(), r.data(), 3);
    HS_CHECK(l == in);
    rv.reset(); // must be a harmless no-op when unprepared
    HS_CHECK(rv.prepare({48000.0, 512}));
    HS_CHECK(!rv.prepare({48000.0, HyperSpaceReverb::kMaxBlockSizeLimit + 1}));
    HS_CHECK(!rv.isPrepared());
    HS_CHECK(rv.prepare({192000.0, 2048}));
    HS_CHECK(HyperSpaceReverb::tailLengthSeconds() >= 120.0);
}

HS_TEST(C04, "Stereo: mono input L/R balance within 1.5 dB for D=1..4; width controls side energy")
{
    for (float d : {1.0f, 2.0f, 3.0f, 4.0f})
        for (float diffusion : {0.0f, 70.0f}) {
            Parameters p;
            p.dimension = d; p.diffusion = diffusion; p.mix = 100; p.preDelay = 0;
            const auto out = hstest::render(p, hstest::impulse(48000 * 12), {}, 48000.0, 512);
            const auto m = metrics::analyze(out.l, out.r, 48000.0);
            const double balanceDb = 10 * std::log10(m.energy[0] / m.energy[1]);
            ctx.measure("D=" + std::to_string(static_cast<int>(d)) + " diffusion " + std::to_string(static_cast<int>(diffusion)) +
                            "%: L/R energy [dB]",
                        balanceDb, "|x| <= 1.5 dB (project criterion, see DECISIONS D-07)");
            ctx.measure("   late interchannel correlation", m.lateCorrelation, "info");
            HS_CHECK(std::fabs(balanceDb) <= 1.5);
        }
    // Factory presets (mono impulse, 100 % wet) must be balanced as well.
    for (int i = 1; i < numFactoryPresets(); ++i) {
        Parameters p = factoryPreset(i).params;
        p.mix = 100;
        const auto out = hstest::render(p, hstest::impulse(48000 * 8), {}, 48000.0, 512);
        double el = 0, er = 0;
        for (std::size_t k = 0; k < out.l.size(); ++k) { el += out.l[k] * out.l[k]; er += out.r[k] * out.r[k]; }
        const double balanceDb = 10 * std::log10(el / er);
        ctx.measure(std::string("preset ") + factoryPreset(i).name + " (wet): L/R energy [dB]", balanceDb, "|x| <= 1.5 dB");
        HS_CHECK(std::fabs(balanceDb) <= 1.5);
    }
    // Width: 0 % -> no side energy; side energy grows monotonically with width.
    double prevSide = -1e9;
    for (float width : {0.0f, 50.0f, 100.0f}) {
        Parameters p;
        p.width = width; p.mix = 100;
        const auto out = hstest::render(p, hstest::impulse(48000 * 4), {}, 48000.0, 512);
        const auto m = metrics::analyze(out.l, out.r, 48000.0);
        ctx.measure("width " + std::to_string(static_cast<int>(width)) + "%: late side/mid [dB]", m.sideToMidDb, "increasing; -inf at 0 %");
        if (width == 0.0f) HS_CHECK(m.sideToMidDb <= -300.0);
        else HS_CHECK(m.sideToMidDb > prevSide);
        prevSide = m.sideToMidDb;
    }
}
