#include "hyperspace/FdnEngine.h"

namespace hyperspace {

void FdnEngine::prepare(const LineLengths& capacity, int allpassStride)
{
    for (int i = 0; i < kNumLines; ++i) {
        lines_[i].allocate(capacity[static_cast<std::size_t>(i)]);
        for (int k = 0; k < kDispersionStages; ++k) ap_[i][k].setStride(allpassStride);
    }
    LineLengths ones{};
    ones.fill(1);
    setLengthsAndClear(ones);
}

void FdnEngine::resetLineState(int i) noexcept
{
    for (int k = 0; k < kDispersionStages; ++k) ap_[i][k].reset();
    damp_[i].reset();
}

void FdnEngine::setLengthsAndClear(const LineLengths& lengths) noexcept
{
    for (int i = 0; i < kNumLines; ++i) {
        lines_[i].setLength(lengths[static_cast<std::size_t>(i)]);
        lines_[i].clearAll();
        resetLineState(i);
        lengths_[static_cast<std::size_t>(i)] = lines_[i].length();
    }
    enabled_ = kAllLinesMask;
    clearMask_ = 0;
    clearLine_ = 0;
    clearPos_ = 0;
}

void FdnEngine::beginReinit(const LineLengths& lengths, std::uint16_t mask) noexcept
{
    for (int i = 0; i < kNumLines; ++i) {
        if (!(mask & (1u << i))) continue;
        lines_[i].setLength(lengths[static_cast<std::size_t>(i)]);
        lengths_[static_cast<std::size_t>(i)] = lines_[i].length();
        resetLineState(i);
    }
    enabled_ = static_cast<std::uint16_t>(enabled_ & ~mask);
    clearMask_ = static_cast<std::uint16_t>(clearMask_ | mask);
    clearLine_ = 0;
    clearPos_ = 0;
}

bool FdnEngine::clearStep(int budget) noexcept
{
    while (clearMask_ != 0 && budget > 0) {
        if (!(clearMask_ & (1u << clearLine_))) {
            clearLine_ = (clearLine_ + 1) % kNumLines;
            clearPos_ = 0;
            continue;
        }
        DelayLine& line = lines_[clearLine_];
        const int before = clearPos_;
        clearPos_ = line.clearRange(clearPos_, budget);
        budget -= clearPos_ - before;
        if (clearPos_ >= line.length()) {
            line.setLength(line.length()); // rewind write position
            const auto bit = static_cast<std::uint16_t>(1u << clearLine_);
            clearMask_ = static_cast<std::uint16_t>(clearMask_ & ~bit);
            enabled_ = static_cast<std::uint16_t>(enabled_ | bit);
            clearLine_ = (clearLine_ + 1) % kNumLines;
            clearPos_ = 0;
        }
    }
    return clearMask_ == 0;
}

double FdnEngine::lineEnergy(int line) const noexcept
{
    double e = lines_[line].energy();
    for (int k = 0; k < kDispersionStages; ++k) e += ap_[line][k].energy();
    return e;
}

double FdnEngine::stateEnergy() const noexcept
{
    double e = 0.0;
    for (int i = 0; i < kNumLines; ++i) e += lineEnergy(i);
    return e;
}

} // namespace hyperspace
