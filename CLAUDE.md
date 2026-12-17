# HyperSpace Reverb — Repository Instructions

## Auftrag und Quellenhierarchie

- Normativ: PROJECT_SPEC.md (Umfang), DSP_ALGORITHM.md (Signalverarbeitung), VST3_SPEC.md (Plugin), TEST_PLAN.md (Abnahme), BUILD_AND_WORKFLOW.md (Build und Reihenfolge).
- START_HERE.md ist der Einstieg; REFERENCES.md dient der Recherche.
- Bei Widersprüchen haben Sicherheits-/Echtzeitanforderungen und mathematisch geprüfte Stabilität Vorrang. Abweichungen in DECISIONS.md erklären.
- Projektname: HyperSpace Reverb. Eigenständiges Design; keine Nachahmung eines kommerziellen Plugin-Interfaces.

## Entwicklungsregeln

- C++17+; DSP-Core ohne JUCE, Betriebssystem-API, GUI, Netzwerk und dynamische Abhängigkeiten.
- RAII, klare Besitzverhältnisse, kleine testbare Komponenten, explizite Einheiten und Sample-Rate-Bezug. Kommentare erklären Algorithmen und Invarianten, nicht triviale Syntax.
- Kein malloc/new, Lock, File-I/O, Logging, GUI-Zugriff, Schlafen oder unbeschränktes Arbeiten im Audiothread; Speicher vorab in prepare(). Keine Ausnahmen aus Echtzeitfunktionen.
- Keine zufällige Änderung der Delay-Längen bei jedem Build; deterministische Seeds und reproduzierbare Tests.
- Parameter validieren (NaN/Inf mit Default ersetzen; dann clamp), glätten und blockgrößenunabhängig anwenden. Keine abrupten Filter-/Delay-Wechsel. Keine Denormals.
- Bei Fehlern nicht still Werte kaschieren oder dauerhaft Clipping in den Feedbackpfad einbauen. Fehlerursache beheben; Schutzmaßnahmen transparent machen.
- Keine externen Downloads beim Core-Build. JUCE optional, auf konkretes Release/Commit pinnen und Lizenzbedingungen dokumentieren. Keine pauschale Lizenzzusage für das Gesamtprojekt ohne Entscheidung des Besitzers.
- Keine Änderungen außerhalb des Worktrees oder ungefragte Veröffentlichung. Nicht vorhandene Tools/Plattformen als nicht getestet markieren.
- Alle öffentlichen Parameter, Presets und Tests mit festen IDs. Hostkompatibilität bei späteren Änderungen wahren.

## Arbeitsweise

1. Repository und Tools prüfen; PLAN.md erstellen.
2. DSP-Tests und Komponenten in logischen, überprüfbaren Schritten entwickeln.
3. Nach jedem Meilenstein lokal bauen und Tests ausführen, Ergebnisse festhalten.
4. Plugin erst auf stabilem Core aufsetzen; bei Fehlern auf Core zurückführen, nicht duplizieren.
5. Status und Build-Anweisungen zum Schluss aktualisieren. Keine Testresultate erfinden.

## Definition of done

Core-Build und CTest erfolgreich; CLI rendert reproduzierbare Impulsantworten; Testmatrix nach TEST_PLAN.md; alle zugänglichen Plugin-Builds/Hostprüfungen dokumentiert; README mit klaren Plattformhinweisen, Architektur, Parametern und bekannten Einschränkungen. Quellcode muss vollständig sein, auch wenn externe Build-Abhängigkeiten fehlen.
