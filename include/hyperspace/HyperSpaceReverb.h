#pragma once
// HyperSpace Reverb — portable real-time DSP core (no JUCE, no OS API).
//
// Threading contract: the object is owned by one thread after prepare(). prepare() may
// allocate and must not run concurrently with reset()/setParameters()/process().
// setParameters() and process() are real-time safe: no allocation, locks, I/O or exceptions.
//
// Buffer conventions for process():
//   * inL must be non-null (nullptr is treated as silence). inR == nullptr means mono input:
//     the signal is promoted to L = R = in (unity dry gain on both outputs).
//   * outL and outR must be non-null and hold n samples; otherwise process() does nothing.
//   * In-place operation is allowed (outL == inL, outR == inR); every input sample is read
//     before the corresponding output sample is written.
//   * Any n >= 0 is accepted; the core keeps no block-sized scratch memory.

#include <array>
#include <cstdint>

#include "hyperspace/AxisMixer.h"
#include "hyperspace/FdnEngine.h"
#include "hyperspace/InputDiffusor.h"
#include "hyperspace/LoopDamping.h"
#include "hyperspace/ParamSmoother.h"
#include "hyperspace/Parameters.h"
#include "hyperspace/StereoProjection.h"
#include "hyperspace/Topology.h"

namespace hyperspace {

struct PrepareSpec {
    double sampleRate = 48000.0;
    unsigned maxBlockSize = 512;
};

class HyperSpaceReverb {
public:
    static constexpr double kMinSampleRate = 16000.0;   // accepted (specified: 44.1–192 kHz)
    static constexpr double kMaxSampleRate = 192000.0;
    static constexpr unsigned kMaxBlockSizeLimit = 1u << 20;
    static constexpr int kControlInterval = 16;          // samples between coefficient updates
    static constexpr int kClearBudgetPerTick = 4096;     // delay samples zeroed per control tick
    static constexpr double kCrossfadeMs = 300.0;        // engine crossfade (>= 250 ms)
    static constexpr double kPreDelayCrossfadeMs = 30.0;
    static constexpr double kInjectionGain = 0.35;
    static constexpr double kWetTrim = 0.6;              // calibration, see DECISIONS.md
    static constexpr double kReferenceHz = 1000.0;       // allpass delay for loop-gain design
    static constexpr double kWMotionRateHz = 0.13;
    static constexpr std::array<float, kDispersionStages> kDispersionCoeffsAt100 = {-0.91f, -0.84f, -0.68f, -0.5f};

    /// Conservative tail estimate for hosts: max pre-delay + 2 * max RT60 + longest loop.
    static double tailLengthSeconds() noexcept { return 0.2 + 2.0 * 60.0 + 1.0; }

    enum class Transition : int { none = 0, clearingInactive, crossfading, wReinit, faultClear };

    struct Diagnostics {
        std::uint64_t retunes = 0;       // full dual-engine retunes started
        std::uint64_t wReinits = 0;      // in-place W-line re-initialisations (D <= 3)
        std::uint64_t faults = 0;        // non-finite wet output detected (should stay 0)
        Transition transition = Transition::none;
        int activeEngine = 0;
    };

    HyperSpaceReverb() = default;
    HyperSpaceReverb(const HyperSpaceReverb&) = delete;
    HyperSpaceReverb& operator=(const HyperSpaceReverb&) = delete;

    /// Allocates and validates. Returns false (and stays unprepared) for invalid specs.
    bool prepare(const PrepareSpec& spec);
    bool isPrepared() const noexcept { return prepared_; }

    /// Clears all audio state, snaps smoothers to the current targets and sets both engines
    /// to the current size. Cost: O(allocated memory) — call from a lifecycle context
    /// (prepareToPlay / reset), not per block.
    void reset() noexcept;

    void setParameters(const Parameters& p) noexcept;
    const Parameters& parameters() const noexcept { return target_; }

    void process(const float* inL, const float* inR, float* outL, float* outR, unsigned n) noexcept;

    double sampleRate() const noexcept { return sampleRate_; }
    int allpassStride() const noexcept { return stride_; }
    const Diagnostics& diagnostics() const noexcept { return diag_; }
    const LineLengths& activeLineLengths() const noexcept { return engines_[diag_.activeEngine].lengths(); }

    // ---- test/analysis inspection (not part of the plugin-facing API) ----
    const FdnEngine& engine(int i) const noexcept { return engines_[i & 1]; }
    float smoothedDimension() const noexcept { return dim_.current(); }
    const AxisCoupling& coupling() const noexcept { return coupling_; }

private:
    void controlTick() noexcept;
    void updateLoopGains() noexcept;
    void updateDimension(float d) noexcept;
    void updateProjection() noexcept;
    void updateMixGains() noexcept;

    bool prepared_ = false;
    double sampleRate_ = 48000.0;
    int stride_ = 1;
    Parameters target_{};

    LinearSmoother dim_, logDecay_, dispersion_, diffusion_, damping_, wMotion_, width_, mix_, outGain_;

    PreDelay preDelay_;
    InputDiffusor diffusor_;
    FdnEngine engines_[2];
    Diagnostics diag_{};
    int crossfadePos_ = 0;
    int crossfadeLen_ = 1;

    DispersionCoeffs disp_{};
    double tauSum_[kNumLines] = {};
    LoopGains gains_[2]{};
    DampingCoeffs damp_{};
    AxisCoupling coupling_{{1.0f, 0.0f, 0.0f, 0.0f}};
    AxisMixerCoeffs mixer_{};
    StereoProjection proj_{};
    float lastDim_ = -1.0f;

    double lfoPhase_ = 0.0;
    double lfoInc_ = 0.0;
    float dryGain_ = 1.0f, wetGain_ = 0.0f;
    float lastMix_ = -1.0f;
    std::uint64_t sampleCounter_ = 0;
};

} // namespace hyperspace
