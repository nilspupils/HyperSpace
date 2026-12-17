# HyperSpace Reverb — Testergebnisse (TEST_RESULTS.md)

* **Zeitpunkt:** 2026-12-17, ca. 08:45 UTC (letzter vollständiger Lauf)
* **Stand:** HyperSpace Reverb 1.0.0, erster Commit dieses Repositories (Build-ID in den Metrik-JSON: `1.0.0`, da beim Lauf noch kein Commit existierte)
* **Umgebung:** Linux x86_64, Ubuntu 24.04, 4 vCPU Intel Xeon @ 2,3 GHz (VM), GCC 13.3.0, Clang 18.1.3, CMake 3.28.3, Ninja
* **CMake-Konfigurationen:** `build/core` (GCC Release, `-DHYPERSPACE_BUILD_PLUGIN=OFF`), `build/asan` (GCC Debug, `-DHYPERSPACE_SANITIZE=ON`),
  `build/clang` (Clang Release), `build/plugin` (GCC Release, JUCE 9.0.7, `-DHYPERSPACE_BUILD_STANDALONE=ON`)
* **Abtastraten:** 48 kHz Referenz; 44,1/96/192 kHz in B10, P01

## Zusammenfassung

| Lauf | Ergebnis | Log |
|---|---|---|
| CTest Core, GCC Release | **29/29 bestanden** (28 Test-IDs + Registry-Prüfung) | `measurements/validation/ctest_core_release.txt` |
| CTest Core, GCC Debug + ASan/UBSan | **29/29 bestanden**, 0 Sanitizer-Meldungen | `measurements/validation/ctest_core_debug_asan_ubsan.txt` |
| CTest Core, Clang 18 Release | **29/29 bestanden** | `measurements/validation/ctest_core_clang_release.txt` |
| CTest Plugin-Build (Core + P01), Xvfb | **30/30 bestanden** | `measurements/validation/ctest_plugin_P01.txt` |
| pluginval 1.0.4 Strictness 10 | **SUCCESS** | `measurements/validation/pluginval_strictness10.txt` |
| Steinberg VST3 validator 3.8.1 | **47/47 bestanden** | `measurements/validation/steinberg_vst3_validator.txt` |
| Alle Messwerte der Einzeltests | — | `measurements/validation/hyperspace_tests_release_full.txt` |

Jede ID ist ein eigener CTest-Fall. Der Test `registry` schlägt fehl, wenn eine ID nicht
implementiert ist, und ein Test ohne Prüfungen gilt als fehlgeschlagen.

## A — Mathematische Unit-Tests

| ID | Messwert | Kriterium | Ergebnis |
|---|---|---|---|
| A01 | Delay exakt für M = 1, 2, 7, max; Wraparound; Reset; inkrementelles Löschen | exakt | bestanden |
| A02 | max \|AᵀA − I\| = 3,0·10⁻⁷ (210 D-Werte) | ≤ 2·10⁻⁶ | bestanden |
| A03 | rel. Normfehler 3,6·10⁻⁷ (voll), 1,5·10⁻⁷ (Einzelschicht) | ≤ 10⁻⁵ | bestanden |
| A04 | Energie unerreichbarer Leitungen = 0 (exakt) bei D = 1/1,5/2/2,5/3; alle 16 erreicht bei D = 3,2 und 4 | ≤ 10⁻¹² | bestanden |
| A05 | \|H\|-Fehler 7·10⁻⁷ dB, komplex 9·10⁻⁸ (a ∈ {−0,95…0,9}, m = 1/2/4) | ≤ 0,1 dB | bestanden |
| A06 | Energieidentität rel. 2,7·10⁻⁷ bei a pro Sample zufällig | ≤ 10⁻⁵ | bestanden |
| A07 | Gruppenlaufzeit rel. 1,2·10⁻⁶; LF > HF; Kaskade 100 %: 0,84 ms @100 Hz, 0,046 ms @8 kHz | ≤ 10⁻³ | bestanden |
| A08 | max \|H\| = 0,9 = g; DC = g; \|H(10 kHz)\| 0,90 → 0,70 → 0,39 → 0,12 (Damping 0/35/70/100 %) | ≤ g + 10⁻⁵, fallend | bestanden |
| A09 | \|‖c‖² − 1\| = 1,2·10⁻⁷, cM·cS = 0; W-Gewichte exakt 0 bei D ≤ 3; Kompensation ∈ [1, √8] | ≤ 10⁻⁶ | bestanden |
| A10 | NaN/±Inf → Default, Clamp, exakte Endpunkte; 1 Aufruf vs. 48 000 Aufrufe: Differenz 0 | exakt | bestanden |
| A11 | Energiedrift 3,6·10⁻⁶ (statisch D = 4), 1,1·10⁻⁶ (D pro Sample variiert), Stride 1 und 2, 5 s | ≤ 0,5 % | bestanden |
| A12 | 0 Heap-Allokationen in 600 automatisierten Blöcken (42 Retunes, Presets, Größen 1–2048, Mono/Stereo) | = 0 | bestanden |

## B — Integration

| ID | Messwert | Kriterium | Ergebnis |
|---|---|---|---|
| B01 | Stille nach Reset exakt 0; 40 extreme Eckkombinationen endlich (max. Spitze 2,97 bei Rauschen mit Spitze 0,25) | endlich | bestanden |
| B02 | zwei Renderings bitgleich | identisch | bestanden |
| B03 | Blockgrößen 1/17/64/127/256/511/1024/2048 + wechselnde Folge: max. Differenz **0** (fest und mit Sample-indizierter Automation inkl. Retunes) | ≤ 10⁻⁵ | bestanden |
| B04 | In-place = out-of-place; Mono = Dual-Mono (bitgleich); Antiphase endlich; n = 0 und Null-Ausgänge No-op; Block > maxBlock; NaN/Inf/Denormal-Eingang → endlich, 0 Faults | exakt | bestanden |
| B05 | Mix 0 = Dry (Differenz 0, auch nach Rampe 35 → 0); Mix 100: 0 vor erstem Loop-Delay (1118 Samples); Width 0 → L = R | ≤ 10⁻⁶ | bestanden |
| B06 | Reset/Prepare 48 → 96 kHz ohne alte Samples; ungültige Raten/Blockgrößen abgelehnt | — | bestanden |
| B07 | 120 s Stress (Impulse, Rauschen, Sinus; Automation alle 50 ms; 393 Retunes): endlich, 0 Faults, Spitze 0,257; max. Sprung 0,259 vs. Kontrolle 0,191 | Spitze < 2, Sprung ≤ 2× Kontrolle + 0,05 | bestanden |
| B08 | W-Size/W-Motion bei D = 1/2/2,6/3 statisch und live: Differenz **0**, 0 Retunes; D = 4: W-Motion ändert Ausgang (0,045), FDN-Zustand identisch | ≤ 10⁻⁶ | bestanden |
| B09 | 4 → 1 → 4 unter Rauschen: max. 10-ms-RMS nach Wechsel 0,0187 vs. stationär 0,0191; isolierte Leitungen nach 15 s: 5·10⁻²⁴ | ≤ +6 dB | bestanden |
| B10 | Ankunft Pre-Delay + M₀ exakt bei 44,1/48/96/192 kHz (123,4 ms bzw. 193,2 ms); T20 4,003–4,010 s bei allen Raten; Leitungslängen in ms gleich ±1 Sample | ±1 Sample, ±10 % | bestanden |

CPU pro Abtastrate siehe Abschnitt D (Benchmark).

## C — Akustik

| ID | Messwert | Kriterium | Ergebnis |
|---|---|---|---|
| C01 | T20 bei Ziel 1/4/10 s, D = 2/3/4: 1,001/1,020/0,992; 4,000/4,010/4,053; 10,000/10,002/10,018 s (r² ≥ 0,999) | ±20 % | bestanden |
| C02 | T20 250 Hz / 4 kHz: Damping 0 %: 4,02/4,01 s; 35 %: 3,91/1,91 s; 70 %: 3,64/0,96 s | HF < LF, mit Damping fallend | bestanden |
| C03 | Dispersion 0 vs. 80 %: rel. Wellenformdifferenz 1,44, Energieänderung −0,01 dB, T20 3,97 s | > 0,5; \|ΔE\| ≤ 1,5 dB | bestanden |
| C04 | L/R-Energie Mono-Impuls: D = 1…4: −1,37…−0,25 dB; Presets (nur Wet): −0,33…−1,46 dB; Width 0/50/100 %: Side/Mid −∞/−4,5/+1,5 dB | \|x\| ≤ 1,5 dB (Projektkriterium) | bestanden, **knapp** |

### Messmatrix (TEST_PLAN §C)

`measurements/run_matrix.sh` erzeugt 69 Renderings bei 48 kHz (Float32-WAV, nicht eingecheckt) mit
JSON-Metriken (`measurements/ir/*.json`, eingecheckt) und `measurements/summary.csv`. Wichtige Werte
(neutral: Size 50, Decay 4 s, Dämpfung = Dispersion = Diffusion = 0, Mix 100, Mono-Impuls 0,25):

| D | T20 [s] | EDT [s] | NED-Mischzeit (≥ 0,9) [s] | NED bei 300 ms | Late-Korrelation | L/R [dB] |
|---|---|---|---|---|---|---|
| 1 | 4,000 | 4,004 | nie (bis 3 s) | 0,02 | −0,24 | −2,05 |
| 1,5 | 4,001 | 4,037 | 1,86 | 0,23 | −0,24 | −2,03 |
| 2 | 4,000 | 4,034 | 1,09 | 0,25 | −0,18 | −2,09 |
| 2,5 | 4,020 | 4,104 | 0,65 | 0,59 | −0,17 | −1,87 |
| 3 | 4,010 | 4,120 | 0,54 | 0,64 | −0,12 | −1,67 |
| 3,5 | 4,057 | 4,047 | 0,50 | 0,66 | −0,12 | −1,32 |
| 4 | 4,053 | 4,214 | 0,73 | 0,57 | −0,09 | −0,93 |

Interpretation: Das Echo wird mit der Dimension deutlich schneller dicht (1D bleibt spärlich, wie
erwartet). Der Zusammenhang ist aber nicht streng monoton: 4D mischt bei Size 50 % langsamer als
3,5D, weil die W-Leitungen am längsten sind (bei W-Size 0 %: Mischzeit 0,25 s). Mit Diffusion 95 %
liegt die Mischzeit bei 0,12–0,56 s. Dämpfung 35 % + Dispersion 80 % verkürzt T20 bei 4 kHz auf
1,66–2,23 s (250 Hz: 3,81–3,90 s); Breitband-T20 3,09–3,14 s. Pegelspanne D = 1…4 (neutral) nach
Kompensation 1,6 dB (vorher 10,6 dB, DECISIONS D-08).

## D — Robustheit und Performance

| ID | Messwert | Kriterium | Ergebnis |
|---|---|---|---|
| D01 | Decay 60 s, D = 4, Size 100, Dispersion 100, 1 s Rauschen (0,25) → 120 s: endlich, Spitze 0,305; Energieabfall 2–12 s → 50–60 s: 47,8 dB (Erwartung ≈ 48 dB); 50–60 → 110–120 s: 60,1 dB | kein Aufschaukeln | bestanden |
| D02 | Unvorbereitet: Durchreichen; ungültiges prepare → unvorbereitet; Reset ohne prepare harmlos | — | bestanden |

Benchmark (`build/core/hyperspace_bench --seconds 20`, GCC Release `-O3`, 1 s Aufwärmen, ohne I/O,
`measurements/benchmark.json`):

| Konfiguration | fs | Block | Mittel [µs] | p95 [µs] | RTF |
|---|---|---|---|---|---|
| Default | 48k | 64 / 256 | 11,0 / 43,2 | 14,3 / 56,7 | 0,008 / 0,008 |
| D = 4, Dispersion 100, Automation | 48k | 64 / 256 | 15,5 / 62,1 | 15,5 / 77,0 | 0,012 / 0,012 |
| Dual-Engine-Crossfade dauerhaft | 48k | 64 / 256 | 20,6 / 82,5 | 21,1 / 98,7 | 0,016 / 0,016 |
| Default | 96k | 64 / 256 | 10,8 / 43,0 | 10,9 / 57,0 | 0,016 / 0,016 |
| D = 4, Dispersion 100, Automation | 96k | 64 / 256 | 15,6 / 62,2 | 16,0 / 77,1 | 0,023 / 0,023 |
| Dual-Engine-Crossfade dauerhaft | 96k | 64 / 256 | 20,7 / 82,7 | 21,3 / 99,6 | 0,031 / 0,031 |

Ziel RTF < 0,25 erfüllt (schlechtester Fall 0,031). Einzelne Maxima bis 0,28 ms pro Block stammen aus
der Prozessplanung der VM. Delay-Speicher beider Engines bei 48 kHz: 2,86 MB (linear mit fs).

## Nicht ausgeführt

| Prüfung | Grund |
|---|---|
| Manuelle Hör-Checkliste (TEST_PLAN §C) | keine Audiowiedergabe in der Umgebung, **nicht durchgeführt** |
| Spektrogramm/Plots (W-Motion unter Drone, Allpass-Phase) | kein Plot-Werkzeug (matplotlib fehlt); W-Motion mit Drone gerendert (`preset_*_drone.json`), die Wirkung ist über B08 numerisch belegt |
| DAW-Hosttests, Windows, macOS | nicht verfügbar |
| pluginval → integrierter VST3-Validator | Werkzeuginkompatibilität (BUILD_STATUS.md); Validator separat ausgeführt: 47/47 |
