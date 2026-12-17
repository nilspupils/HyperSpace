#pragma once
// Output projection C(D, w) (DSP_ALGORITHM.md §4):
//   w_i = prod_{k in bits(i)} g_k        (empty product = 1)
//   W readout motion: w_i *= 1 + 0.5 * wMotion * sin(phase) for vertices with bit3 set
//   cM_i = w_i / ||w||,  cS_i = w_i * (-1)^bit0(i) / ||w||
// Pairs (i, i^1) have identical weights (gX = 1), so cM . cS = 0 exactly in exact arithmetic.

#include <cmath>

#include "hyperspace/Topology.h"

namespace hyperspace {

struct StereoProjection {
    float cM[kNumLines] = {};
    float cS[kNumLines] = {};
    /// Dimension loudness compensation sqrt(sum w_i^2 / 2) from the *unmodulated* weights,
    /// bounded to [1, sqrt(8)]. Energy spreads from 2 to up to 16 lines while ||c|| = 1,
    /// which would otherwise lower the wet level by up to ~9 dB at D = 4 (see DECISIONS.md).
    float compensation = 1.0f;

    /// wMotionAmount in [0, 1]; lfo in [-1, 1]. W motion never touches the feedback path.
    static StereoProjection compute(const AxisCoupling& g, float wMotionAmount, float lfo) noexcept
    {
        float w[kNumLines];
        double sum = 0.0, sumStatic = 0.0;
        const float wMod = 1.0f + 0.5f * wMotionAmount * lfo;
        for (int i = 0; i < kNumLines; ++i) {
            float wi = 1.0f;
            for (int k = 0; k < kNumAxes; ++k)
                if (i & (1 << k)) wi *= g.g[k];
            sumStatic += static_cast<double>(wi) * wi;
            if (vertexHasW(i)) wi *= wMod;
            w[i] = wi;
            sum += static_cast<double>(wi) * wi;
        }
        StereoProjection p;
        const float inv = static_cast<float>(1.0 / std::sqrt(sum)); // sum >= 2 (vertices 0, 1)
        p.compensation = static_cast<float>(std::sqrt(sumStatic / 2.0));
        for (int i = 0; i < kNumLines; ++i) {
            p.cM[i] = w[i] * inv;
            p.cS[i] = (i & 1) ? -p.cM[i] : p.cM[i];
        }
        return p;
    }
};

} // namespace hyperspace
