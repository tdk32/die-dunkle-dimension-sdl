# Die Dunkle Dimension (C++/SDL)

*[English version](README.md)*

Nachbau des deutschen Commodore-64-Rollenspiels **Die Dunkle Dimension** (German Design Group, 1989/90) in C++20 mit [SDL 3](https://libsdl.org).
Das ganze Spiel ist eine einzige Datei ohne Installation. Es ist aus der [Godot-Fassung](https://github.com/tdk32/die-dunkle-dimension) entstanden und verhält sich wie sie.

![Titelbild](docs/screenshots/title.png)

| | |
|---|---|
| ![Am See beginnt das Abenteuer](docs/screenshots/world.png)<br>Am See beginnt das Abenteuer | ![Vor dem Schloss](docs/screenshots/castle.png)<br>Vor dem Schloss |
| ![Moorleichen greifen an](docs/screenshots/fight.png)<br>Moorleichen greifen an | ![In den Gewölben](docs/screenshots/dungeon.png)<br>In den Gewölben |
| ![Das Startmenü](docs/screenshots/menu.png)<br>Das Startmenü | ![Das Intro](docs/screenshots/intro.png)<br>Das Intro |

## Spielen

1. Von der [neuesten Fassung](../../releases/latest) das ZIP für dein System herunterladen und entpacken.
2. Das Programm starten. Es ist nicht signiert: Warnt Windows, dann *Weitere Informationen* und *Trotzdem ausführen*; unter macOS
   erlaubst du es in den Systemeinstellungen unter *Datenschutz & Sicherheit*.
3. Eine Taste überspringt die Bilder des Intros, `N` beginnt ein neues Spiel.

Von Hand gespielt ist bisher nur die Windows-Fassung. Die Pakete für Linux und macOS entstehen automatisch und durchlaufen dieselben Tests.
Rückmeldungen dazu sind unter *Issues* willkommen.

Spielstände liegen hier. Beim ersten Start unter Windows übernimmt das Spiel vorhandene Stände der Godot-Fassung als Kopie; das Format ist
dasselbe.

| System | Ordner |
|---|---|
| Windows | `%APPDATA%\Die Dunkle Dimension\savegames` |
| Linux | `~/.local/share/Die Dunkle Dimension/savegames` |
| macOS | `~/Library/Application Support/Die Dunkle Dimension/savegames` |

### Tasten

| Taste | Wirkung |
|---|---|
| Pfeiltasten | Gehen, Richtung angeben; im Gewölbe vorwärts, umdrehen, links und rechts drehen |
| `K` | In Städten und Gebäuden: jemanden ansprechen (dann die Richtung). Im Gewölbe: klettern. Auf einem Schiff: Katapult |
| `B` | Draußen: Orte betreten, auf- und absteigen. In Gebäuden und Gewölben: Gegenstand benutzen |
| `S` | Suchen |
| `I` | Inventur |
| `W`, `R` | Waffe wählen, Rüstung anlegen |
| `Z` | Zauberspruch, dann der Buchstabe des Spruchs |
| `A` | Im Kampf: angreifen (dann die Richtung) |
| `E` | Im Gewölbe: Fackel oder Lampe entzünden |
| `H`, `L`, `P` | Galopp, Fliegen und Landen, Position bestimmen |
| Leertaste | Warten |
| `Q` | Draußen: speichern |
| `ß` | Pause |
| F11 oder Alt+Eingabe | Vollbild |

Im Gespräch gibst du die ersten vier Buchstaben eines Stichworts ein, Umlaute mit `E` (`KOEN` für König). `NAME`, `BERU` und `GESU` kennt
jeder, `WIED` oder die Eingabetaste beendet das Gespräch. Aus dem Kampf fliehst du, indem du über den Rand des Feldes läufst.

## Bauen

Nötig sind CMake ab 3.25 und ein C++20-Compiler. SDL 3 nimmt CMake aus dem System oder lädt es herunter und bindet es fest ein.

    cmake -S . -B build/game -DCMAKE_BUILD_TYPE=Release
    cmake --build build/game --config Release --parallel 4
    ctest --test-dir build/game -C Release -j 8
    cpack --config build/game/CPackConfig.cmake -C Release

Welche Pakete Linux dafür braucht, steht in [.github/workflows/build.yml](.github/workflows/build.yml).

## Aufbau

| Ordner | Inhalt |
|---|---|
| `src/game` | das Spiel, nach Themen geordnet |
| `src/engine` | Laufzeitschicht: Werte, Knoten, Szenen, Zeichnen, Ton, Dateien |
| `src/platform` | Fenster, Tastatur, Hauptschleife (die einzige Stelle, die SDL-Fenster kennt) |
| `res` | Spieldaten: `data` (Karten, Gegner, Dialoge, Preise als JSON), `assets` (Grafik, Musik), `scenes`. Der Bau packt sie in das Programm |
| `tests` | die automatischen Tests |
| `tools` | Umwandlung aus GDScript, Vergleich mit der Godot-Fassung, Testlauf |

Wie es zusammenspielt und wie man weiterarbeitet, steht in [docs/aufbau.md](docs/aufbau.md).

Fehler und Vorschläge sind unter *Issues* willkommen, Änderungen als Pull Request. Entstanden ist der Nachbau mit
[Claude Code](https://claude.com/claude-code).

## Lizenz

Der Code steht unter der [MIT-Lizenz](LICENSE). **Sie gilt nicht für die Inhalte des Originalspiels** (Grafiken, Karten, Texte, Musik,
Klänge, Name). Diese gehören ihren Inhabern und sind hier mit Erlaubnis enthalten. Einzelheiten: [THIRD-PARTY.md](THIRD-PARTY.md).
