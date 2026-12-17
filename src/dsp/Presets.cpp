#include "hyperspace/Presets.h"

#include <cctype>

namespace hyperspace {
namespace {

Parameters make(float d, float size, float decay, float disp, float diff, float damp, float wMotion)
{
    Parameters p; // all other fields keep the PROJECT_SPEC defaults
    p.dimension = d;
    p.size = size;
    p.decay = decay;
    p.dispersion = disp;
    p.diffusion = diff;
    p.damping = damp;
    p.wMotion = wMotion;
    return p;
}

// Index 0 is the reset/"Init" preset (= parameter defaults). 1..8 are the spec table.
const FactoryPreset kPresets[] = {
    {"init",            "Init",            Parameters{}},
    {"wire",            "Wire",            make(1.0f, 25.0f, 1.8f, 80.0f, 15.0f, 30.0f, 0.0f)},
    {"folded_spring",   "Folded Spring",   make(1.5f, 35.0f, 3.0f, 90.0f, 35.0f, 25.0f, 0.0f)},
    {"silver_plate",    "Silver Plate",    make(2.0f, 45.0f, 3.5f, 65.0f, 85.0f, 45.0f, 0.0f)},
    {"metal_chamber",   "Metal Chamber",   make(2.5f, 45.0f, 5.0f, 40.0f, 70.0f, 30.0f, 0.0f)},
    {"room",            "Room",            make(3.0f, 25.0f, 1.1f, 0.0f, 55.0f, 60.0f, 0.0f)},
    {"cathedral",       "Cathedral",       make(3.0f, 85.0f, 9.0f, 4.0f, 95.0f, 35.0f, 0.0f)},
    {"event_horizon",   "Event Horizon",   make(4.0f, 75.0f, 18.0f, 20.0f, 95.0f, 25.0f, 35.0f)},
    {"tesseract_drift", "Tesseract Drift", make(3.6f, 90.0f, 30.0f, 40.0f, 90.0f, 40.0f, 70.0f)},
};

constexpr int kNum = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

bool equalsIgnoreCase(const char* a, const char* b)
{
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
            return false;
    return *a == *b;
}

} // namespace

int numFactoryPresets() noexcept { return kNum; }

const FactoryPreset& factoryPreset(int index) noexcept
{
    if (index < 0 || index >= kNum) index = 0;
    return kPresets[index];
}

int findFactoryPreset(const char* nameOrId) noexcept
{
    if (nameOrId == nullptr) return -1;
    for (int i = 0; i < kNum; ++i)
        if (equalsIgnoreCase(kPresets[i].name, nameOrId) || equalsIgnoreCase(kPresets[i].id, nameOrId))
            return i;
    return -1;
}

} // namespace hyperspace
