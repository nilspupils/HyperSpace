#pragma once
// Public parameter contract of HyperSpace Reverb (PROJECT_SPEC.md "Parametervertrag").
// All values are physical units. Host-normalised values exist only in the plugin wrapper.
// The string IDs are permanent: never rename or reorder them (host automation / state).

#include <cstddef>

namespace hyperspace {

enum class ParamId : int {
    dimension = 0, // 1..4, axis coupling
    size,          // 0..100 %, global delay scale
    decay,         // 0.2..60 s target RT60 (logarithmic)
    dispersion,    // 0..100 %
    diffusion,     // 0..100 %
    damping,       // 0..100 %
    wSize,         // 0..100 %, W-axis delay scale
    wMotion,       // 0..100 %, W readout motion
    preDelay,      // 0..200 ms
    width,         // 0..100 %
    mix,           // 0..100 %
    output,        // -24..+6 dB
    count
};

constexpr int kNumParams = static_cast<int>(ParamId::count);

struct ParamInfo {
    const char* id;          // stable host/automation ID
    const char* name;        // display name
    const char* unit;        // "", "%", "s", "ms", "dB"
    float minValue;
    float maxValue;
    float defaultValue;
    bool logarithmic;        // host mapping hint (decay)
    float smoothingMs;       // 0 = handled by engine switch (size, wSize)
};

const ParamInfo& paramInfo(ParamId id) noexcept;
const ParamInfo& paramInfo(int index) noexcept;
/// Returns -1 if the id is unknown.
int paramIndexFromId(const char* id) noexcept;

struct Parameters {
    float dimension  = 2.5f;
    float size       = 50.0f;
    float decay      = 4.0f;
    float dispersion = 20.0f;
    float diffusion  = 70.0f;
    float damping    = 35.0f;
    float wSize      = 50.0f;
    float wMotion    = 0.0f;
    float preDelay   = 20.0f;
    float width      = 100.0f;
    float mix        = 35.0f;
    float output     = 0.0f;

    float get(ParamId id) const noexcept;
    void set(ParamId id, float value) noexcept;
    bool operator==(const Parameters& o) const noexcept;
    bool operator!=(const Parameters& o) const noexcept { return !(*this == o); }
};

/// NaN/Inf -> default, then clamp to [min, max]. Real-time safe.
float sanitizeParam(ParamId id, float value) noexcept;
Parameters sanitize(const Parameters& p) noexcept;

} // namespace hyperspace
