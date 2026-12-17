#include "hyperspace/Parameters.h"

#include <cmath>
#include <cstring>

namespace hyperspace {
namespace {

// Order must match ParamId.
constexpr ParamInfo kInfos[kNumParams] = {
    {"dimension",  "Dimension",  "",   1.0f,   4.0f,   2.5f,  false, 100.0f},
    {"size",       "Size",       "%",  0.0f,   100.0f, 50.0f, false, 0.0f},
    {"decay",      "Decay",      "s",  0.2f,   60.0f,  4.0f,  true,  100.0f},
    {"dispersion", "Dispersion", "%",  0.0f,   100.0f, 20.0f, false, 100.0f},
    {"diffusion",  "Diffusion",  "%",  0.0f,   100.0f, 70.0f, false, 50.0f},
    {"damping",    "Damping",    "%",  0.0f,   100.0f, 35.0f, false, 100.0f},
    {"wSize",      "W Size",     "%",  0.0f,   100.0f, 50.0f, false, 0.0f},
    {"wMotion",    "W Motion",   "%",  0.0f,   100.0f, 0.0f,  false, 100.0f},
    {"preDelay",   "Pre-delay",  "ms", 0.0f,   200.0f, 20.0f, false, 30.0f},
    {"width",      "Width",      "%",  0.0f,   100.0f, 100.0f,false, 30.0f},
    {"mix",        "Mix",        "%",  0.0f,   100.0f, 35.0f, false, 30.0f},
    {"output",     "Output",     "dB", -24.0f, 6.0f,   0.0f,  false, 30.0f},
};

} // namespace

const ParamInfo& paramInfo(ParamId id) noexcept { return kInfos[static_cast<int>(id)]; }

const ParamInfo& paramInfo(int index) noexcept
{
    if (index < 0 || index >= kNumParams) index = 0;
    return kInfos[index];
}

int paramIndexFromId(const char* id) noexcept
{
    if (id == nullptr) return -1;
    for (int i = 0; i < kNumParams; ++i)
        if (std::strcmp(kInfos[i].id, id) == 0) return i;
    return -1;
}

float Parameters::get(ParamId id) const noexcept
{
    switch (id) {
        case ParamId::dimension:  return dimension;
        case ParamId::size:       return size;
        case ParamId::decay:      return decay;
        case ParamId::dispersion: return dispersion;
        case ParamId::diffusion:  return diffusion;
        case ParamId::damping:    return damping;
        case ParamId::wSize:      return wSize;
        case ParamId::wMotion:    return wMotion;
        case ParamId::preDelay:   return preDelay;
        case ParamId::width:      return width;
        case ParamId::mix:        return mix;
        case ParamId::output:     return output;
        case ParamId::count:      break;
    }
    return 0.0f;
}

void Parameters::set(ParamId id, float v) noexcept
{
    switch (id) {
        case ParamId::dimension:  dimension = v; break;
        case ParamId::size:       size = v; break;
        case ParamId::decay:      decay = v; break;
        case ParamId::dispersion: dispersion = v; break;
        case ParamId::diffusion:  diffusion = v; break;
        case ParamId::damping:    damping = v; break;
        case ParamId::wSize:      wSize = v; break;
        case ParamId::wMotion:    wMotion = v; break;
        case ParamId::preDelay:   preDelay = v; break;
        case ParamId::width:      width = v; break;
        case ParamId::mix:        mix = v; break;
        case ParamId::output:     output = v; break;
        case ParamId::count:      break;
    }
}

bool Parameters::operator==(const Parameters& o) const noexcept
{
    for (int i = 0; i < kNumParams; ++i)
        if (get(static_cast<ParamId>(i)) != o.get(static_cast<ParamId>(i))) return false;
    return true;
}

float sanitizeParam(ParamId id, float v) noexcept
{
    const ParamInfo& info = paramInfo(id);
    if (!std::isfinite(v)) return info.defaultValue;
    if (v < info.minValue) return info.minValue;
    if (v > info.maxValue) return info.maxValue;
    return v;
}

Parameters sanitize(const Parameters& p) noexcept
{
    Parameters r;
    for (int i = 0; i < kNumParams; ++i) {
        const auto id = static_cast<ParamId>(i);
        r.set(id, sanitizeParam(id, p.get(id)));
    }
    return r;
}

} // namespace hyperspace
