#pragma once
// Normalised first-order allpass lattice, optionally with an m-sample state delay
// (DSP_ALGORITHM.md §5):
//     y      = a*x + b*s          b = sqrt(1 - a^2)
//     s_next = b*x - a*s          H(z) = (a + z^-m) / (1 + a*z^-m)
// The 2x2 update [y; s_next] = [[a, b], [b, -a]] [x; s] is orthogonal for every |a| < 1,
// so x^2 + s^2 = y^2 + s_next^2 holds even when a changes from sample to sample.
// m = 1 is the classical first-order section; m > 1 time-scales the response (used to keep
// the dispersion shape in seconds at 96/192 kHz).

#include <cmath>

namespace hyperspace {

constexpr int kMaxAllpassStride = 4;
constexpr float kMaxAllpassCoeff = 0.95f;

struct LatticeCoeff {
    float a = 0.0f;
    float b = 1.0f;

    static LatticeCoeff make(float a) noexcept
    {
        if (!(a > -kMaxAllpassCoeff)) a = -kMaxAllpassCoeff; // also catches NaN
        if (a > kMaxAllpassCoeff) a = kMaxAllpassCoeff;
        return LatticeCoeff{a, std::sqrt(1.0f - a * a)};
    }
};

class AllpassLattice {
public:
    void setStride(int m) noexcept
    {
        stride_ = m < 1 ? 1 : (m > kMaxAllpassStride ? kMaxAllpassStride : m);
        reset();
    }
    int stride() const noexcept { return stride_; }

    void reset() noexcept
    {
        for (auto& v : state_) v = 0.0f;
        pos_ = 0;
    }

    float process(float x, const LatticeCoeff& c) noexcept
    {
        const float s = state_[pos_];
        const float y = c.a * x + c.b * s;
        state_[pos_] = c.b * x - c.a * s;
        if (++pos_ == stride_) pos_ = 0;
        return y;
    }

    double energy() const noexcept
    {
        double e = 0.0;
        for (int i = 0; i < stride_; ++i) e += static_cast<double>(state_[i]) * state_[i];
        return e;
    }

    /// Group delay in samples of H(z) = (a + z^-m)/(1 + a z^-m) at normalised frequency w (rad/sample).
    static double groupDelay(double a, int m, double w) noexcept
    {
        return m * (1.0 - a * a) / (1.0 + a * a + 2.0 * a * std::cos(m * w));
    }

    float* stateData() noexcept { return state_; } // test hook

private:
    float state_[kMaxAllpassStride] = {0.0f, 0.0f, 0.0f, 0.0f};
    int stride_ = 1;
    int pos_ = 0;
};

} // namespace hyperspace
