#pragma once
// One complete 16-line hypercube FDN (delay lines, dispersive lattices, loop damping).
// HyperSpaceReverb owns two of these for click-free size changes (DSP_ALGORITHM.md §3).
//
// Per-sample order (DSP_ALGORITHM.md §6):
//   1. read all lines   2. dispersive lattices -> taps   3. loop loss/damping -> v
//   4. orthogonal mixing A(D) v   5. write v + B*input   (6. projection is done by the owner)
//
// Lines can be "disabled" (excluded from processing) while they are being re-initialised;
// disabled lines read as zero, receive nothing and keep no state.

#include <array>
#include <cstdint>

#include "hyperspace/AllpassLattice.h"
#include "hyperspace/AxisMixer.h"
#include "hyperspace/DelayLine.h"
#include "hyperspace/LoopDamping.h"
#include "hyperspace/Topology.h"

namespace hyperspace {

constexpr int kDispersionStages = 4;

/// Coefficients shared by both engines (depend on dispersion only).
struct DispersionCoeffs {
    LatticeCoeff ap[kNumLines][kDispersionStages];
};

/// Per-engine loop gains (depend on the engine's line lengths and the decay target).
struct LoopGains {
    float g[kNumLines] = {};
};

class FdnEngine {
public:
    /// Non real-time. Allocates each line with the given capacity.
    void prepare(const LineLengths& capacity, int allpassStride);

    /// Non real-time-bounded (O(memory)): sets all lengths and zeroes every state.
    void setLengthsAndClear(const LineLengths& lengths) noexcept;

    /// Bounded start of a re-initialisation: lines in `mask` get new lengths, their small
    /// states are zeroed immediately and they are disabled until clearStep() has zeroed
    /// their delay memory.
    void beginReinit(const LineLengths& lengths, std::uint16_t mask) noexcept;

    /// Zeroes at most `budget` delay samples. Returns true when no line is pending.
    bool clearStep(int budget) noexcept;
    bool isClearing() const noexcept { return clearMask_ != 0; }

    const LineLengths& lengths() const noexcept { return lengths_; }
    std::uint16_t enabledMask() const noexcept { return enabled_; }

    /// Processes one sample. inj0/inj1 are added to vertices 0 and 1 (non-zero rows of the input projection B).
    void process(float inj0, float inj1, const DispersionCoeffs& disp, const LoopGains& gains,
                 const DampingCoeffs& damp, const AxisMixerCoeffs& mix, float* taps) noexcept
    {
        float v[kNumLines];
        for (int i = 0; i < kNumLines; ++i) {
            if (!(enabled_ & (1u << i))) { taps[i] = 0.0f; v[i] = 0.0f; continue; }
            float x = lines_[i].read();
            for (int k = 0; k < kDispersionStages; ++k) x = ap_[i][k].process(x, disp.ap[i][k]);
            taps[i] = x;
            v[i] = damp_[i].process(x, gains.g[i], damp);
        }
        mixAxes(v, mix);
        v[0] += inj0;
        v[1] += inj1;
        for (int i = 0; i < kNumLines; ++i)
            if (enabled_ & (1u << i)) lines_[i].write(v[i]);
    }

    // ---- diagnostics / deterministic test hooks (not used by the plugin) ----
    /// Energy of delay histories plus lattice states (not damping states, not taps).
    double stateEnergy() const noexcept;
    double lineEnergy(int line) const noexcept;
    DelayLine& lineForTest(int i) noexcept { return lines_[i]; }
    AllpassLattice& allpassForTest(int i, int k) noexcept { return ap_[i][k]; }

private:
    void resetLineState(int i) noexcept;

    DelayLine lines_[kNumLines];
    AllpassLattice ap_[kNumLines][kDispersionStages];
    LoopDamping damp_[kNumLines];
    LineLengths lengths_{};
    std::uint16_t enabled_ = kAllLinesMask;
    std::uint16_t clearMask_ = 0;
    int clearLine_ = 0;
    int clearPos_ = 0;
};

} // namespace hyperspace
