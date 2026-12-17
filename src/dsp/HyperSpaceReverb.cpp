#include "hyperspace/HyperSpaceReverb.h"

#include <cmath>

#if defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#include <xmmintrin.h>
#define HYPERSPACE_HAS_SSE_FTZ 1
#endif

namespace hyperspace {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kLn10 = 2.30258509299404568402;
constexpr float kInvSqrt2 = 0.70710678118654752440f;

/// Sets flush-to-zero / denormals-are-zero for the scope of process() and restores the
/// previous mode afterwards (x86 SSE only; other platforms rely on the host).
class ScopedFlushDenormals {
public:
    ScopedFlushDenormals() noexcept
    {
#if HYPERSPACE_HAS_SSE_FTZ
        saved_ = _mm_getcsr();
        _mm_setcsr(saved_ | 0x8040u); // FTZ (bit 15) | DAZ (bit 6)
#endif
    }
    ~ScopedFlushDenormals()
    {
#if HYPERSPACE_HAS_SSE_FTZ
        _mm_setcsr(saved_);
#endif
    }
    ScopedFlushDenormals(const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator=(const ScopedFlushDenormals&) = delete;

private:
#if HYPERSPACE_HAS_SSE_FTZ
    unsigned int saved_ = 0;
#endif
};

int msToSamples(double ms, double fs) noexcept { return static_cast<int>(std::lround(ms * fs / 1000.0)); }

/// Deterministic per-vertex variation of the dispersion coefficients in [0.97, 1.03].
float vertexVariation(int vertex, int stage) noexcept
{
    const int r = (vertex * 7 + stage * 3) % 5; // 0..4
    return 1.0f + 0.015f * static_cast<float>(r - 2);
}

bool sameLengths(const LineLengths& a, const LineLengths& b, std::uint16_t mask) noexcept
{
    for (int i = 0; i < kNumLines; ++i)
        if ((mask & (1u << i)) && a[static_cast<std::size_t>(i)] != b[static_cast<std::size_t>(i)]) return false;
    return true;
}

} // namespace

bool HyperSpaceReverb::prepare(const PrepareSpec& spec)
{
    prepared_ = false;
    if (!(spec.sampleRate >= kMinSampleRate && spec.sampleRate <= kMaxSampleRate)) return false;
    if (spec.maxBlockSize < 1 || spec.maxBlockSize > kMaxBlockSizeLimit) return false;

    sampleRate_ = spec.sampleRate;
    // Multi-sample lattice stride keeps the dispersion shape constant in seconds at
    // 2x/4x rates (exact at 96/192 kHz relative to 48 kHz).
    stride_ = static_cast<int>(std::lround(sampleRate_ / 48000.0));
    if (stride_ < 1) stride_ = 1;
    if (stride_ > kMaxAllpassStride) stride_ = kMaxAllpassStride;

    const LineLengths cap = maxLineLengths(sampleRate_);
    engines_[0].prepare(cap, stride_);
    engines_[1].prepare(cap, stride_);
    preDelay_.prepare(sampleRate_, paramInfo(ParamId::preDelay).maxValue, kPreDelayCrossfadeMs);
    diffusor_.prepare(sampleRate_);

    auto ramp = [this](LinearSmoother& s, ParamId id) {
        s.setRampSamples(msToSamples(paramInfo(id).smoothingMs, sampleRate_));
    };
    ramp(dim_, ParamId::dimension);
    ramp(logDecay_, ParamId::decay);
    ramp(dispersion_, ParamId::dispersion);
    ramp(diffusion_, ParamId::diffusion);
    ramp(damping_, ParamId::damping);
    ramp(wMotion_, ParamId::wMotion);
    ramp(width_, ParamId::width);
    ramp(mix_, ParamId::mix);
    ramp(outGain_, ParamId::output);

    crossfadeLen_ = msToSamples(kCrossfadeMs, sampleRate_);
    lfoInc_ = 2.0 * kPi * kWMotionRateHz / sampleRate_;
    prepared_ = true;
    reset();
    return true;
}

void HyperSpaceReverb::reset() noexcept
{
    if (!prepared_) return;
    const Parameters& p = target_;
    const LineLengths len = computeLineLengths(sampleRate_, p.size, p.wSize);
    engines_[0].setLengthsAndClear(len);
    engines_[1].setLengthsAndClear(len);
    preDelay_.reset(msToSamples(p.preDelay, sampleRate_));
    diffusor_.reset();

    dim_.reset(p.dimension);
    logDecay_.reset(std::log(p.decay));
    dispersion_.reset(p.dispersion);
    diffusion_.reset(p.diffusion);
    damping_.reset(p.damping);
    wMotion_.reset(p.wMotion);
    width_.reset(p.width);
    mix_.reset(p.mix);
    outGain_.reset(std::pow(10.0f, p.output / 20.0f));

    diag_.transition = Transition::none;
    diag_.activeEngine = 0;
    crossfadePos_ = 0;
    lfoPhase_ = 0.0;
    sampleCounter_ = 0;
    lastDim_ = -1.0f;
    lastMix_ = -1.0f;
    updateDimension(dim_.current());
    updateProjection();
    updateMixGains();
    controlTick(); // computes dispersion / damping / loop gains for the reset state
}

void HyperSpaceReverb::setParameters(const Parameters& raw) noexcept
{
    const Parameters p = sanitize(raw);
    target_ = p;
    if (!prepared_) return;
    dim_.setTarget(p.dimension);
    logDecay_.setTarget(std::log(p.decay));
    dispersion_.setTarget(p.dispersion);
    diffusion_.setTarget(p.diffusion);
    damping_.setTarget(p.damping);
    wMotion_.setTarget(p.wMotion);
    width_.setTarget(p.width);
    mix_.setTarget(p.mix);
    outGain_.setTarget(std::pow(10.0f, p.output / 20.0f));
    preDelay_.setTargetSamples(msToSamples(p.preDelay, sampleRate_));
    // size / wSize are applied by the engine-switch state machine in controlTick().
}

void HyperSpaceReverb::updateDimension(float d) noexcept
{
    lastDim_ = d;
    coupling_ = couplingForDimension(d);
    mixer_ = AxisMixerCoeffs::fromCoupling(coupling_);
}

void HyperSpaceReverb::updateProjection() noexcept
{
    const float lfo = static_cast<float>(std::sin(lfoPhase_));
    proj_ = StereoProjection::compute(coupling_, wMotion_.current() / 100.0f, lfo);
}

void HyperSpaceReverb::updateMixGains() noexcept
{
    const float m = mix_.current();
    lastMix_ = m;
    // Equal-power law with exact endpoints.
    if (m <= 0.0f) { dryGain_ = 1.0f; wetGain_ = 0.0f; return; }
    if (m >= 100.0f) { dryGain_ = 0.0f; wetGain_ = 1.0f; return; }
    const double x = 0.5 * kPi * m / 100.0;
    dryGain_ = static_cast<float>(std::cos(x));
    wetGain_ = static_cast<float>(std::sin(x));
}

void HyperSpaceReverb::updateLoopGains() noexcept
{
    // g_i = 10^(-3 T_i / RT60),  T_i = (M_i + sum_k tau_k(w_ref)) / fs
    const double rt60 = std::exp(static_cast<double>(logDecay_.current()));
    const double k = -3.0 * kLn10 / (rt60 * sampleRate_);
    for (int e = 0; e < 2; ++e) {
        const LineLengths& len = engines_[e].lengths();
        for (int i = 0; i < kNumLines; ++i)
            gains_[e].g[i] = static_cast<float>(std::exp(k * (len[static_cast<std::size_t>(i)] + tauSum_[i])));
    }
}

void HyperSpaceReverb::controlTick() noexcept
{
    // ---- coefficients (sample-counter based, independent of block segmentation) ----
    const float disp = dispersion_.current() / 100.0f;
    const double wRef = 2.0 * kPi * kReferenceHz / sampleRate_;
    for (int i = 0; i < kNumLines; ++i) {
        double tau = 0.0;
        for (int k = 0; k < kDispersionStages; ++k) {
            const float a = kDispersionCoeffsAt100[static_cast<std::size_t>(k)] * disp * vertexVariation(i, k);
            disp_.ap[i][k] = LatticeCoeff::make(a);
            tau += AllpassLattice::groupDelay(disp_.ap[i][k].a, stride_, wRef);
        }
        tauSum_[i] = tau;
    }
    damp_ = DampingCoeffs::make(damping_.current(), sampleRate_);

    // ---- size / wSize state machine (DSP_ALGORITHM.md §3) ----
    FdnEngine& active = engines_[diag_.activeEngine];
    FdnEngine& other = engines_[1 - diag_.activeEngine];
    switch (diag_.transition) {
        case Transition::none: {
            const LineLengths desired = computeLineLengths(sampleRate_, target_.size, target_.wSize);
            const LineLengths& cur = active.lengths();
            if (sameLengths(desired, cur, kAllLinesMask)) break;
            if (sameLengths(desired, cur, kXYZLinesMask) && dim_.current() <= 3.0f && dim_.target() <= 3.0f) {
                // W lines are exactly isolated and silent at D <= 3: re-initialise them in
                // place without touching the reachable network.
                active.beginReinit(desired, kWLinesMask);
                diag_.transition = Transition::wReinit;
                ++diag_.wReinits;
                if (active.clearStep(kClearBudgetPerTick)) diag_.transition = Transition::none;
            } else {
                other.beginReinit(desired, kAllLinesMask);
                diag_.transition = Transition::clearingInactive;
                ++diag_.retunes;
                if (other.clearStep(kClearBudgetPerTick)) {
                    diag_.transition = Transition::crossfading;
                    crossfadePos_ = 0;
                }
            }
            break;
        }
        case Transition::clearingInactive:
            if (other.clearStep(kClearBudgetPerTick)) {
                diag_.transition = Transition::crossfading;
                crossfadePos_ = 0;
            }
            break;
        case Transition::wReinit:
        case Transition::faultClear:
            if (active.clearStep(kClearBudgetPerTick)) diag_.transition = Transition::none;
            break;
        case Transition::crossfading:
            break; // advanced per sample
    }

    updateLoopGains();
}

void HyperSpaceReverb::process(const float* inL, const float* inR, float* outL, float* outR, unsigned n) noexcept
{
    if (outL == nullptr || outR == nullptr || n == 0) return;
    if (!prepared_) {
        // Unprepared: pass dry signal through unchanged (mono promoted), never touch state.
        for (unsigned i = 0; i < n; ++i) {
            const float l = inL ? inL[i] : 0.0f;
            const float r = inR ? inR[i] : l;
            outL[i] = l;
            outR[i] = r;
        }
        return;
    }

    ScopedFlushDenormals noDenormals;

    float tapsA[kNumLines], tapsB[kNumLines];
    for (unsigned n0 = 0; n0 < n; ++n0) {
        if ((sampleCounter_ % kControlInterval) == 0) controlTick();
        ++sampleCounter_;

        // ---- per-sample smoothers ----
        dim_.next();
        if (diag_.transition == Transition::wReinit) dim_.holdAtMost(3.0f);
        logDecay_.next();
        dispersion_.next();
        const float diffusion = diffusion_.next() / 100.0f;
        damping_.next();
        const bool wMotionRamping = wMotion_.isRamping();
        wMotion_.next();
        const float width = width_.next() / 100.0f;
        if (mix_.isRamping()) { mix_.next(); updateMixGains(); }
        else if (lastMix_ != mix_.current()) updateMixGains();
        const float outGain = outGain_.next();

        const float d = dim_.current();
        const bool dimChanged = d != lastDim_;
        if (dimChanged) updateDimension(d);
        lfoPhase_ += lfoInc_;
        if (lfoPhase_ >= 2.0 * kPi) lfoPhase_ -= 2.0 * kPi;
        const bool wAudible = coupling_.g[3] > 0.0f;
        if (dimChanged || wMotionRamping || (wAudible && wMotion_.current() > 0.0f)) updateProjection();

        // ---- input (sanitised; mono promoted) ----
        float l = inL ? inL[n0] : 0.0f;
        float r = inR ? inR[n0] : l;
        if (!std::isfinite(l)) l = 0.0f;
        if (!std::isfinite(r)) r = 0.0f;

        float pl, pr;
        preDelay_.process(l, r, pl, pr);
        float m = (pl + pr) * kInvSqrt2;
        float s = (pl - pr) * kInvSqrt2;
        diffusor_.process(m, s, diffusion);
        // Input projection B: the diffused M/S pair is rotated by 45 degrees onto vertices
        // 0 and 1 (vertex 0 <- (m+s)/sqrt2, vertex 1 <- (m-s)/sqrt2). B stays orthonormal
        // on its two non-zero rows. Deviation from the literal m->0, s->1 mapping, which
        // produced a 3.4-4.4 dB left bias for mono input (DECISIONS.md D-07, test C04).
        const float k = static_cast<float>(kInjectionGain) * kInvSqrt2;
        const float inj0 = k * (m + s);
        const float inj1 = k * (m - s);

        // ---- FDN engine(s) ----
        const int a = diag_.activeEngine;
        engines_[a].process(inj0, inj1, disp_, gains_[a], damp_, mixer_, tapsA);
        if (diag_.transition == Transition::crossfading) {
            engines_[1 - a].process(inj0, inj1, disp_, gains_[1 - a], damp_, mixer_, tapsB);
            const float t = static_cast<float>(crossfadePos_ + 1) / static_cast<float>(crossfadeLen_);
            for (int i = 0; i < kNumLines; ++i) tapsA[i] += t * (tapsB[i] - tapsA[i]);
            if (++crossfadePos_ >= crossfadeLen_) {
                diag_.activeEngine = 1 - a;
                diag_.transition = Transition::none;
            }
        }

        // ---- projection ----
        float wetM = 0.0f, wetS = 0.0f;
        for (int i = 0; i < kNumLines; ++i) {
            wetM += proj_.cM[i] * tapsA[i];
            wetS += proj_.cS[i] * tapsA[i];
        }
        const float trim = static_cast<float>(kWetTrim) * kInvSqrt2 * proj_.compensation;
        float wetL = (wetM + width * wetS) * trim;
        float wetR = (wetM - width * wetS) * trim;

        if (!std::isfinite(wetL) || !std::isfinite(wetR)) {
            // Fault containment (never expected): mute wet, re-initialise the network in
            // bounded steps. Counted in diagnostics so tests can detect it.
            ++diag_.faults;
            wetL = wetR = 0.0f;
            const int act = diag_.activeEngine;
            engines_[act].beginReinit(engines_[act].lengths(), kAllLinesMask);
            diag_.transition = Transition::faultClear;
        }

        outL[n0] = (dryGain_ * l + wetGain_ * wetL) * outGain;
        outR[n0] = (dryGain_ * r + wetGain_ * wetR) * outGain;
    }
}

} // namespace hyperspace
