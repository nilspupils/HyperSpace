#pragma once
// Integer ring-buffer delay line. Storage is allocated once (prepare); the active length
// M (1..capacity) may change only while the line is being cleared by its owner.
// Usage per sample: y = read(); write(x);  -> y[n] = x[n - M] (exactly M samples delay).

#include <cstddef>
#include <vector>

namespace hyperspace {

class DelayLine {
public:
    /// Non real-time: allocates `capacity` samples.
    void allocate(int capacity)
    {
        buffer_.assign(static_cast<std::size_t>(capacity < 1 ? 1 : capacity), 0.0f);
        length_ = 1;
        pos_ = 0;
    }

    int capacity() const noexcept { return static_cast<int>(buffer_.size()); }
    int length() const noexcept { return length_; }

    /// Sets the length and rewinds. Contents in [0, length) must be cleared by the caller
    /// (clearRange) before the line is used again. Clamped to [1, capacity].
    void setLength(int m) noexcept
    {
        if (m < 1) m = 1;
        if (m > capacity()) m = capacity();
        length_ = m;
        pos_ = 0;
    }

    /// Zeroes up to `count` samples starting at `from` (bounded work). Returns next index.
    int clearRange(int from, int count) noexcept
    {
        int end = from + count;
        if (end > length_) end = length_;
        for (int i = from; i < end; ++i) buffer_[static_cast<std::size_t>(i)] = 0.0f;
        return end;
    }

    void clearAll() noexcept
    {
        for (auto& v : buffer_) v = 0.0f;
        pos_ = 0;
    }

    float read() const noexcept { return buffer_[static_cast<std::size_t>(pos_)]; }

    void write(float x) noexcept
    {
        buffer_[static_cast<std::size_t>(pos_)] = x;
        if (++pos_ == length_) pos_ = 0;
    }

    /// Diagnostics: sum of squares of the active history (the M stored samples).
    double energy() const noexcept
    {
        double e = 0.0;
        for (int i = 0; i < length_; ++i) {
            const double v = buffer_[static_cast<std::size_t>(i)];
            e += v * v;
        }
        return e;
    }

    /// Test hook: direct access to the active history.
    float* data() noexcept { return buffer_.data(); }

private:
    std::vector<float> buffer_;
    int length_ = 1;
    int pos_ = 0;
};

} // namespace hyperspace
