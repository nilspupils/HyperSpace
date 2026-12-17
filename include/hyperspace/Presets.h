#pragma once
// Factory presets (PROJECT_SPEC.md "Klangziele und Presets"). IDs and order are stable.
// Values are documented starting points, not tuned sound guarantees.

#include "hyperspace/Parameters.h"

namespace hyperspace {

struct FactoryPreset {
    const char* id;    // stable, e.g. "event_horizon"
    const char* name;  // display name, e.g. "Event Horizon"
    Parameters params;
};

constexpr int kPresetSchemaVersion = 1;

int numFactoryPresets() noexcept;
const FactoryPreset& factoryPreset(int index) noexcept;
/// Matches display name or id, case-insensitive. Returns -1 if not found.
int findFactoryPreset(const char* nameOrId) noexcept;

} // namespace hyperspace
