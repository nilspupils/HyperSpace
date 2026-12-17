# HyperSpace Reverb — Build-Status (BUILD_STATUS.md)

Stand: 2026-12-17. Umgebung: Linux x86_64 (Ubuntu 24.04, Cloud-Container, 4 vCPU
Intel Xeon @ 2,3 GHz, kein Display außer Xvfb, kein Audiogerät, keine DAW).

## Toolchain

| Werkzeug | Version |
|---|---|
| GCC | 13.3.0 |
| Clang | 18.1.3 |
| CMake / Ninja | 3.28.3 / 1.11.1 |
| JUCE | 9.0.7 (`ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a`), lokal, nicht eingecheckt |
| pluginval | 1.0.4 (`ed19c2c16b57a6d94db391bea3ef4a80b769d5bf`), lokal aus Quellcode gebaut |
| Steinberg VST3 validator | vst3sdk 3.8.1 build 84 (`3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`), lokal gebaut |

## Erzeugte Binärdateien (Ninja, Single-Config, Pfade relativ zum Repository)

| Artefakt | Pfad | Build | Status |
|---|---|---|---|
| DSP-Bibliothek | `build/core/libhyperspace_dsp.a` | GCC Release `-O3` | gebaut |
| CLI | `build/core/hyperspace_render` | GCC Release | gebaut, Messmatrix ausgeführt |
| Tests | `build/core/hyperspace_tests` | GCC Release | 29/29 CTest bestanden |
| Benchmark | `build/core/hyperspace_bench` | GCC Release | ausgeführt |
| Tests (Sanitizer) | `build/asan/hyperspace_tests` | GCC Debug + ASan/UBSan | 29/29 bestanden, 0 Sanitizer-Meldungen |
| Tests (Clang) | `build/clang/hyperspace_tests` | Clang Release | 29/29 bestanden |
| **VST3** | `build/plugin/src/plugin/HyperSpaceReverb_artefacts/Release/VST3/HyperSpace Reverb.vst3` (`Contents/x86_64-linux/HyperSpace Reverb.so`, ELF x86-64) | GCC Release, LTO | **gebaut und validiert** |
| Standalone | `build/plugin/src/plugin/HyperSpaceReverb_artefacts/Release/Standalone/HyperSpace Reverb` | GCC Release | gebaut, unter Xvfb gestartet (Screenshot), ohne Audio |
| Host-Test | `build/plugin/src/plugin/hyperspace_plugin_hosttest_artefacts/Release/hyperspace_plugin_hosttest` | GCC Release | P01 bestanden |

Binärdateien werden nicht eingecheckt (`build/` steht in `.gitignore`).

## Plugin-Validierung (tatsächlich ausgeführt)

| Prüfung | Ergebnis | Log |
|---|---|---|
| pluginval 1.0.4, `--strictness-level 10 --validate-in-process`, Xvfb | **SUCCESS**: alle Gruppen bestanden, u. a. Scan, Open cold/warm, Info, Programs, Editor, Editor whilst processing, Audio processing, Non-releasing processing, State, State restoration, Automation, Editor automation, Parameters, Background-thread state, Parameter thread safety, Basic bus | `measurements/validation/pluginval_strictness10.txt` |
| Steinberg `validator` (vst3sdk 3.8.1) direkt auf das Bundle | **47 Tests bestanden, 0 fehlgeschlagen** | `measurements/validation/steinberg_vst3_validator.txt` |
| pluginval mit `--vst3validator` | Werkzeugproblem: pluginval 1.0.4 übergibt unter Linux den inneren `.so`-Pfad, der Validator 3.8 akzeptiert nur Bundle-Verzeichnisse („not a module directory"). Deshalb wurde der Validator separat ausgeführt (siehe oben). | — |
| Eigener VST3-Host-Test P01 (JUCE `VST3PluginFormat`, wie ein DAW-Host) | **70/70 bestanden**: Scan, Name/Hersteller, 12 Parameter + Bypass mit Defaults und automatisierbar, Tail 121,2 s, Latenz 0, Layouts Mono→Stereo und Stereo→Stereo (5.1 abgelehnt), Ausgabe **bitgleich** mit dem Core (Mono und Stereo), Mix 0 = Dry, Bypass = Dry nach Rampe, alle 9 Presets, State-Roundtrip in neue Instanz (bitgleiches Rendering), defekter State ignoriert, 40 Reinit-Zyklen bei 44,1–192 kHz und Blockgrößen 64–2048 inkl. Nullblöcke, Editor 3× öffnen/schließen/resizen (Xvfb) | `measurements/validation/ctest_plugin_P01.txt` |
| GUI-Sichtprüfung | Standalone unter Xvfb, Screenshot `docs/gui_screenshot.png`: alle 13 Bedienelemente, Preset-Auswahl, Topologieansicht, W-Inaktiv-Hinweis sichtbar | `docs/gui_screenshot.png` |

## Nicht geprüft

* Windows- und macOS-Builds (keine Toolchain vorhanden).
* Echte DAWs (keine verfügbar). Kompatibilität mit Reaper, Bitwig, Ableton usw. ist **nicht** belegt.
* Hörtests (keine Audiowiedergabe), Standalone mit echtem Audiogerät.
* Mehrere Bildschirme, HiDPI-Skalierung (Xvfb mit 1100×700, Skalierung 1).
