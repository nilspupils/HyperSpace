# HyperSpace Reverb — Start-Prompt für Claude Code

## Verwendung

1. Einen leeren Projektordner namens `HyperSpaceReverb` erstellen. Alle Markdown-Dateien aus diesem Paket gemeinsam in dessen Wurzel kopieren.
2. Claude Code in diesem Ordner starten (z. B. im Terminal mit `claude`, sofern installiert).
3. Den folgenden Prompt einfügen. `CLAUDE.md` ist die dauerhafte Arbeitsanweisung für das Repository.

## Prompt (vollständig kopieren)

> Du bist Senior Audio-DSP-Entwickler, C++-Architekt und JUCE/VST3-Entwickler. Implementiere **HyperSpace Reverb**, ein originales, experimentelles Stereo-Reverb mit einem stufenlos von 1D bis 4D veränderbaren Netzwerk. Ziel sind musikalisch überzeugende Spring-, Plate-, Room- und hypothetische Hyperspace-Texturen sowie sämtliche Zwischenformen.
>
> Lies zunächst CLAUDE.md, PROJECT_SPEC.md, DSP_ALGORITHM.md, VST3_SPEC.md, TEST_PLAN.md und BUILD_AND_WORKFLOW.md vollständig. Diese Dateien sind normative Vorgaben. REFERENCES.md liefert Hintergrundliteratur. Implementiere nicht bloß eine Beschreibung, einen Prototyp mit Platzhaltern oder vier überblendete Presets: liefere tatsächlich ausführbaren C++-Code mit einem gemeinsamen, energieerhaltend gekoppelten FDN, einer unabhängig von JUCE nutzbaren DSP-Bibliothek und einem VST3-Plugin. Die Kernarchitektur und Qualitätskriterien sind in den Spezifikationen festgelegt.
>
> Prüfe den vorhandenen Projektzustand, Compiler, CMake, JUCE-Verfügbarkeit und Plattform. Erstelle PLAN.md als kurzen nachprüfbaren Arbeitsplan, danach arbeite die Meilensteine in BUILD_AND_WORKFLOW.md in Reihenfolge ab. Beginne mit dem DSP-Kern, validiere die mathematischen Eigenschaften durch automatisierte Tests und Impulsantworten und implementiere erst dann den Plugin-Wrapper und eine klare, eigenständige GUI. Verwende C++17 oder höher, CMake und JUCE ausschließlich für Plugin und GUI. Kein unfreier Fremdcode, keine proprietären Reverb-Algorithmen und keine vorgetäuschten Tests. Nutze eine festgelegte, nachvollziehbare JUCE-Version. Keine Systeminstallationen oder Änderungen außerhalb des Projektordners ohne Zustimmung.
>
> Triff reversible Implementierungsentscheidungen selbstständig, dokumentiere sie in DECISIONS.md und frage nur bei echten Blockern. Arbeite auch nach einem fehlgeschlagenen Test weiter: Fehler reproduzieren, Ursache beheben, Test erneut ausführen. Wenn der Plugin-Build mangels Abhängigkeiten blockiert ist, stelle mindestens den vollständig gebauten, getesteten Standalone-DSP und den vorhandenen Plugin-Quellcode bereit und erkläre die konkreten fehlenden Voraussetzungen. Behaupte niemals, ein nicht gebautes Plugin sei fertig oder ein nicht ausgeführter Test bestanden.
>
> Liefere DSP-Quellcode, Plugin-Quellcode, CMake-Konfiguration, Testprogramme, CLI für WAV-Render und Messungen, Presets, README.md, BUILD_STATUS.md, TEST_RESULTS.md und nachvollziehbare Messdaten. Erzeuge, sofern in der Umgebung möglich, ein funktionsfähiges VST3-Build für die aktuelle Plattform. Priorisiere Stabilität, sauberes Automationsverhalten, Audiothread-Sicherheit, reproduzierbare Ergebnisse und verständlichen Code vor Zusatzfunktionen. Verwende die Abnahmekriterien aus TEST_PLAN.md. Verändere die normative Spezifikation nicht stillschweigend; bei mathematisch oder technisch notwendigen Abweichungen erläutere die Änderung, Auswirkungen und Tests.
>
> Beginne jetzt mit der Umsetzung. Beende die Arbeit nicht nach dem Plan, sondern führe die Implementierung und alle lokal möglichen Prüfungen durch. Gib zum Schluss konkrete Build-Befehle, erzeugte Dateien, bestandene und nicht ausgeführte Prüfungen sowie die verbleibenden Einschränkungen an.

## Was dieses Paket ist

Eine ausführbare Projektanweisung, **kein bereits kompiliertes Plugin**. Ziel der ersten Version ist ein geometrisch inspiriertes FDN; ein exakter physikalischer 4D-Simulator ist ein getrenntes Forschungsziel. VST meint hier VST3, nicht VST2.
