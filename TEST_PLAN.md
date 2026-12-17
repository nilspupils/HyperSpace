# HyperSpace Reverb — Testplan und Abnahmekriterien

## A. Mathematische Unit-Tests (keine JUCE-Abhängigkeit)

Use deterministic seeds, explicit tolerances, no fake tests or assertions disabled in Release. Use double references where helpful. CTest must return nonzero for failures.

| ID | Test | Criterion |
|---|---|---|
| A01 | DelayLine impulse, lengths 1/2/max, wraparound/reset | output exactly at specified delay, no lost/duplicated samples |
| A02 | AxisMixer explicit matrix via basis vectors at D=1,1.01,1.25,1.5,1.99,2,2.5,3,3.5,4 and random grid | max element error of A^T A−I <= 2e−6 float |
| A03 | Sample-varying dimensions and random vectors | relative squared norm error <= 1e−5 per stage/full mixer |
| A04 | Reachability from vertex 0/1 with inactive axes | after zero reset, unreachable line activity exactly zero or <= 1e−12 absolute; at D=4 all lines reached |
| A05 | Allpass static impulse/frequency response | reference transfer function agrees; magnitude error <= 0.1 dB over 50 Hz–0.45 fs (long enough IR) |
| A06 | Lattice state update at time-varying a | local energy identity relative/absolute error <= 1e−5 |
| A07 | Allpass dispersion | group-delay curve matches formula; with negative coefficients measured low-frequency group delay greater than HF |
| A08 | Loop damping static frequency response | max magnitude <= gi+numerical tolerance; stronger damping yields lower HF gain; DC gain gi |
| A09 | Stereo projection | normalized, cM dot cS≈0, W weights vanish for D<=3 |
| A10 | Parameter sanitation and smoothing | NaN/Inf/invalid ranges safe; exact endpoints; no dependence on callback count |
| A11 | Lossless diagnostic mode | balanced initial internal energy, no input, fixed delays, frozen allpasses and norm-preserving rotations; track energy of delay histories plus lattice states (not output taps); relative drift <= 0.5% over 5 s at 48 kHz |
| A12 | Real-time allocation instrumentation | zero heap allocations in process/setParameters, also during size retune and automation |

A11 is test-only. Never expose a unit-gain infinite feedback setting in production V1.

## B. Integration checks

1. Silence after reset gives exact zero or numerical noise below −120 dBFS. Finite output with extreme but valid parameter combinations.
2. Deterministic impulse renders with same seed/settings produce identical results within floating-point tolerance on same build.
3. Fixed settings, render with block sizes 1, 17, 64, 127, 256, 511, 1024, 2048 and changing block sequence: differences <=1e−5 absolute (same sample-rate). For automation, use identical sample-indexed control events and split blocks at events. Host block-quantized parameter delivery is a separate limitation.
4. In-place and out-of-place results agree. Mono, stereo, dual-mono, antiphase, zero-size blocks, maximum declared block, and illegal inputs tested where API supports them.
5. Dry endpoint: mix=0%, output=0 dB equals dry input within 1e−6 (after smoothing); wet endpoint: no dry feedthrough before first delayed wet signal. Width=0 gives equal left/right wet signals.
6. Reset and prepare to new sample rate: no stale samples, no out-of-range buffer access.
7. Test extreme automation over 120 seconds at 48 kHz with impulses, low-level white noise and sine: dimension ramps and alternating endpoints, damping, dispersion, decay, mix, size and wSize updates faster than retuning, W motion. All outputs/states finite; bounded memory and no allocations. Detect isolated transient jumps via waveform and compare to control render; quantify suspicious peaks and investigate. Do not equate any finite output with stable behaviour.
8. W Size and W Motion changes at fresh static D<=3 do not alter reachable output (within 1e−6 for same starting state). W Motion modifies outputs at D>3 with all else matched, without changing internal FDN states.
9. Rapidly shrink 4→1 then expand 1→4 under sustained sound: stale isolated energy must decay, no burst due to gain law, no hard resets or audible clicks.
10. Sample-rate matrix: 44.1, 48, 96, 192 kHz; defaults + extremes. Measure actual temporal scaling of delay and predelay, group-delay differences, and CPU. Do not demand identical high-frequency spectra across sample rates.

## C. Impulse response and acoustical analysis

CLI may measure offline with C++ or optional Python (offline only; document dependencies). Export WAV float32 or PCM24, plus CSV or JSON with units, sample rate, exact params/build identifier. No normalizing each IR before calculating absolute energy. Normalize only for plots explicitly labelled relative.

### Mandatory experiment matrix (48 kHz, with all controls matched)
- D=[1,1.5,2,2.5,3,3.5,4], size=50, decay=4 s, damping=0, dispersion=0, diffusion=0, mix=100%, predelay=0, output=0 dB, width=100, wMotion=0.
- Repeat D=1,2,3,4 with dispersion=80 and damping=35; repeat with high input diffusion.
- Render matched W-motion on/off at D=4; W-size low/default/high; minimum and maximum size at D=4.
- For reproducible excitation run L-only and R-only impulses with amplitude 0.25, plus mono impulse and seeded burst noise where needed.
- Render practical plate/ambient examples using factory presets and sustained harmonic signals synthesized locally. No copyrighted audio samples needed.

### Metrics and interpretation

- Peak/RMS, total energy, silence after tail, spectral centroid and frequency-band energy.
- Schroeder reverse-integrated squared impulse response, optionally average energy from independent channels/excitations (not amplitude). Ensure enough tail duration; stop fitting before numerical floor and truncated-tail bias. EDT from 0 to −10 dB x6; T20 fit −5..−25 dB x3; T30 fit −5..−35 dB x2. Report regression range and fit quality. No available dynamic range = unavailable metric, not zero RT60.
- Nominal RT60 validation with damping=dispersion=0, D≥2, size mid, decay=1/4/10 s: target T20 within ±20% after reasonable calibration. Investigate outliers and report exact measured values. Sparse 1D echoes may have irregular fit; report, don't silently omit. Damping should reduce HF-band T20 relative to low band at matched decay. Use documented octave or broad bands (e.g. 250 Hz, 1 kHz, 4 kHz).
- Echo density: choose fixed sliding window (e.g. 30 ms), fraction of |h| exceeding local RMS, normalized by Gaussian reference 0.3173; exclude all-zero windows; report window definition and arrival time. Optional occupancy metric at absolute threshold. Expect changing texture and often faster temporal densification as dimensions activate, but no universal monotonicity assumed. If D values sound/measure nearly identical, inspect reachability and delay mixing, not fake density gains.
- Stereo: wet-only interchannel correlation across a documented late window and side/mid energy; verify width control. 
- Dispersion: allpass phase/group-delay plot; confirm higher setting changes impulse/time structure without unintended frozen-coefficient magnitude changes in the allpass itself.
- W movement: spectrogram or time-varying readout under steady drone; verify no change to loop decay mechanism. 
- Compare IRs at matched metrics, preserve plots/CSV in `measurements/`. Do not claim accurate modelling of 4D acoustic field from these tests.

### Manual listening checklist
Listen at controlled levels using generated impulse, percussive signal, saw/pad/drone, white-noise burst. Evaluate ringing, discrete echoes, metallic dispersion, smoothness, excessive bass/high frequencies, stereo collapse, transition quality. Label listening tests manual/not run if audio playback unavailable. If a high-D result has objectionable coloration, tune base delays/injection diffusion and re-run all metrics.

## D. Robustness and performance

- Build Debug + Release; ASan/UBSan when supported. Run CTest for instrumented build.
- Benchmark release DSP only; 48 and 96 kHz, block 64 and 256, default and D=4/maximum dispersion, dual-engine size crossfade worst-case. Warm up, time many blocks, record CPU/OS/compiler flags, mean/p95/max callback time, real-time factor (CPU seconds/audio seconds), memory footprint. Exclude file I/O and allocations from timed process. Goal: real-time factor <0.25 single processing thread on tested modern desktop at 48 kHz, including typical automation. This is a target, not a universal hardware claim.
- Render at maximum decay for long duration (e.g. 120 s after bounded input) and test quiet tail. Test stress signal bounded 0.25 peak; document peaks and wet gain calibration. No runaway growth in fixed lossful settings.
- Verify reset/prepare failures for invalid sample rate/block limit; no use of uninitialized memory.
- Plugin validator and host tests per VST3_SPEC; verify state roundtrip by comparing parameter values/defaults and rendered fixed-setting output after reset; host-saved automation remains bound to IDs.
- UI inspect small/normal window and verify every exposed control. Avoid inaccessible controls and dead elements.

## Required verification report

TEST_RESULTS.md records timestamp, commit/environment, compiler, CMake config, sample rates, test counts, test ID, measured value/threshold, pass/fail/not run with reason, IR and benchmark paths, known limitations. BUILD_STATUS.md separately reports DSP binary, CLI binary, plugin format/platform/build path, and actual validator/host outcomes. If any gate fails, fix before claiming completion; if genuinely blocked, clearly declare the unresolved gate. Never label unmeasured metrics as passed.
