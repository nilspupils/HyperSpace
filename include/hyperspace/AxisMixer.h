#pragma once
// Orthogonal axis mixing A(D) = Rw Rz Ry Rx (DSP_ALGORITHM.md §2). Each layer is a set of
// 8 disjoint Givens rotations between vertex pairs (i, i ^ (1<<k)). Every layer is exactly
// orthogonal for any angle, so A(D)^T A(D) = I for all D, including intermediate values.
// A layer with coupling g = 0 has cos = 1, sin = 0 exactly and is skipped (exact identity).

#include <cmath>

#include "hyperspace/Topology.h"

namespace hyperspace {

struct AxisMixerCoeffs {
    float c[kNumAxes] = {1.0f, 1.0f, 1.0f, 1.0f};
    float s[kNumAxes] = {0.0f, 0.0f, 0.0f, 0.0f};

    static AxisMixerCoeffs fromCoupling(const AxisCoupling& g) noexcept
    {
        constexpr double kQuarterPi = 0.78539816339744830962;
        AxisMixerCoeffs r;
        for (int k = 0; k < kNumAxes; ++k) {
            if (g.g[k] <= 0.0f) { r.c[k] = 1.0f; r.s[k] = 0.0f; continue; }
            const double th = kQuarterPi * static_cast<double>(g.g[k]);
            // computed in double; renormalise the float pair so c^2 + s^2 == 1 to float precision
            double c = std::cos(th), s = std::sin(th);
            const double n = 1.0 / std::sqrt(c * c + s * s);
            r.c[k] = static_cast<float>(c * n);
            r.s[k] = static_cast<float>(s * n);
        }
        return r;
    }
};

/// In-place mixing of 16 values. u and v are read before either is written.
inline void mixAxes(float* a, const AxisMixerCoeffs& m) noexcept
{
    for (int k = 0; k < kNumAxes; ++k) {
        const float c = m.c[k], s = m.s[k];
        if (s == 0.0f && c == 1.0f) continue; // exact identity layer
        const int bit = 1 << k;
        for (int i = 0; i < kNumLines; ++i) {
            if (i & bit) continue;
            const int j = i | bit;
            const float u = a[i], v = a[j];
            a[i] = c * u + s * v;
            a[j] = -s * u + c * v;
        }
    }
}

} // namespace hyperspace
