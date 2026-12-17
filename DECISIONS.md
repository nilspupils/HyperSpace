# HyperSpace Reverb — Entscheidungen und Abweichungen (DECISIONS.md)

Jede Entscheidung hat eine feste ID. „Abweichung" heißt, dass die normative Spezifikation bewusst
nicht wörtlich umgesetzt wurde, jeweils mit Begründung, Auswirkung und Test.

## Abhängigkeiten und Lizenzen

**D-01 JUCE 9.0.7 gepinnt.** Tag `9.0.7`, Commit `ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a`, lokal unter
`third_party/JUCE` (nicht eingecheckt, `.gitignore`). Übergabe per `-DHYPERSPACE_JUCE_DIR`; optional
`-DHYPERSPACE_FETCH_JUCE=ON` mit demselben Commit. Standard: kein Download.
*Lizenz:* JUCE-Module sind dual lizenziert, **AGPLv3 oder kommerzielle JUCE-9-Lizenz** (siehe
`third_party/JUCE/LICENSE.md`). Wer das Plugin weitergibt, muss entweder den Quellcode unter AGPLv3
bereitstellen oder eine kommerzielle JUCE-Lizenz besitzen. **Für das Gesamtprojekt wurde keine Lizenz
festgelegt; das entscheidet der Besitzer.** Der DSP-Core (`hyperspace_dsp`, CLI, Tests) enthält keinen
JUCE-Code und keinen Fremdcode.

**D-02 Validierungswerkzeuge nur lokal, nicht eingecheckt.** pluginval `v1.0.4`
(Commit `ed19c2c16b57a6d94db391bea3ef4a80b769d5bf`, GPLv3) und Steinberg vst3sdk `v3.8.1_build_84`
(Commit `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`, nur Ziel `validator`) wurden in `third_party/`
gebaut. Lokale Patches, nötig weil Header fehlten: pluginval mit `JUCE_PLUGINHOST_LADSPA=0` (kein
`ladspa.h`); vst3sdk baut nur `validator` (editorhost/audiohost brauchen GTK/JACK).

**D-03 Fehlende X11-Erweiterungsheader.** Im Container fehlen Xrandr, Xinerama, Xcursor und XInput2.
`src/plugin/CMakeLists.txt` prüft jeden Header und setzt nur bei Fehlen das passende
`JUCE_USE_*=0`. Auf einem normalen Linux-Entwicklungsrechner mit den `-dev`-Paketen bleiben alle
Funktionen aktiv. Auswirkung im Container-Build: keine Multi-Monitor-Infos, keine Cursor-Themes, keine
Touch-Eingabe. Audio ist nicht betroffen. ALSA/JACK sind ausgeschaltet (nur das optionale Standalone
wäre betroffen; im Container gibt es kein Audiogerät).

## DSP

**D-04 Linearer Rampensmoother mit fester Rampenzeit.** Ausgeführt pro Sample, exakte Endpunkte,
unabhängig von Blockgröße und Callback-Anzahl (Test A10, B03 bitgenau). Decay wird im
log(RT60)-Bereich geglättet. Mischer- und Projektionskoeffizienten werden pro Sample neu berechnet,
solange sich D oder W-Motion ändert (sonst gecacht). Allpass-, Dämpfungs- und Loop-Gain-Koeffizienten
alle 16 Samples nach globalem Sample-Zähler.

**D-05 Allpass-Schrittweite m = round(fs/48 kHz).** Die Dispersionsstufen nutzen die in §5 erlaubte
Mehrsample-Lattice H = (a + z^-m)/(1 + a z^-m). Bei 96/192 kHz ist die Form damit in Sekunden
identisch zu 48 kHz (m = 2/4), bei 44,1 kHz ist m = 1 (8 % kürzer). Die Grundverzögerung
(4 · m Samples bei a = 0) geht in die Loop-Gain-Berechnung ein. Test A05/A07 (m = 1, 2, 4), B10.

**D-06 Vier Dispersionsstufen beibehalten.** Gemessen: Gruppenlaufzeit der Kaskade bei 100 %
0,84 ms bei 100 Hz gegenüber 0,05 ms bei 8 kHz pro Durchlauf (A07). Über viele Umläufe ändert das
die Zeitstruktur deutlich (C03: relative Wellenformdifferenz 1,44 bei unveränderter Energie, −0,01 dB).
Ob das für einen hörbaren „Feder-Chirp" reicht, ist **nicht durch Hörtest geprüft** (siehe
Einschränkungen). Mehr Stufen kosten CPU linear. Koeffizienten je Vertex deterministisch um ±3 % variiert.

**D-07 Abweichung: Eingangsprojektion B um 45° gedreht.** Spezifikation: m → Vertex 0, s → Vertex 1.
*Gemessen* damit: Mono-Eingang erzeugte 3,4–4,4 dB mehr Energie links als rechts (D = 1…4), weil bei
D = 1 der linke Ausgang exakt Leitung 0 und der rechte exakt Leitung 1 ist und Mono nur Leitung 0
speiste. *Umsetzung:* Vertex 0 ← (m+s)/√2, Vertex 1 ← (m−s)/√2 (entspricht L → 0, R → 1). B bleibt
auf seinen beiden Nicht-Null-Zeilen orthonormal, alle anderen Zeilen sind exakt 0; Erreichbarkeit,
Diffusion (weiterhin auf M/S) und Losslessness sind unverändert (A04, A11). *Ergebnis:*
−1,37…−0,25 dB bei Default-Einstellungen, −0,33…−1,46 dB bei den Presets (nur Wet), bis −2,3 dB in
neutralen Messungen (Diffusion = Dispersion = Dämpfung = 0, D ≤ 2). Die verbleibende leichte
Rechtslastigkeit kommt von der Asymmetrie der vorgeschriebenen Givens-Rotation [[c, s], [−s, c]]
zusammen mit korrelierten Leitungen. Sie bleibt als **bekannte Einschränkung**, weil eine
Spiegelung statt Rotation die normative Mischerdefinition ändern würde. Test C04 prüft
|L/R| ≤ 1,5 dB; dieses Kriterium stammt vom Projekt, nicht aus TEST_PLAN.

**D-08 Dimensionsabhängige Ausgangsverstärkung (in §4 erlaubt).** Ohne Kompensation fiel der
Wet-Pegel von D = 1 bis D = 4 um 10,6 dB, weil sich die Energie auf bis zu 16 Leitungen verteilt
und ‖c‖ = 1 gilt. Kompensation: g = √(Σ wᵢ²/2) aus den unmodulierten Gewichten, begrenzt auf [1, √8],
aus dem geglätteten D abgeleitet. Danach liegt die Spanne bei 1,6 dB (neutrale IR). Test A09.

**D-09 Wet-Trim 0,6 und Einspeisung 0,35.** Kalibrierung: Default-Preset (Decay 4 s), Mono-Impuls
0,25, Wet-Energie ≈ −3 dB relativ zur Impulsenergie. Bei 60 s RT60 ergibt 1 s Rauschen mit Spitze
0,25 einen Ausgangsspitzenwert von 0,31 (D01). Lange Decays sind lauter als kurze, wie bei jedem
Hall. Es gibt keine AGC und kein Clipping im Netzwerk.

**D-10 Retune-Zustandsautomat (§3).** Zwei vollständig vorallokierte Engines. Eine neue Size bzw.
eine W-Size-Änderung bei D > 3 läuft so ab: inaktive Engine bekommt die neuen Längen und wird
inkrementell gelöscht (4096 Samples pro 16-Sample-Tick, ≤ 25 ms), dann folgt ein linearer
**300-ms**-Crossfade der kompletten Wet-Taps. Weitere Änderungen werden zusammengefasst und nach
Ende der Transition übernommen. *Bei D ≤ 3* ändert eine reine W-Size-Änderung nur die (exakt
isolierten und unhörbaren) W-Leitungen der aktiven Engine. Während die W-Leitungen gelöscht werden,
bleibt D auf ≤ 3 begrenzt (typisch < 25 ms), damit beim Aktivieren kein Gewichtssprung entsteht.
Dokumentierte Nebenwirkung: Beim Crossfade startet die neue Engine leer, der alte Nachhall
verschwindet mit dem Fade (Nachhallreduktion für ~300 ms). Tests A12, B03, B07, B08.

**D-11 Delay-Längen.** Mᵢ nach §3, danach deterministisch paarweise verschieden gemacht (Duplikat
+1 Sample). Keine Primzahl-Suche. Bei 48 kHz, Size 50 %, W-Size 50 %:
`[1118, 1522, 1781, 2011, 2270, 2549, 2875, 3250, 3509, 3835, 3998, 4315, 4661, 4862, 5266, 5467]`.
Die CLI schreibt die tatsächlichen Längen in jede Metrik-JSON.

**D-12 Denormals.** Im Core x86-SSE-FTZ/DAZ mit Scope in `process()` (der vorige Modus wird
wiederhergestellt). Plugin zusätzlich `juce::ScopedNoDenormals`. Exakte Nulleingaben bleiben exakt 0 (B01).

**D-13 Fehlereindämmung.** Eingaben werden sanitisiert (NaN/Inf → 0), Parameter sanitisiert. Ist
der Wet-Ausgang trotzdem nicht endlich, wird Wet stummgeschaltet und das Netz begrenzt neu
initialisiert; ein Zähler `diagnostics().faults` hält das fest. In allen Tests ist der Zähler 0.

**D-14 Abtastratenbereich.** `prepare()` akzeptiert 16–192 kHz. Spezifiziert und getestet sind
44,1/48/96/192 kHz. Ungültige Raten oder Blockgrößen liefern `false`. Das Plugin reicht dann den
trockenen Pfad unverändert durch.

## Plugin

**D-15 Kennungen (fest, nie ändern).** Hersteller-Platzhalter „HyperSpace Dev", Manufacturer-Code
`Hspd`, Plugin-Code `Hsrv`, Bundle-ID `dev.hyperspace.reverb`, VST3-Kategorie `Fx|Reverb`. Parameter-IDs
wie in PROJECT_SPEC plus `bypass`, alle mit ParameterID-Version 1. State-Schema 1: APVTS-XML plus
`schemaVersion`, `pluginVersion`, `presetId`.

**D-16 Bypass.** Eigener Host-Bypass-Parameter mit 30-ms-Crossfade zum trockenen Signal. Der Core
läuft im Bypass weiter (Nachhall bleibt intern erhalten, kein Sprung beim Wiedereinschalten; die CPU
läuft weiter). Tail-Policy: `getTailLengthSeconds()` = 121,2 s (0,2 s Pre-Delay + 2 · 60 s RT60 +
1 s längste Schleife), konservativ und konstant.

**D-17 Automation.** Parameter werden blockweise aus den atomaren APVTS-Werten übernommen und im
Core pro Sample geglättet. Sample-genaue VST3-Automation wird **nicht** beworben.

**D-18 Preset-Auswahl im Host.** Neun Programme: „Init" (Defaults) plus die acht Spezifikations-Presets.
Eine erneute Auswahl des gerade aktiven Programms ist in VST3-Hosts ein No-Op (Host-Verhalten,
in P01 berücksichtigt).

## Werkzeuge

**D-19 Metriken in C++.** scipy/matplotlib fehlen. Alle Metriken (Schroeder EDT/T20/T30 mit r²
und Abschneide-Prüfung, Oktavband-T20 per RBJ-Bandpass, NED nach Abel/Huang mit 30-ms-Rechteckfenster
und 10-ms-Hop, Spektralschwerpunkt per FFT, Late-Window-Korrelation) liegen in `tools/render/Metrics.cpp`.
Ein Fit gilt als nicht verfügbar, wenn der Rest nach dem Fit-Ende kürzer als RT/2 ist oder der
Bereich nicht erreicht wird. Die CLI weist doppelte Optionen ab. Das Messskript überschreibt deshalb
Basiswerte statt Optionen zu wiederholen.
