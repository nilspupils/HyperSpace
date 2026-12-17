#pragma once
// Linear-ramp parameter smoother with a fixed ramp time. Advanced once per sample, so the
// trajectory depends only on the sample index at which targets change — never on block
// size or callback count. Endpoints are exact: the ramp snaps to the target on its last step.

namespace hyperspace {

class LinearSmoother {
public:
    void setRampSamples(int samples) noexcept { rampSamples_ = samples < 1 ? 1 : samples; }

    void reset(float value) noexcept
    {
        current_ = target_ = value;
        step_ = 0.0f;
        remaining_ = 0;
    }

    /// Starts a new ramp only if the target actually changes.
    void setTarget(float target) noexcept
    {
        if (target == target_) return;
        target_ = target;
        remaining_ = rampSamples_;
        step_ = (target_ - current_) / static_cast<float>(remaining_);
    }

    float next() noexcept
    {
        if (remaining_ > 0) {
            if (--remaining_ == 0) current_ = target_;
            else current_ += step_;
        }
        return current_;
    }

    /// Advances n samples at once (equivalent to n calls of next()).
    float skip(int n) noexcept
    {
        if (remaining_ <= 0 || n <= 0) return current_;
        if (n >= remaining_) {
            remaining_ = 0;
            current_ = target_;
        } else {
            remaining_ -= n;
            current_ += step_ * static_cast<float>(n);
        }
        return current_;
    }

    /// Limits the current value from above and re-plans the ramp from there (used to hold
    /// the dimension at 3 while the W lines are being re-initialised).
    void holdAtMost(float maxValue) noexcept
    {
        if (current_ <= maxValue) return;
        current_ = maxValue;
        if (target_ != current_) {
            remaining_ = rampSamples_;
            step_ = (target_ - current_) / static_cast<float>(remaining_);
        } else {
            remaining_ = 0;
        }
    }

    float current() const noexcept { return current_; }
    float target() const noexcept { return target_; }
    bool isRamping() const noexcept { return remaining_ > 0; }

private:
    float current_ = 0.0f;
    float target_ = 0.0f;
    float step_ = 0.0f;
    int remaining_ = 0;
    int rampSamples_ = 1;
};

} // namespace hyperspace
