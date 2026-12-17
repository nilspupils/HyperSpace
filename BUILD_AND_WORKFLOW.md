# HyperSpace Reverb — Build, Dateistruktur und Arbeitsablauf

## Repository layout (deliverable)

```text
HyperSpaceReverb/
  CLAUDE.md
  START_HERE.md
  PROJECT_SPEC.md
  DSP_ALGORITHM.md
  VST3_SPEC.md
  TEST_PLAN.md
  BUILD_AND_WORKFLOW.md
  REFERENCES.md
  README.md
  PLAN.md
  DECISIONS.md
  TEST_RESULTS.md
  BUILD_STATUS.md
  CMakeLists.txt
  CMakePresets.json          # optional but useful
  .gitignore
  include/hyperspace/        # portable public interfaces
  src/dsp/                   # portable C++ core
  src/plugin/                # JUCE processor, editor, preset binding
  tests/                     # unit, integration, stress/bench
  tools/render/              # CLI and WAV I/O
  tools/analysis/            # optional offline plots
  presets/                   # versioned assets if not compiled into code
  measurements/              # scripts, representative CSV/JSON; large WAVs ignored
  third_party/               # optional local JUCE checkout, not required for core
```

All examples below are intended build interface, not existing binaries; implement these targets/options. Prefer CMake >=3.22 if supported by chosen JUCE release. Pin third-party dependency to exact validated version/tag/commit; record and respect licensing. No fetching during core config. Let plugin users supply a JUCE source directory with HYPERSPACE_JUCE_DIR; optional explicitly enabled fetch with pinned revision if network permitted; default no fetch. For builds on multi-config generators use --config Release or Debug. Core retains portability and no JUCE-linked targets if plugin is off.

## CMake build contract

```sh
# Standalone DSP (no JUCE, no network)
cmake -S . -B build/core -DHYPERSPACE_BUILD_PLUGIN=OFF -DHYPERSPACE_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/core --config Release --parallel
ctest --test-dir build/core -C Release --output-on-failure

# Plugin with explicitly supplied JUCE directory
cmake -S . -B build/plugin -DHYPERSPACE_BUILD_PLUGIN=ON -DHYPERSPACE_JUCE_DIR=/path/to/JUCE -DHYPERSPACE_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin --config Release --parallel
ctest --test-dir build/plugin -C Release --output-on-failure
```

Targets: hyperspace_dsp, hyperspace_render, hyperspace_tests, HyperSpaceReverb (JUCE generated VST3 target), optional benchmark and Standalone. BuildStatus report actual tool-specific paths. Do not use global plugin installation as a build requirement. README includes tested Windows (Visual Studio), Linux (GCC/Clang, packages required by selected JUCE), macOS (Xcode/Clang) commands where feasible. Do not claim platforms without verification.

## CLI contract

Design executable with --help plus robust validation, deterministic exits, descriptive errors. Support both:
```sh
hyperspace_render --impulse --rate 48000 --duration 24 --dimension 4 --decay 4 --size 50 --dispersion 0 --diffusion 0 --damping 0 --mix 100 --predelay 0 --out ir_4d.wav --metrics ir_4d.json
hyperspace_render --input dry.wav --preset "Event Horizon" --tail 30 --out wet.wav
```
Names must match eventual README examples; executable location varies by generator. Impulse mode supports excitation selection --channel left/right/mono, fixed amplitude 0.25; file mode mono/stereo PCM16/24/float32 WAV or clearly documented subset including at least PCM16 and float32. If file rate differs from requested rate, reject or explicitly implement resampling outside core; no silent incorrect playback. Output stereo, float32 WAV preferred to avoid clipping in measurement file, optional controlled normalization for audition only. CLI defaults derived from PROJECT_SPEC. Preset first, explicit overrides second. Metrics from same exact render; include actual parameters. Use no external codec library unless separately permitted and justified.

## Meilensteine

### M0 — Inventory / plan
Inspect worktree, available compiler/versions/CMake/JUCE/host/tools. Document in PLAN. Do not commit generated binaries unless requested. Resolve licensing and dependency availability; optional plugin builds should not block core.

### M1 — Core building blocks
CMake + unit test harness. DelayLine, smoothed params, normalized allpass lattice, AxisMixer with Givens rotations, LoopDamping, projections. Test A01–A10. Include unit test for lossless network (A11) when engine exists. Build and execute, not just generate.

### M2 — Functional single-engine core and measurements
Implement signal path, prepare/reset/process API, delay tables, wet/dry, input diffusion, preset table, CLI. Render initial 1–4D experiments; check measured decay and group delay. Tune documented defaults only if justified; do not silently replace topology with separate algorithms.

### M3 — Real-time parameter transitions / robustness
Dual bank and bounded clear, W motion readout, pre-delay crossfade, smooth parameters, allocation instrumentation. Stress test, block invariance, W isolation, sample rates, benchmark, sanitizers. Correct defects before plugin work.

### M4 — VST3 integration
Implement stable host params, state schema, processor, buses, lifecycle, tail/bypass. Build against pinned JUCE if available. UI wire all controls, presets, topology view. Run available scanner/validator and real host checks. If JUCE absent, keep core build green and provide exact missing dependency instructions; do not simulate a successful plugin build.

### M5 — Verification and final packaging
Run full test suite with documented flags. Review code for RT lock/allocations, alias handling, nonfinite states and parameter sanitation. Export representative IR metrics, ensure README examples work. Document exact paths to binaries produced. Summarize known issues, required steps for other OS and licensing decisions. Include a short list of experimental future directions: more advanced spring dispersion, physical 4D mesh, freeze, modulation, embedded port.
