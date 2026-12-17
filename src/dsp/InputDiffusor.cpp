#include "hyperspace/InputDiffusor.h"

#include <cmath>

namespace hyperspace {

void SchroederAllpass::prepare(int delaySamples)
{
    buffer_.assign(static_cast<std::size_t>(delaySamples < 1 ? 1 : delaySamples), 0.0f);
    pos_ = 0;
}

void SchroederAllpass::reset() noexcept
{
    for (auto& v : buffer_) v = 0.0f;
    pos_ = 0;
}

void InputDiffusor::prepare(double sampleRate)
{
    for (int i = 0; i < kStages; ++i) {
        mid_[i].prepare(static_cast<int>(std::lround(kMidDelaysMs[static_cast<std::size_t>(i)] * sampleRate / 1000.0)));
        side_[i].prepare(static_cast<int>(std::lround(kSideDelaysMs[static_cast<std::size_t>(i)] * sampleRate / 1000.0)));
    }
}

void InputDiffusor::reset() noexcept
{
    for (int i = 0; i < kStages; ++i) {
        mid_[i].reset();
        side_[i].reset();
    }
}

void PreDelay::prepare(double sampleRate, double maxMs, double crossfadeMs)
{
    maxSamples_ = static_cast<int>(std::ceil(maxMs * sampleRate / 1000.0));
    size_ = maxSamples_ + 1;
    bufL_.assign(static_cast<std::size_t>(size_), 0.0f);
    bufR_.assign(static_cast<std::size_t>(size_), 0.0f);
    fadeLen_ = static_cast<int>(std::lround(crossfadeMs * sampleRate / 1000.0));
    if (fadeLen_ < 1) fadeLen_ = 1;
    reset(0);
}

void PreDelay::reset(int delaySamples) noexcept
{
    for (auto& v : bufL_) v = 0.0f;
    for (auto& v : bufR_) v = 0.0f;
    write_ = 0;
    if (delaySamples < 0) delaySamples = 0;
    if (delaySamples > maxSamples_) delaySamples = maxSamples_;
    tapA_ = tapB_ = pending_ = delaySamples;
    fadePos_ = -1;
}

void PreDelay::setTargetSamples(int samples) noexcept
{
    if (samples < 0) samples = 0;
    if (samples > maxSamples_) samples = maxSamples_;
    pending_ = samples;
}

} // namespace hyperspace
