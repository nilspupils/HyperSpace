# HyperSpace Reverb — Projektspezifikation v1.0

## Vision

Experimenteller Stereo-Effekt für Synthesizer, Drones, Ambient und Sounddesign. Ein einziger Netzwerktyp verändert stufenlos seine **effektive Topologie** von 1D (linienartig) über 2D (flächenartig), 3D (raumartig) bis 4D (Tesserakt-inspiriert). Dimension, Dispersion, Dämpfung und Diffusion sind unabhängig. Keine bloße Überblendung aus vier getrennten Hallalgorithmen.

Dimensionalität ist ein Künstlerparameter, keine Behauptung über fraktale oder tatsächliche Raumdimension. Eine echte Feder hat mehrere Wellentypen; eine Platte ist dispersiv. Das FDN approximiert Klangmerkmale, nicht exakte Wellenfelder. Die 16 FDN-Zustände sind keine räumlich abgetastete 4D-Wellengleichung. Eine hohe Modendichte und ungewöhnliche Nachläufe sind Hypothesen, die durch Messungen/Hörversuche zu prüfen sind.

## Lieferumfang (verpflichtend)

- Portable C++-DSP-Bibliothek als statisches Target `hyperspace_dsp`.
- Echtzeit-Stereo-Plugin (VST3) mit JUCE; Standalone-Plugin-Build optional.
- CLI `hyperspace_render`: WAV-Eingabe, Testimpulse, deterministische Parameter, Stereo-WAV-Ausgabe und Messdaten.
- Automatisierte Unit-/Integrationstests über CTest ohne JUCE.
- Mindestens acht musikalische Werkspresets, dokumentierte Parameter, eindeutige Versionen.
- README.md, DECISIONS.md, TEST_RESULTS.md, BUILD_STATUS.md, PLAN.md.
- Optionale Offline-Forschung strikt abgetrennt (siehe DSP_ALGORITHM.md).

## Zielplattformen

Primär Desktop x64 Windows und Linux; macOS x64/arm64 nach verfügbarer Toolchain. Keine plattformspezifischen Annahmen im DSP-Core. Sample-Rates 44,1–192 kHz; 48 kHz Referenz. Blockgrößen 1–2048, beliebige Callback-Segmentierung. Mono-in → Stereo-out und Stereo-in → Stereo-out; kein Surround in v1. Float verarbeiten, Koeffizienten ggf. in double berechnen. Double-Hostmodus nur bewerben, wenn tatsächlich implementiert.

Für spätere Embedded-Portierung (z. B. Daisy/Teensy/Pico) Core modular halten; keine Garantie, dass Desktop-Konfiguration auf einem Mikrocontroller läuft. Keine Embedded-Integration in v1.

## Parametervertrag

Physikalische Werte im Core, normalisierte Hostwerte nur im Wrapper. Defaults gelten für Initialisierung und Reset-Preset.

| Feste ID | Bedeutung | Bereich | Default | Glättung |
|---|---|---|---|---|
| dimension | Achsenkopplung | 1–4 | 2.5 | 100 ms |
| size | Delay-Skalierung | 0–100 % | 50 % | Engine-Wechsel, DSP-Spezifikation |
| decay | Ziel-RT60 | 0.2–60 s (logarithmisch) | 4 s | 100 ms (log) |
| dispersion | Allpass-Dispersion | 0–100 % | 20 % | 100 ms |
| diffusion | Eingangsallpass-Mischung | 0–100 % | 70 % | 50 ms |
| damping | HF-Verluste | 0–100 % | 35 % | 100 ms |
| wSize | Länge der W-beeinflussten Delays | 0–100 % | 50 % | Engine-Wechsel |
| wMotion | W-Auslesebewegung | 0–100 % | 0 % | 100 ms |
| preDelay | Wet-Vorlauf | 0–200 ms | 20 ms | 30 ms Tap-Crossfade |
| width | Stereo-Seitenpegel | 0–100 % | 100 % | 30 ms |
| mix | Dry/Wet | 0–100 % | 35 % | 30 ms |
| output | Ausgangspegel | −24–+6 dB | 0 dB | 30 ms |

W-Parameter bei D=3 oder kleiner: wMotion hat dann keinerlei Wirkung; wSize darf den statischen, frisch initialisierten D≤3-Klang nicht beeinflussen. Bei Übergängen darf alte Energie weiter ausklingen. Size/Decay dürfen nicht unbeabsichtigt Dimension verändern.

## Klangziele und Presets

Startwerte für Dimension / Size / Decay / Dispersion / Diffusion / Damping / wMotion (alle übrigen Defaults, falls nicht angegeben):

| Preset | D | Size % | s | Disp % | Diff % | Damp % | W-Motion % |
|---|---:|---:|---:|---:|---:|---:|---:|
| Wire | 1 | 25 | 1.8 | 80 | 15 | 30 | 0 |
| Folded Spring | 1.5 | 35 | 3 | 90 | 35 | 25 | 0 |
| Silver Plate | 2 | 45 | 3.5 | 65 | 85 | 45 | 0 |
| Metal Chamber | 2.5 | 45 | 5 | 40 | 70 | 30 | 0 |
| Room | 3 | 25 | 1.1 | 0 | 55 | 60 | 0 |
| Cathedral | 3 | 85 | 9 | 4 | 95 | 35 | 0 |
| Event Horizon | 4 | 75 | 18 | 20 | 95 | 25 | 35 |
| Tesseract Drift | 3.6 | 90 | 30 | 40 | 90 | 40 | 70 |

Presetwerte sind zu prüfende Startpunkte, keine Klanggarantie. Erst nach dokumentierter Hör-/Messprüfung verändern. V1 ohne Shimmer, Freeze, Reverse, Pitch-Shifting. Sie sind spätere Erweiterungen, nicht Voraussetzung.

## Nichtfunktionale Anforderungen

Echtzeittauglichkeit, deterministische Verarbeitung, keine unkontrollierten Rückkopplungsspitzen, keine Klicks bei normalen Parameteränderungen, CPU-/Speicherbudget messen. Bei realen Musiksignalen muss Wet-Ausgang nutzbar und nicht nur theoretisch korrekt sein. Es gibt keine Garantie für subjektiven Klang ohne Hörtest.
