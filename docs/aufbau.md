# Aufbau und Weiterarbeit

Für alle, die am Quelltext arbeiten.

## Herkunft

Das Spiel (`src/game`) und die Tests (`tests/test_*.cpp`) wurden mit `tools/gd2cpp` aus dem GDScript der Godot-Fassung übersetzt, Zeile für
Zeile und samt Kommentaren. Von Hand geschrieben sind `src/engine`, `src/platform`, `src/main.cpp`, `tests/main.cpp`, `tests/suite.h` und
`tests/engine`.

`tools/generate.sh <Godot-Projekt>` wiederholt die Übersetzung und **überschreibt dabei `src/game` und `tests/test_*.cpp`**. Das ist nur
sinnvoll, solange an der Godot-Fassung weitergearbeitet wird und hier nichts von Hand geändert ist. Das Skript braucht die Datei
`build/api/extension_api.json`, die Godot mit `godot --headless --dump-extension-api` erzeugt.

GDScript wertet Argumente und Operanden immer von links nach rechts aus, C++ legt die Reihenfolge nicht fest. Verändern zwei Teile eines
Ausdrucks etwas (zwei Zufallszahlen in `Vector2i(…, …)`), zerlegt ihn die Übersetzung deshalb in einzelne Zeilen (`order.py`). Das gilt
genauso für neuen Code: höchstens eine Zufallszahl je Ausdruck.

## Laufzeitschicht

`src/engine` bildet die Teile von Godot nach, die das Spiel benutzt, mit denselben Namen: `Node`, `Control`, `Tween`, `Dictionary`,
`FileAccess` und so weiter. Wer die Godot-Fassung kennt, findet sich im C++-Text zurecht.

| Datei | Inhalt |
|---|---|
| `string`, `variant`, `math`, `core` | Text, Werte, Felder, Rechenregeln wie in GDScript (Ganzzahlen und Kommazahlen mit 64 Bit) |
| `object`, `classes` | Klassenverzeichnis, Signale, Aufrufe über den Namen, `await` als Koroutine |
| `scene` | Knotenbaum, Zeitgeber, Übergänge, Szenenwechsel, Reihenfolge innerhalb eines Bildes |
| `resources` | Szenendateien (`.tscn`), Bilder, Klänge |
| `render` | Zeichnen in ein Bild von 320 × 200 Punkten, ohne Grafikkarte |
| `audio` | Mischen der Stimmen |
| `files` | Spieldaten aus dem Programm oder einem Ordner |

Ein Fehler im Spieltext (`null`, falscher Index, fehlender Schlüssel) wirft `ScriptError`. Er wird gemeldet, bricht die eine Funktion ab, und
das Spiel läuft weiter.

## Spieldaten

`res` hängt nach dem Bau am Programm (`tools/pack.cpp`), unter macOS liegt es im Programmpaket. Für Änderungen ohne neuen Bau zeigt die
Umgebungsvariable `DDD_RES` auf den Ordner `res`. Unter Linux darf das fertige Programm nicht mit `strip` verkleinert werden, das entfernt die
Daten.

| Umgebungsvariable | Wirkung |
|---|---|
| `DDD_RES` | Spieldaten aus diesem Ordner |
| `DDD_USER_DIR` | Ordner für Spielstände |
| `DDD_GODOT` | Godot-Projekt, dessen Quelltext manche Tests lesen |
| `DDD_REFERENCE` | Ordner mit den Originaldateien, die vier Tests brauchen |
| `DDD_TRACE`, `DDD_PROFILE`, `DDD_COUNT` | Testlauf: Aufrufwege bei Fehlern, Zeitmessung (beide nur Windows), Zahl der Prüfschritte |

## Tests

    ctest --test-dir build/win -j 8
    bash tools/run_tests.sh [Teil des Dateinamens]

94 der übersetzten Tests lesen Quelltext, Berichte oder Werkzeuge des Godot-Projekts. Sie sagen nichts über diese Fassung und werden
übersprungen, solange `DDD_GODOT` nicht gesetzt ist.

## Vergleich mit der Godot-Fassung

Beide Fassungen spielen dieselben Tasten mit denselben Zufallszahlen und derselben Uhr; danach werden Bilder und Spielstände verglichen.
Nötig sind Godot im Suchpfad und Python mit Pillow und numpy.

    python tools/compare/prepare.py <Godot-Projekt>
    godot --headless --path build/godot-ref --import
    bash tools/compare/compare.sh start affe_burg affe_held1
    bash tools/compare/sound.sh start && python tools/compare/sound_diff.py build/sound/start

Alle Skripte zusammen: `bash tools/compare/compare.sh $(cd tools/compare && ls *.txt | sed 's/\.txt//')`.

| Werkzeug | Zweck |
|---|---|
| `special.py` | seltene Stellen (`ziel_*`): alle Gegner, Verliese, Drachenhort, Schädelfeste, Händler, Schiffe, Fliegen, Speichern und Laden |
| `talk.py` | Gespräche mit jedem Bewohner (`wort_*`) |
| `monkey.py` | zufällige Tasten (`affe_*`) |
| `zoom.py` | verdichtet eine Stelle auf jedes einzelne Bild |
| `window_run.py` | startet das echte Fenster unter Windows |

Befehle der Skripte neben `key`, `wait`, `shot` und `scene`: `place` stellt die Figur auf ein Feld eines Ortes, `set` und `call` ändern den
Spielzustand, `fight` beginnt einen Kampf, `save` schreibt einen Spielstand.

## Bekannte Unterschiede

- Wechselt ein Zeitgeber die Szene, zeigt Godot für ein Bild den grauen Hintergrund, diese Fassung Schwarz.
- Das pulsierende Logo im Vorspann kann im Bildvergleich um ein Bild versetzt sein, weil Godot die Bilddauer rundet.
- Der Klang beim Übungskampf ist ausgewürfelt lang. Die Pause danach kann im Bildvergleich deshalb abweichen.
- Schritt- und Trefferklänge werden wie auf dem C64 jedes Mal neu gewürfelt. Vergleichen lassen sie sich nur mit festem Zufall.
