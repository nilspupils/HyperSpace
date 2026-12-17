# HyperSpace Reverb — VST3 Plugin

## Architecture

JUCE only in plugin adapter and UI. CMake target `HyperSpaceReverb` links portable `hyperspace_dsp` library. No duplicate DSP algorithms. Plugin product name "HyperSpace Reverb"; company/manufacturer placeholder chosen and documented with stable four-character manufacturer/plugin codes (distinct, valid JUCE identifiers). Effect, not synth, no MIDI I/O, mono-in/stereo-out or stereo-in/stereo-out. Use supported JUCE CMake API from pinned version; VST3 mandatory, Standalone optional.

AudioProcessor:
- AudioProcessorValueTreeState or equivalent canonical param system; stable IDs in PROJECT_SPEC. Explicit ranges, defaults, units and normalized/log mapping for decay. Expose all params to host automation; state version schema.
- prepareToPlay: preallocate DSP, process scratch and any message structures. Handle sample-rate changes, releaseResources and reset. Independently validate layout support; clear extra output channels.
- processBlock: use raw atomic APVTS parameter loads (or thread-safe equivalent), build validated Parameters, transfer to core; no ValueTree copies, UI access or memory allocation. Core uses physical units. Handle variable n, including zero, and blocks larger than expected via bounded sub-blocks with no resizing. No audio-thread presets/file reads.
- Host automation at least block-rate then sample-rate smoothing; do not advertise sample-accurate VST3 automation unless verified. Parameter trajectories sampled at fixed times should be deterministic.
- State save/restore serializes parameters, schema version and preset identity; no delay buffer serialization. Restore malformed/missing/older values safely. No parameter ID renaming.
- Report zero latency if dry path has no extra processing latency. Pre-delay is intentional wet-only time. Report conservative tail (account for max decay, pre-delay and loop delay; document estimate, e.g. 120 s) and update semantics as appropriate. Bypass must leave unity dry path and avoid discontinuous jumps; document tail policy. No signal changes when mix=0 and output=0 dB.

## GUI

Original restrained dark instrument panel, high contrast, readable even at standard 100% scaling. Initial suggested size 840×520, resizable with min dimensions. No visual replicas of commercial plugins.

- Main focus: Dimension knob/slider 1.00–4.00 labelled "Dimension" and a small changing topology graphic (2, 4, 8, 16 reachable vertices). The W layer is shown via color and dashed links. Intermediate axis links use opacity reflecting coupling, not arbitrary 3D artwork.
- Additional primary controls: Size, Decay, Dispersion, Diffusion, Damping.
- Secondary controls: W Size, W Motion, Pre-delay, Width, Mix, Output.
- W controls visually indicate when inactive; retain stored value and automation. Keep meaningful units and keyboard accessibility; editable numeric entry and reset-to-default.
- Factory presets via dropdown, prev/next optional. Preset changes use core smoothing; avoid transient parameter glitches by applying a complete preset coherently.
- Meter optional, if implemented use peak/envelope atomic communication and message-thread refresh; do not manipulate DSP state from paint().
- Topology animation optional, bounded GUI timer (20–30 Hz) only. No audio-rate rendering.
- Avoid decorative controls with no functionality. Parameter attachments must remain alive as long as controls; synchronize host automation and UI.

## Preset and compatibility

Factory preset table in PROJECT_SPEC. Store in code or versioned bundled resource; no runtime network access. Set host state with stable parameter IDs, appropriate host notifications on user action. Document state round-trip, plugin unique ID, supported platform and installation paths actually tested. Use locally built binaries for testing, do not automatically install globally.

## Verification

Compile and scan VST3 on current platform if available. Test at least mono/stereo, automation, preset changes, rapid reinitialization, session restore, UI opening/closing and bypass in a locally available host/validator (e.g. JUCE AudioPluginHost or pluginval if already installed). No claim of DAW compatibility without a real local test. Document dependencies, command output and any untested hosts. See TEST_PLAN.
