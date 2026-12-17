// B01–B10: integration checks of the complete HyperSpaceReverb.

#include <algorithm>
#include <numeric>

#include "Metrics.h"
#include "TestFramework.h"
#include "hyperspace/Presets.h"

using namespace hyperspace;
using hstest::Rng;
using hstest::Stereo;

namespace {

bool allFinite(const Stereo& s)
{
    for (std::size_t i = 0; i < s.l.size(); ++i)
        if (!std::isfinite(s.l[i]) || !std::isfinite(s.r[i])) return false;
    return true;
}

double peak(const std::vector<float>& v)
{
    double p = 0;
    for (float x : v) p = std::max(p, static_cast<double>(std::fabs(x)));
    return p;
}

struct Event {
    std::size_t at;
    Parameters p;
};

/// Renders with parameter events at fixed sample indices; blocks are split at events.
Stereo renderEvents(const std::vector<Event>& events, const std::vector<float>& in, const std::vector<int>& blockPattern,
                    double fs = 48000.0, HyperSpaceReverb* inspect = nullptr)
{
    HyperSpaceReverb local;
    HyperSpaceReverb& rv = inspect ? *inspect : local;
    rv.setParameters(events.front().p);
    rv.prepare({fs, 4096});
    Stereo out;
    out.l.resize(in.size());
    out.r.resize(in.size());
    std::size_t pos = 0, ev = 0, bi = 0;
    while (pos < in.size()) {
        while (ev < events.size() && events[ev].at <= pos) rv.setParameters(events[ev++].p);
        std::size_t n = static_cast<std::size_t>(blockPattern[bi++ % blockPattern.size()]);
        n = std::min(n, in.size() - pos);
        if (ev < events.size()) n = std::min(n, events[ev].at - pos);
        rv.process(in.data() + pos, nullptr, out.l.data() + pos, out.r.data() + pos, static_cast<unsigned>(n));
        pos += n;
    }
    return out;
}

std::vector<float> noise(std::size_t n, float amp, unsigned seed)
{
    Rng rng(seed);
    std::vector<float> v(n);
    for (auto& x : v) x = amp * rng.next();
    return v;
}

} // namespace

HS_TEST(B01, "Silence after reset is exactly zero; extreme valid parameters stay finite")
{
    const std::size_t n = 48000 * 5;
    std::vector<float> zeros(n, 0.0f);
    Parameters p;
    p.mix = 100;
    const auto s = hstest::render(p, zeros, {}, 48000.0, 512);
    HS_CHECK(peak(s.l) == 0.0 && peak(s.r) == 0.0);
    // After an impulse, reset() must return to exact silence.
    HyperSpaceReverb rv;
    rv.setParameters(p);
    rv.prepare({48000.0, 512});
    hstest::render(p, hstest::impulse(48000), {}, 48000.0, 512, &rv);
    rv.reset();
    const auto s2 = hstest::render(p, zeros, {}, 48000.0, 512, &rv);
    HS_CHECK(peak(s2.l) == 0.0 && peak(s2.r) == 0.0);

    // Random corner combinations of all parameters.
    Rng rng(2024);
    double worstPeak = 0;
    bool finite = true;
    for (int c = 0; c < 40; ++c) {
        Parameters q;
        for (int i = 0; i < kNumParams; ++i) {
            const auto& info = paramInfo(i);
            q.set(static_cast<ParamId>(i), rng.next() > 0 ? info.maxValue : info.minValue);
        }
        const auto out = hstest::render(q, noise(48000, 0.25f, static_cast<unsigned>(c + 1)), {}, 48000.0, 256);
        finite = finite && allFinite(out);
        worstPeak = std::max({worstPeak, peak(out.l), peak(out.r)});
    }
    ctx.measure("max peak over 40 extreme corner settings (0.25 peak noise in)", worstPeak, "finite, info");
    HS_CHECK(finite);
}

HS_TEST(B02, "Deterministic renders are bit-identical")
{
    Parameters p = factoryPreset(findFactoryPreset("Tesseract Drift")).params;
    const auto in = noise(48000 * 3, 0.2f, 11);
    const auto a = hstest::render(p, in, {}, 48000.0, 333);
    const auto b = hstest::render(p, in, {}, 48000.0, 333);
    HS_CHECK(hstest::maxAbsDiff(a.l, b.l) == 0.0 && hstest::maxAbsDiff(a.r, b.r) == 0.0);
}

HS_TEST(B03, "Block-size invariance (fixed params and sample-indexed automation) <= 1e-5")
{
    const std::size_t n = 48000 * 4;
    auto in = noise(n, 0.1f, 3);
    in[0] = 0.25f;
    Parameters p0;
    p0.dimension = 3.4f; p0.wMotion = 50; p0.mix = 60;
    std::vector<Event> fixed = {{0, p0}};
    std::vector<Event> autom = {{0, p0}};
    Parameters p = p0;
    p.dimension = 1.0f; autom.push_back({9000, p});
    p.decay = 12; p.damping = 80; autom.push_back({23456, p});
    p.size = 80; autom.push_back({40000, p});           // triggers dual-engine retune
    p.dimension = 4.0f; p.dispersion = 90; autom.push_back({61111, p});
    p.wSize = 10; autom.push_back({90000, p});           // retune at D = 4
    p.preDelay = 150; p.width = 20; autom.push_back({120000, p});
    for (const auto* evs : {&fixed, &autom}) {
        const auto ref = renderEvents(*evs, in, {1});
        double worst = 0;
        for (int b : {17, 64, 127, 256, 511, 1024, 2048}) {
            const auto o = renderEvents(*evs, in, {b});
            worst = std::max({worst, hstest::maxAbsDiff(ref.l, o.l), hstest::maxAbsDiff(ref.r, o.r)});
        }
        const auto o = renderEvents(*evs, in, {1, 300, 7, 2048, 64, 999, 2, 513});
        worst = std::max({worst, hstest::maxAbsDiff(ref.l, o.l), hstest::maxAbsDiff(ref.r, o.r)});
        ctx.measure(std::string(evs == &fixed ? "fixed" : "automated") + " max |diff| vs block=1", worst, "<= 1e-5");
        HS_CHECK(worst <= 1e-5);
    }
}

HS_TEST(B04, "In-place, mono/dual-mono/antiphase, zero-size and oversize blocks, illegal input")
{
    Parameters p;
    p.mix = 70; p.dimension = 3.7f;
    const std::size_t n = 48000 * 2;
    const auto inL = noise(n, 0.2f, 21), inR = noise(n, 0.2f, 22);
    // in-place vs out-of-place
    const auto ref = hstest::render(p, inL, inR, 48000.0, 256);
    HyperSpaceReverb rv;
    rv.setParameters(p);
    rv.prepare({48000.0, 256});
    std::vector<float> l = inL, r = inR;
    for (std::size_t pos = 0; pos < n; pos += 256) {
        const auto m = static_cast<unsigned>(std::min<std::size_t>(256, n - pos));
        rv.process(l.data() + pos, r.data() + pos, l.data() + pos, r.data() + pos, m);
    }
    HS_CHECK(hstest::maxAbsDiff(ref.l, l) == 0.0 && hstest::maxAbsDiff(ref.r, r) == 0.0);
    // mono (inR == nullptr) equals dual mono
    const auto mono = hstest::render(p, inL, {}, 48000.0, 256);
    const auto dual = hstest::render(p, inL, inL, 48000.0, 256);
    HS_CHECK(hstest::maxAbsDiff(mono.l, dual.l) == 0.0 && hstest::maxAbsDiff(mono.r, dual.r) == 0.0);
    // antiphase: only the side signal is injected; wet output is non-zero and finite
    std::vector<float> neg(n);
    for (std::size_t i = 0; i < n; ++i) neg[i] = -inL[i];
    Parameters wet = p;
    wet.mix = 100;
    const auto anti = hstest::render(wet, inL, neg, 48000.0, 256);
    HS_CHECK(allFinite(anti) && peak(anti.l) > 1e-3);
    // zero-size block and null outputs are no-ops; oversize block (> maxBlockSize) works
    HyperSpaceReverb z;
    z.setParameters(p);
    z.prepare({48000.0, 64});
    float dummy = 1.0f;
    z.process(&dummy, nullptr, &dummy, &dummy, 0);
    z.process(&dummy, nullptr, nullptr, nullptr, 1);
    HS_CHECK(dummy == 1.0f);
    const auto big = hstest::render(p, inL, inR, 48000.0, 256);
    HyperSpaceReverb o;
    o.setParameters(p);
    o.prepare({48000.0, 64});
    std::vector<float> ol(n), orr(n);
    o.process(inL.data(), inR.data(), ol.data(), orr.data(), static_cast<unsigned>(n)); // one call of 96000 frames
    HS_CHECK(hstest::maxAbsDiff(big.l, ol) == 0.0);
    // NaN / Inf / denormal input is sanitised; no fault, finite output
    std::vector<float> badIn = inL;
    badIn[100] = std::nanf(""); badIn[200] = INFINITY; badIn[300] = -INFINITY; badIn[400] = 1e-42f;
    HyperSpaceReverb b;
    b.setParameters(p);
    b.prepare({48000.0, 256});
    const auto bad = hstest::render(p, badIn, {}, 48000.0, 256, &b);
    HS_CHECK(allFinite(bad));
    HS_CHECK(b.diagnostics().faults == 0);
}

HS_TEST(B05, "Dry endpoint exact, wet endpoint has no dry feed-through, width 0 -> L == R")
{
    const std::size_t n = 48000;
    const auto inL = noise(n, 0.5f, 31), inR = noise(n, 0.5f, 32);
    Parameters p;
    p.mix = 0; p.output = 0;
    const auto dry = hstest::render(p, inL, inR, 48000.0, 512);
    const double dryErr = std::max(hstest::maxAbsDiff(dry.l, inL), hstest::maxAbsDiff(dry.r, inR));
    ctx.measure("mix=0 max |out - in|", dryErr, "<= 1e-6");
    HS_CHECK(dryErr <= 1e-6);
    // Smoothed arrival at the endpoint: start at mix 35 and move to 0.
    HyperSpaceReverb rv;
    rv.setParameters(Parameters{});
    rv.prepare({48000.0, 512});
    const auto ramped = hstest::render(p, inL, inR, 48000.0, 512, &rv);
    double tailErr = 0;
    for (std::size_t i = 4800; i < n; ++i) tailErr = std::max(tailErr, static_cast<double>(std::fabs(ramped.l[i] - inL[i])));
    ctx.measure("mix 35->0 after 100 ms max |out - in|", tailErr, "<= 1e-6");
    HS_CHECK(tailErr <= 1e-6);

    Parameters w = hstest::neutralParams(4.0f);
    w.diffusion = 70; w.dispersion = 50;
    const auto wet = hstest::render(w, inL, inR, 48000.0, 512);
    HyperSpaceReverb probe;
    probe.setParameters(w);
    probe.prepare({48000.0, 512});
    const auto len = probe.activeLineLengths();
    const int first = std::min(len[0], len[1]);
    double early = 0;
    for (int i = 0; i < first; ++i) early = std::max({early, static_cast<double>(std::fabs(wet.l[static_cast<std::size_t>(i)])), static_cast<double>(std::fabs(wet.r[static_cast<std::size_t>(i)]))});
    ctx.measure("mix=100 max |out| before first loop delay (" + std::to_string(first) + " samples)", early, "== 0");
    HS_CHECK(early == 0.0);
    HS_CHECK(peak(wet.l) > 1e-3);
    w.width = 0;
    const auto narrow = hstest::render(w, inL, inR, 48000.0, 512);
    HS_CHECK(hstest::maxAbsDiff(narrow.l, narrow.r) == 0.0);
}

HS_TEST(B06, "Reset/prepare to a new sample rate: no stale samples; invalid specs rejected")
{
    Parameters p;
    p.mix = 100; p.decay = 30;
    HyperSpaceReverb rv;
    rv.setParameters(p);
    HS_CHECK(rv.prepare({48000.0, 512}));
    hstest::render(p, hstest::impulse(48000), {}, 48000.0, 512, &rv);
    HS_CHECK(rv.prepare({96000.0, 1024}));
    std::vector<float> zeros(96000, 0.0f);
    const auto s = hstest::render(p, zeros, {}, 96000.0, 1024, &rv);
    HS_CHECK(peak(s.l) == 0.0 && peak(s.r) == 0.0);
    const auto t = hstest::render(p, hstest::impulse(96000 * 2), {}, 96000.0, 1024, &rv);
    HS_CHECK(allFinite(t) && peak(t.l) > 0.0);
    HS_CHECK(rv.allpassStride() == 2);
    HS_CHECK(!rv.prepare({0.0, 512}));
    HS_CHECK(!rv.isPrepared());
    HS_CHECK(!rv.prepare({std::nan(""), 512}));
    HS_CHECK(!rv.prepare({1.0e6, 512}));
    HS_CHECK(!rv.prepare({48000.0, 0}));
    HS_CHECK(rv.prepare({44100.0, 1}));
}

HS_TEST(B07, "120 s extreme automation stress at 48 kHz (impulses, noise, sine)")
{
    const double fs = 48000.0;
    const std::size_t n = static_cast<std::size_t>(120 * fs);
    std::vector<float> in(n);
    Rng rng(777);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        in[i] = 0.01f * rng.next() + 0.05f * static_cast<float>(std::sin(2 * 3.14159265358979 * 440 * t));
        if (i % 96000 == 0) in[i] += 0.25f;
    }
    // Control render: fixed default parameters.
    Parameters base;
    base.mix = 50;
    std::vector<Event> control = {{0, base}};
    // Automation: every 2400 samples (50 ms) — faster than the >= 300 ms retune cycle.
    std::vector<Event> evs = {{0, base}};
    Parameters p = base;
    for (std::size_t at = 2400, k = 0; at < n; at += 2400, ++k) {
        const int phase = static_cast<int>((at / 480000) % 4); // 10 s segments
        if (phase == 0) p.dimension = 1.0f + 3.0f * static_cast<float>(k % 40) / 39.0f;   // ramps
        else if (phase == 1) p.dimension = (k % 2) ? 4.0f : 1.0f;                        // alternating endpoints
        else p.dimension = rng.uniform(1.0f, 4.0f);
        p.size = rng.uniform(0, 100);
        p.wSize = rng.uniform(0, 100);
        p.damping = rng.uniform(0, 100);
        p.dispersion = rng.uniform(0, 100);
        p.decay = std::exp(rng.uniform(std::log(0.2f), std::log(60.0f)));
        p.mix = rng.uniform(0, 100);
        p.wMotion = rng.uniform(0, 100);
        p.diffusion = rng.uniform(0, 100);
        p.preDelay = rng.uniform(0, 200);
        p.width = rng.uniform(0, 100);
        evs.push_back({at, p});
    }
    const std::size_t allocBefore = hstest::allocationCount();
    HyperSpaceReverb rv;
    const auto out = renderEvents(evs, in, {256}, fs, &rv);
    const std::size_t allocs = hstest::allocationCount() - allocBefore;
    const auto ref = renderEvents(control, in, {256}, fs);
    HS_CHECK(allFinite(out));
    HS_CHECK(rv.diagnostics().faults == 0);
    ctx.measure("allocations incl. prepare() and output buffers of the render helper", static_cast<double>(allocs), "info; process() itself is covered by A12 (== 0)");
    // Transient analysis: largest first differences vs. the control render.
    auto maxStep = [](const std::vector<float>& v) {
        double m = 0;
        for (std::size_t i = 1; i < v.size(); ++i) m = std::max(m, static_cast<double>(std::fabs(v[i] - v[i - 1])));
        return m;
    };
    const double stepOut = std::max(maxStep(out.l), maxStep(out.r));
    const double stepRef = std::max(maxStep(ref.l), maxStep(ref.r));
    const double pk = std::max(peak(out.l), peak(out.r));
    ctx.measure("stress: peak |out|", pk, "< 2.0 (input peak 0.31)");
    ctx.measure("stress: max |y[n]-y[n-1]|", stepOut, "info");
    ctx.measure("control: max |y[n]-y[n-1]|", stepRef, "info");
    ctx.measure("full retunes", static_cast<double>(rv.diagnostics().retunes), "info");
    ctx.measure("in-place W re-initialisations", static_cast<double>(rv.diagnostics().wReinits), "info");
    HS_CHECK(pk < 2.0);
    HS_CHECK(stepOut <= 2.0 * stepRef + 0.05);
}

HS_TEST(B08, "W isolation: W Size/Motion inert at D <= 3; W Motion changes output only at D > 3")
{
    const std::size_t n = 48000 * 3;
    const auto in = noise(n, 0.2f, 41);
    for (float d : {1.0f, 2.0f, 2.6f, 3.0f}) {
        Parameters a = hstest::neutralParams(d);
        a.dispersion = 40; a.damping = 30; a.diffusion = 60;
        Parameters b = a;
        b.wSize = 100; b.wMotion = 100;
        Parameters c = a;
        c.wSize = 0; c.wMotion = 37;
        const auto oa = hstest::render(a, in, {}, 48000.0, 256);
        const auto ob = hstest::render(b, in, {}, 48000.0, 256);
        const auto oc = hstest::render(c, in, {}, 48000.0, 256);
        const double diff = std::max({hstest::maxAbsDiff(oa.l, ob.l), hstest::maxAbsDiff(oa.r, ob.r), hstest::maxAbsDiff(oa.l, oc.l)});
        ctx.measure("D=" + std::to_string(d) + " static: max |diff| across W Size/Motion", diff, "<= 1e-6");
        HS_CHECK(diff <= 1e-6);
        // Live wSize automation at D <= 3 must not crossfade the reachable network.
        std::vector<Event> evs = {{0, a}};
        Parameters live = a;
        for (std::size_t at = 4800; at < n; at += 4800) { live.wSize = static_cast<float>((at / 4800 * 29) % 101); evs.push_back({at, live}); }
        HyperSpaceReverb rv;
        const auto ol = renderEvents(evs, in, {256}, 48000.0, &rv);
        const double liveDiff = std::max(hstest::maxAbsDiff(oa.l, ol.l), hstest::maxAbsDiff(oa.r, ol.r));
        ctx.measure("D=" + std::to_string(d) + " live wSize automation max |diff|", liveDiff, "<= 1e-6");
        HS_CHECK(liveDiff <= 1e-6);
        HS_CHECK(rv.diagnostics().retunes == 0);
        HS_CHECK(rv.diagnostics().wReinits > 0);
    }
    // D = 4: W Motion changes output, but not the internal FDN state.
    Parameters a = hstest::neutralParams(4.0f);
    Parameters b = a;
    b.wMotion = 100;
    HyperSpaceReverb ra, rb;
    ra.setParameters(a); ra.prepare({48000.0, 256});
    rb.setParameters(b); rb.prepare({48000.0, 256});
    const auto oa = hstest::render(a, in, {}, 48000.0, 256, &ra);
    const auto ob = hstest::render(b, in, {}, 48000.0, 256, &rb);
    const double outDiff = hstest::maxAbsDiff(oa.l, ob.l);
    ctx.measure("D=4 W Motion 0 vs 100 output max |diff|", outDiff, "> 1e-4");
    HS_CHECK(outDiff > 1e-4);
    bool sameState = true;
    for (int i = 0; i < kNumLines; ++i)
        sameState = sameState && ra.engine(0).lineEnergy(i) == rb.engine(0).lineEnergy(i);
    HS_CHECK_MSG(sameState, "W motion must not alter FDN state");
}

HS_TEST(B09, "Shrink 4 -> 1 and expand 1 -> 4 under sustained sound: no bursts, stale energy decays")
{
    const double fs = 48000.0;
    const std::size_t n = static_cast<std::size_t>(40 * fs);
    std::vector<float> in(n, 0.0f);
    Rng rng(91);
    for (std::size_t i = 0; i < static_cast<std::size_t>(25 * fs); ++i) in[i] = 0.1f * rng.next();
    Parameters p = hstest::neutralParams(4.0f);
    p.diffusion = 70; p.damping = 30; p.dispersion = 30;
    std::vector<Event> evs = {{0, p}};
    for (int k = 1; k <= 4; ++k) { // 4 -> 1 -> 4 -> 1 -> 4 every 5 s
        p.dimension = (k % 2) ? 1.0f : 4.0f;
        evs.push_back({static_cast<std::size_t>(k * 5 * fs), p});
    }
    p.dimension = 1.0f;
    evs.push_back({static_cast<std::size_t>(25 * fs), p}); // shrink, input stops: observe stale energy
    HyperSpaceReverb rv;
    const auto out = renderEvents(evs, in, {512}, fs, &rv);
    // 10 ms RMS envelope; compare the maximum around transitions with steady-state levels.
    const std::size_t w = 480;
    auto rmsAt = [&](std::size_t start) {
        double s = 0;
        for (std::size_t i = start; i < start + w; ++i) s += 0.5 * (out.l[i] * out.l[i] + out.r[i] * out.r[i]);
        return std::sqrt(s / static_cast<double>(w));
    };
    double steady = 0, transient = 0;
    for (std::size_t st = static_cast<std::size_t>(3 * fs); st + w < static_cast<std::size_t>(25 * fs); st += w) {
        const double t = static_cast<double>(st) / fs;
        const double sinceSwitch = std::fmod(t, 5.0);
        const double r = rmsAt(st);
        if (sinceSwitch > 3.5) steady = std::max(steady, r);
        else if (sinceSwitch < 1.0) transient = std::max(transient, r);
    }
    ctx.measure("steady-state max 10 ms RMS", steady, "info");
    ctx.measure("max 10 ms RMS within 1 s after a dimension switch", transient, "<= 2 x steady (+6 dB)");
    HS_CHECK(transient <= 2.0 * steady);
    HS_CHECK(rv.diagnostics().faults == 0);
    // Stale, now-isolated lines (2..15) must decay after shrinking to D = 1 (decay = 4 s).
    double stale = 0;
    for (int i = 2; i < kNumLines; ++i) stale += rv.engine(rv.diagnostics().activeEngine).lineEnergy(i);
    ctx.measure("energy in isolated lines 15 s after final shrink", stale, "<= 1e-12 (decayed > 100 dB)");
    HS_CHECK(stale <= 1e-12);
}

HS_TEST(B10, "Sample-rate matrix 44.1/48/96/192 kHz: time scaling of delays, pre-delay, decay")
{
    double t20At48 = 0;
    for (double fs : {48000.0, 44100.0, 96000.0, 192000.0}) {
        for (int extreme = 0; extreme < 2; ++extreme) {
            Parameters p = hstest::neutralParams(3.0f);
            p.preDelay = 100;
            if (extreme) { p.size = 100; p.wSize = 100; p.decay = 2; p.dimension = 4; p.dispersion = 100; p.damping = 100; }
            HyperSpaceReverb rv;
            rv.setParameters(p);
            HS_CHECK(rv.prepare({fs, 512}));
            const LineLengths len = rv.activeLineLengths();
            const LineLengths ref = computeLineLengths(48000.0, p.size, p.wSize);
            double worstMs = 0;
            for (int i = 0; i < kNumLines; ++i)
                worstMs = std::max(worstMs, std::fabs(len[static_cast<std::size_t>(i)] / fs - ref[static_cast<std::size_t>(i)] / 48000.0) * 1000.0);
            HS_CHECK(worstMs <= 1000.0 / fs + 1000.0 / 48000.0 + 1e-9);
            const auto out = hstest::render(p, hstest::impulse(static_cast<std::size_t>(fs * (extreme ? 6 : 12))), {}, fs, 512, &rv);
            HS_CHECK(allFinite(out));
            std::size_t first = 0;
            while (first < out.l.size() && out.l[first] == 0.0f && out.r[first] == 0.0f) ++first;
            const double arrivalMs = static_cast<double>(first) / fs * 1000.0;
            // Mono impulse enters vertices 0 and 1 (M0 < M1). At dispersion 0 each lattice stage is a pure
            // delay of `stride` samples (accounted baseline), otherwise it has direct feed.
            const int apDelay = p.dispersion == 0 ? kDispersionStages * rv.allpassStride() : 0;
            const double expectMs = static_cast<double>(std::lround(100.0 * fs / 1000.0) + len[0] + apDelay) / fs * 1000.0;
            ctx.measure("fs=" + std::to_string(static_cast<int>(fs)) + (extreme ? " extreme" : " default") + " first wet arrival [ms]", arrivalMs, "pre-delay + M0 (+ lattice baseline)");
            HS_CHECK(std::fabs(arrivalMs - expectMs) <= 1000.0 / fs + 1e-9);
            if (!extreme) {
                const auto m = metrics::analyze(out.l, out.r, fs);
                ctx.measure("fs=" + std::to_string(static_cast<int>(fs)) + " T20 [s] (target 4 s)", m.t20.rt60, "within 10 % of 48 kHz value");
                if (fs == 48000.0) t20At48 = m.t20.rt60;
                else HS_CHECK(m.t20.available && std::fabs(m.t20.rt60 - t20At48) <= 0.1 * t20At48);
            }
        }
    }
}
