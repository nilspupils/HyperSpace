#include "hyperspace/Topology.h"

#include <cmath>

namespace hyperspace {

double sizeScale(double sizePercent) noexcept { return 0.25 * std::pow(16.0, sizePercent / 100.0); }

double wSizeScale(double wSizePercent) noexcept { return 0.5 * std::pow(4.0, wSizePercent / 100.0); }

LineLengths computeLineLengths(double sampleRate, double sizePercent, double wSizePercent) noexcept
{
    const double s = sizeScale(sizePercent);
    const double sw = wSizeScale(wSizePercent);
    LineLengths m{};
    for (int i = 0; i < kNumLines; ++i) {
        const double ms = kBaseDelayMs[static_cast<std::size_t>(i)] * s * (vertexHasW(i) ? sw : 1.0);
        long v = std::lround(ms * sampleRate / 1000.0);
        if (v < 1) v = 1;
        // Deterministic distinctness: identical lengths would create coincident modes.
        bool clash = true;
        while (clash) {
            clash = false;
            for (int j = 0; j < i; ++j)
                if (m[static_cast<std::size_t>(j)] == static_cast<int>(v)) { ++v; clash = true; }
        }
        m[static_cast<std::size_t>(i)] = static_cast<int>(v);
    }
    return m;
}

LineLengths maxLineLengths(double sampleRate) noexcept
{
    // computeLineLengths is monotonic in size and wSize; distinctness adds at most 15 samples.
    LineLengths m = computeLineLengths(sampleRate, 100.0, 100.0);
    for (auto& v : m) v += kNumLines + 4; // safety margin
    return m;
}

} // namespace hyperspace
