# HyperSpace Reverb — Arbeitsplan (PLAN.md)

Stand: 2026-12-17. Jeder Punkt ist durch einen Befehl oder eine Datei nachprüfbar.

## M0 — Inventur (erledigt)

| Werkzeug | Gefunden |
|---|---|
| OS | Linux x86_64 (Ubuntu 24.04, Cloud-Container, kein Display, kein Audio-Device) |
| Compiler | GCC 13.3.0, Clang 18.1.3 |
| Build | CMake 3.28.3, Ninja 1.11.1 |
| JUCE | nicht vorinstalliert → Tag `9.0.7` (Commit `ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a`) lokal nach `third_party/JUCE` geklont (nicht eingecheckt) |
| X11/Freetype | libx11, libxext, freetype2, fontconfig Header vorhanden; Xrandr/Xcursor/Xinerama/ALSA/GTK/WebKit/curl **fehlen** → in JUCE per Compile-Definitions deaktiviert |
| Python | numpy vorhanden, scipy/matplotlib nicht → alle Messungen in C++ |
| Validator | pluginval nicht installiert → Build aus Quellcode in `third_party/` versuchen |
| Hosts/DAWs | keine |

## Meilensteine

- **M1** Core-Bausteine + Testharness: `DelayLine`, `ParamSmoother`, `AllpassLattice`, `AxisMixer`, `LoopDamping`, `StereoProjection`, `InputDiffusor`. Tests A01–A10. Prüfung: `ctest --test-dir build/core`.
- **M2** `FdnEngine`, `HyperSpaceReverb` (prepare/reset/process), Presets, CLI `hyperspace_render` (WAV I/O, Metriken JSON). Test A11, erste 1D–4D-IRs, RT60-Kalibrierung.
- **M3** Dual-Engine-Retune mit inkrementellem Löschen, W-Motion, Pre-Delay-Crossfade, Allokationszähler (A12), B1–B10, Stress, Sanitizer-Build (ASan/UBSan), Benchmark.
- **M4** JUCE-VST3 (`HyperSpaceReverb`), APVTS, State-Schema, Bypass-Crossfade, GUI mit Topologieansicht. Build + pluginval (falls baubar) + eigener Host-Test (State-Roundtrip, Render-Vergleich mit Core).
- **M5** Messmatrix nach TEST_PLAN C → `measurements/`, README, BUILD_STATUS, TEST_RESULTS, DECISIONS.

## Stand (2026-12-17)

| Meilenstein | Status | Nachweis |
|---|---|---|
| M1 | erledigt | A01–A10 bestanden |
| M2 | erledigt | A11 bestanden, `hyperspace_render`, IRs in `measurements/ir/` |
| M3 | erledigt | A12, B01–B10 bestanden; ASan/UBSan 29/29; Benchmark `measurements/benchmark.json` |
| M4 | erledigt (nur Linux) | VST3 gebaut; P01 bestanden; pluginval Strictness 10 SUCCESS; Steinberg-Validator 47/47 |
| M5 | erledigt | Messmatrix (69 Renderings), README, BUILD_STATUS, TEST_RESULTS, DECISIONS |

Offen: Windows/macOS-Builds, DAW-Tests, Hörtest. Details stehen in BUILD_STATUS.md.
