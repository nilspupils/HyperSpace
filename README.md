# HyperSpace Reverb

An experimental stereo reverb for synthesizers, drones, ambient and sound design. A single
16-line **hypercube feedback delay network (FDN)** continuously changes its effective topology
from **1D** (line) through 2D (square) and 3D (cube) to **4D** (tesseract-inspired). Dimension,
dispersion, damping and diffusion are independent controls. It is **not** a crossfade between
four separate reverbs.

"Dimension" is an artistic control, not a claim of physical 4D acoustics. The 16 FDN states are
not a sampled 4D wave equation.

![GUI](docs/gui_screenshot.png)

*(Screenshot of the Standalone build under Xvfb. The yellow bar comes from JUCE's Standalone
wrapper, not from the plugin.)*

## Status

| Part | Status |
|---|---|
| DSP core `hyperspace_dsp` (C++17, no JUCE) | built, 29/29 CTest cases pass (GCC 13 Release, GCC 13 Debug + ASan/UBSan, Clang 18 Release) |
| CLI `hyperspace_render` | built; renders WAV + JSON metrics reproducibly |
| VST3 `HyperSpace Reverb.vst3` (Linux x86-64) | built; pluginval 1.0.4 strictness 10 SUCCESS; Steinberg validator 47/47; own host test P01 70/70 |
| Standalone (optional) | built (Linux); only started as a screenshot under Xvfb, no audio device |
| Windows, macOS | **not built, not tested** (source and CMake are platform-neutral) |
| DAW hosts | **not tested** (none available) |
| Listening tests | **not done** (no audio playback in the build environment) |

Details: [BUILD_STATUS.md](BUILD_STATUS.md), [TEST_RESULTS.md](TEST_RESULTS.md),
[DECISIONS.md](DECISIONS.md).

## Architecture

```text
L/R -> sanitize -> pre-delay (30 ms tap crossfade) -> M/S -> input diffusors (4 Schroeder AP each)
    -> injection B (45°: vertex0 <- L-ish, vertex1 <- R-ish)          [DECISIONS D-07]
    -> 16 delay lines (one per hypercube vertex, bit0=X bit1=Y bit2=Z bit3=W)
         read -> 4 normalised allpass lattices (dispersion) -> taps
              -> loop gain g_i + one-pole HF damping
              -> orthogonal axis mixing A(D) = Rw Rz Ry Rx (Givens layers, 45°·g_k)
              -> write (+ injection)
    taps -> stereo projection C(D, W motion) -> dimension loudness compensation [D-08]
         -> width -> wet trim -> equal-power dry/wet -> output gain
```

* Couplings g_X = 1, g_Y = clamp(D−1), g_Z = clamp(D−2), g_W = clamp(D−3). At integer D, unused
  layers are an *exact* identity, so only 2/4/8/16 lines are reachable (test A04: exactly 0
  energy in unreachable lines).
* A(D) is orthogonal for every D (A02: max |AᵀA − I| = 3·10⁻⁷). Lossless test configuration:
  energy drift 4·10⁻⁶ over 5 s (A11).
* Loop gain from the target RT60, including the allpass group delay at 1 kHz: measured T20 within
  1–2 % of the target (C01).
* Two complete engines for click-free `size`/`wSize` changes (300 ms crossfade, bounded
  incremental clearing, no allocation) [D-10].
* W Motion modulates only the *readout* weights of the W vertices (0.13 Hz), never the feedback.

Source layout:

```text
include/hyperspace/   public, portable interfaces (Parameters, Presets, HyperSpaceReverb, components)
src/dsp/              core implementation (no JUCE, no OS API)
src/plugin/           JUCE processor, editor, topology view
tests/                CTest unit/integration tests (A01–A12, B01–B10, C01–C04, D01–D02), VST3 host test P01
tools/render/         hyperspace_render CLI, WAV I/O, IR metrics
tools/bench/          hyperspace_bench
measurements/         measurement script, summary.csv, JSON metrics, benchmark, validation logs
```

Core API (`include/hyperspace/HyperSpaceReverb.h`):

```cpp
hyperspace::HyperSpaceReverb rv;
rv.setParameters(params);                  // physical units, sanitised internally
rv.prepare({48000.0, 512});                // allocates; false for invalid specs
rv.process(inL, inR /*nullptr = mono*/, outL, outR, n);   // RT-safe, in-place allowed
```

## Parameters (stable IDs)

| ID | Name | Range | Default | Smoothing |
|---|---|---|---|---|
| `dimension` | Dimension | 1–4 | 2.5 | 100 ms |
| `size` | Size | 0–100 % (delay scale 0.25–4×) | 50 % | engine crossfade 300 ms |
| `decay` | Decay (RT60) | 0.2–60 s, logarithmic | 4 s | 100 ms in log domain |
| `dispersion` | Dispersion | 0–100 % | 20 % | 100 ms |
| `diffusion` | Diffusion | 0–100 % | 70 % | 50 ms |
| `damping` | Damping | 0–100 % | 35 % | 100 ms |
| `wSize` | W Size (W line scale 0.5–2×) | 0–100 % | 50 % | crossfade (D > 3) / in place (D ≤ 3) |
| `wMotion` | W Motion | 0–100 % | 0 % | 100 ms |
| `preDelay` | Pre-delay | 0–200 ms | 20 ms | 30 ms tap crossfade |
| `width` | Width | 0–100 % | 100 % | 30 ms |
| `mix` | Mix (equal power) | 0–100 % | 35 % | 30 ms |
| `output` | Output | −24…+6 dB | 0 dB | 30 ms |
| `bypass` | Bypass (plugin only) | off/on | off | 30 ms crossfade |

W Size and W Motion are inaudible at D ≤ 3 (B08: bit-identical output). The GUI shows them dimmed.

## Factory presets

`Init` (defaults) plus: Wire, Folded Spring, Silver Plate, Metal Chamber, Room, Cathedral,
Event Horizon, Tesseract Drift. The values come from PROJECT_SPEC.md (`src/dsp/Presets.cpp`).
They are starting points; they have **not been tuned by listening**.

## Build

Prerequisites: CMake ≥ 3.22, a C++17 compiler. The core needs nothing else and downloads nothing.

### DSP core, CLI, tests (no JUCE)

```bash
cmake -S . -B build/core -DHYPERSPACE_BUILD_PLUGIN=OFF -DHYPERSPACE_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
```
```bash
cmake --build build/core --config Release --parallel
```
```bash
ctest --test-dir build/core -C Release --output-on-failure
```

Sanitizers (GCC/Clang): add `-DHYPERSPACE_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug`.

### VST3 plugin (JUCE 9.0.7)

```bash
git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE third_party/JUCE
```
```bash
cmake -S . -B build/plugin -DHYPERSPACE_BUILD_PLUGIN=ON -DHYPERSPACE_JUCE_DIR=$PWD/third_party/JUCE -DHYPERSPACE_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
```
```bash
cmake --build build/plugin --config Release --parallel
```
```bash
ctest --test-dir build/plugin -C Release --output-on-failure
```

Optional: `-DHYPERSPACE_BUILD_STANDALONE=ON`. On a machine without a display, run the
plugin test via `xvfb-run -a ctest ...` (otherwise the editor part of P01 is reported as `NOT RUN`).

Output (Ninja/Makefile generator; multi-config generators add `Release/`):
`build/plugin/src/plugin/HyperSpaceReverb_artefacts/Release/VST3/HyperSpace Reverb.vst3`.
The build installs **nothing** globally. To use it, copy the bundle manually, e.g. to `~/.vst3/`
(Linux), `%COMMONPROGRAMFILES%\VST3\` (Windows) or `~/Library/Audio/Plug-Ins/VST3/` (macOS).
Only the Linux build was actually made and tested.

Platform notes (untested except Linux):
* **Linux:** packages per [JUCE Linux Dependencies](third_party/JUCE/docs/Linux%20Dependencies.md)
  (at least libx11-dev, libxext-dev, libfreetype-dev, libfontconfig1-dev; recommended libxrandr-dev,
  libxinerama-dev, libxcursor-dev, libxi-dev). Missing optional X11 headers are detected and the
  matching JUCE feature is switched off (DECISIONS D-03).
* **Windows:** Visual Studio 2019+: `cmake -S . -B build/plugin -G "Visual Studio 17 2022" ...`, then
  `cmake --build build/plugin --config Release`. Not tested.
* **macOS:** Xcode: `-G Xcode`, optionally `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Not tested.

## CLI

```bash
build/core/hyperspace_render --impulse --rate 48000 --duration 24 --dimension 4 --decay 4 --size 50 --dispersion 0 --diffusion 0 --damping 0 --mix 100 --predelay 0 --out ir_4d.wav --metrics ir_4d.json
```
```bash
build/core/hyperspace_render --input dry.wav --preset "Event Horizon" --tail 30 --out wet.wav
```

* Excitation: `--impulse` (amplitude 0.25), `--noise-burst --seed N`, `--drone` (synthesized
  sawtooth chord) or `--input file.wav` (mono/stereo, PCM16/24/32, float32/64).
* `--channel left|right|mono`, `--preset NAME|ID` (explicit options override it), `--block N`,
  `--format float32|pcm24|pcm16`, `--normalize` (audition only; metrics always come from the
  unnormalised render), `--list-presets`, `--help`.
* If the file's sample rate differs from `--rate`, the run is rejected (no resampling).
* Exit codes: 0 OK, 1 I/O or runtime error, 2 invalid arguments.

The metrics JSON contains build ID, exact parameters, line lengths, peak/RMS/energy, EDT/T20/T30
(with r² and fit range), band T20 (250 Hz / 1 kHz / 4 kHz), spectral centroid, echo-density profile,
late interchannel correlation and side/mid ratio.

Full measurement matrix: `measurements/run_matrix.sh` → `measurements/summary.csv`.

## Known limitations

* **Stereo balance:** with mono input the wet signal leans slightly right: −0.3 to −1.5 dB with
  presets/defaults, up to −2.3 dB with neutral settings at D ≤ 2 (DECISIONS D-07).
* **Dispersion:** four first-order lattices give about 0.8 ms LF group delay per pass at 100 %.
  Whether the spring/plate impression convinces has **not been checked by listening**.
* **Size change:** the new engine starts empty, so the old tail fades out within 300 ms instead of
  continuing to ring.
* Echo density does not rise strictly with D (at size 50 %, 3.5D reaches NED ≥ 0.9 earlier than
  4D). This is measured and reported, not hidden.
* Automation is taken over once per block (then smoothed per sample); no sample-accurate VST3
  automation.
* No double-precision host mode, no surround, no Shimmer/Freeze/Reverse/pitch.
* Windows/macOS builds, DAW tests and listening tests are missing.

## Experimental future directions

Stronger spring dispersion (more or multi-sample allpass stages, chirp cascades), a balanced
injection/readout for exact L/R symmetry, the physical D-dimensional waveguide mesh or FDTD model
as a separate offline research target (DSP_ALGORITHM §8), Freeze and modulation with dedicated
stability tests, and an embedded port (Daisy/Teensy/Pico) with reduced line lengths.

## License

No license has been chosen for the project's own code yet; that is the **owner's decision**.
JUCE is AGPLv3 or commercial; anyone distributing the plugin must meet one of those two licences
(DECISIONS D-01).
