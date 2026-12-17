#pragma once
// Feed-forward input diffusion (DSP_ALGORITHM.md §5): a chain of four Schroeder allpasses
//   H(z) = (-a + z^-D) / (1 - a z^-D),  a = 0.65
// per M/S signal, blended (1-d)*x + d*chain(x). The blend itself is not an allpass.
// Also contains the shared feed-forward pre-delay with a 30 ms crossfade between taps.

#include <array>
#include <vector>

namespace hyperspace {

class SchroederAllpass {
public:
    void prepare(int delaySamples);
    void reset() noexcept;
    float process(float x, float a) noexcept
    {
        // w[n] = x[n] + a w[n-D];  y[n] = -a w[n] + w[n-D]
        const float delayed = buffer_[static_cast<std::size_t>(pos_)];
        const float w = x + a * delayed;
        buffer_[static_cast<std::size_t>(pos_)] = w;
        if (++pos_ == static_cast<int>(buffer_.size())) pos_ = 0;
        return -a * w + delayed;
    }

private:
    std::vector<float> buffer_;
    int pos_ = 0;
};

class InputDiffusor {
public:
    static constexpr int kStages = 4;
    static constexpr float kCoeff = 0.65f;
    static constexpr std::array<double, kStages> kMidDelaysMs = {3.1, 4.7, 7.3, 11.1};
    static constexpr std::array<double, kStages> kSideDelaysMs = {3.7, 5.9, 8.9, 12.7};

    void prepare(double sampleRate);
    void reset() noexcept;

    /// d in [0, 1]. Processes the M/S pair in place.
    void process(float& m, float& s, float d) noexcept
    {
        float dm = m, ds = s;
        for (int i = 0; i < kStages; ++i) {
            dm = mid_[i].process(dm, kCoeff);
            ds = side_[i].process(ds, kCoeff);
        }
        m = (1.0f - d) * m + d * dm;
        s = (1.0f - d) * s + d * ds;
    }

private:
    SchroederAllpass mid_[kStages];
    SchroederAllpass side_[kStages];
};

/// Stereo integer pre-delay. A change of the tap starts a linear crossfade (default 30 ms)
/// from the old to the new tap. Requests arriving during a crossfade are coalesced and the
/// latest one starts when the running crossfade has finished. Delay 0 = direct feed.
class PreDelay {
public:
    void prepare(double sampleRate, double maxMs, double crossfadeMs);
    void reset(int delaySamples) noexcept;
    void setTargetSamples(int samples) noexcept;
    int currentSamples() const noexcept { return tapA_; }

    void process(float inL, float inR, float& outL, float& outR) noexcept
    {
        bufL_[static_cast<std::size_t>(write_)] = inL;
        bufR_[static_cast<std::size_t>(write_)] = inR;
        if (fadePos_ < 0 && pending_ != tapA_) { // start next crossfade
            tapB_ = pending_;
            fadePos_ = 0;
        }
        const float la = tapRead(bufL_, tapA_), ra = tapRead(bufR_, tapA_);
        if (fadePos_ >= 0) {
            const float t = static_cast<float>(fadePos_ + 1) / static_cast<float>(fadeLen_);
            const float lb = tapRead(bufL_, tapB_), rb = tapRead(bufR_, tapB_);
            outL = la + t * (lb - la);
            outR = ra + t * (rb - ra);
            if (++fadePos_ >= fadeLen_) { tapA_ = tapB_; fadePos_ = -1; }
        } else {
            outL = la;
            outR = ra;
        }
        if (++write_ == size_) write_ = 0;
    }

private:
    float tapRead(const std::vector<float>& b, int d) const noexcept
    {
        int idx = write_ - d;
        if (idx < 0) idx += size_;
        return b[static_cast<std::size_t>(idx)];
    }

    std::vector<float> bufL_, bufR_;
    int size_ = 1;
    int write_ = 0;
    int tapA_ = 0, tapB_ = 0, pending_ = 0;
    int fadePos_ = -1;
    int fadeLen_ = 1;
    int maxSamples_ = 0;
};

} // namespace hyperspace
