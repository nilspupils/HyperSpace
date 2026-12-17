#pragma once
// Per-line loop loss and HF damping (DSP_ALGORITHM.md §6):
//   h  = damping/100, fc = min(8000 * 0.15^h, 0.45 fs), p = exp(-2 pi fc / fs)
//   lp = (1-p) x + p lp_prev
//   v  = g * ((1-h) x + h lp)
// |(1-h) + h * LP(e^jw)| <= (1-h) + h*|LP| <= 1 with equality at DC, hence the static
// magnitude response is bounded by g (< 1 in production) and equals g at DC.

#include <cmath>

namespace hyperspace {

struct DampingCoeffs {
    float h = 0.0f; // blend toward the lowpass
    float p = 0.0f; // one-pole feedback coefficient

    static DampingCoeffs make(double dampingPercent, double sampleRate) noexcept
    {
        constexpr double kTwoPi = 6.28318530717958647692;
        double h = dampingPercent / 100.0;
        h = h < 0.0 ? 0.0 : (h > 1.0 ? 1.0 : h);
        double fc = 8000.0 * std::pow(0.15, h);
        if (fc > 0.45 * sampleRate) fc = 0.45 * sampleRate;
        return DampingCoeffs{static_cast<float>(h), static_cast<float>(std::exp(-kTwoPi * fc / sampleRate))};
    }
};

class LoopDamping {
public:
    void reset() noexcept { lp_ = 0.0f; }

    float process(float x, float gain, const DampingCoeffs& c) noexcept
    {
        lp_ = (1.0f - c.p) * x + c.p * lp_;
        return gain * ((1.0f - c.h) * x + c.h * lp_);
    }

    float state() const noexcept { return lp_; }

private:
    float lp_ = 0.0f;
};

} // namespace hyperspace
