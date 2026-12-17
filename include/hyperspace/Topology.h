#pragma once
// Hypercube topology: 16 vertices (bit0=X, bit1=Y, bit2=Z, bit3=W), axis couplings
// g_k(D), and the deterministic delay layout (DSP_ALGORITHM.md §2, §3).

#include <array>
#include <cstdint>

namespace hyperspace {

constexpr int kNumLines = 16;
constexpr int kNumAxes = 4;
constexpr std::uint16_t kAllLinesMask = 0xFFFFu;
constexpr std::uint16_t kWLinesMask = 0xFF00u;   // vertices with bit 3 (W) set
constexpr std::uint16_t kXYZLinesMask = 0x00FFu;

/// Base delays in milliseconds, indexed by vertex (normative start values).
constexpr std::array<double, kNumLines> kBaseDelayMs = {
    23.3, 31.7, 37.1, 41.9, 47.3, 53.1, 59.9, 67.7,
    73.1, 79.9, 83.3, 89.9, 97.1, 101.3, 109.7, 113.9};

constexpr double kMaxSizeScale = 4.0;   // s at size = 100 %
constexpr double kMaxWSizeScale = 2.0;  // sw at wSize = 100 %

using LineLengths = std::array<int, kNumLines>;

struct AxisCoupling {
    float g[kNumAxes]; // gX, gY, gZ, gW in [0, 1]
};

inline float clamp01(float x) noexcept { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

/// gX = 1, gY = clamp(D-1), gZ = clamp(D-2), gW = clamp(D-3). Exact 0/1 at integer D.
inline AxisCoupling couplingForDimension(float d) noexcept
{
    return AxisCoupling{{1.0f, clamp01(d - 1.0f), clamp01(d - 2.0f), clamp01(d - 3.0f)}};
}

inline bool vertexHasW(int vertex) noexcept { return (vertex & 8) != 0; }

/// s = 0.25 * 16^(size/100)
double sizeScale(double sizePercent) noexcept;
/// sw = 0.5 * 4^(wSize/100)
double wSizeScale(double wSizePercent) noexcept;

/// M_i = max(1, round(base_i * s * (W ? sw : 1) * fs / 1000)), then made pairwise
/// distinct deterministically (a duplicate is incremented by one sample until unique).
LineLengths computeLineLengths(double sampleRate, double sizePercent, double wSizePercent) noexcept;

/// Upper bound of computeLineLengths over all parameter values (capacity for prepare()).
LineLengths maxLineLengths(double sampleRate) noexcept;

} // namespace hyperspace
