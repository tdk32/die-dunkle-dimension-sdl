# Die Dunkle Dimension (C++/SDL)

*[Deutsche Fassung](README.de.md)*

A remake of the German Commodore 64 role-playing game **Die Dunkle Dimension** ("The Dark Dimension", German Design Group, 1989/90) in C++20
with [SDL 3](https://libsdl.org). The whole game is a single file, nothing to install. It was made from the [Godot version](https://github.com/tdk32/die-dunkle-dimension)
and behaves like it. **The game itself is in German.**

![Title picture](docs/screenshots/title.png)

| | |
|---|---|
| ![The adventure begins at the lake](docs/screenshots/world.png)<br>The adventure begins at the lake | ![In front of the castle](docs/screenshots/castle.png)<br>In front of the castle |
| ![Bog bodies attack](docs/screenshots/fight.png)<br>Bog bodies attack | ![In the dungeon](docs/screenshots/dungeon.png)<br>In the dungeon |
| ![The start menu](docs/screenshots/menu.png)<br>The start menu | ![The intro](docs/screenshots/intro.png)<br>The intro |

## Play

1. Download the ZIP for your system from the [latest release](../../releases/latest) and unpack it.
2. Start the program. It is not signed: if Windows warns, choose *More info*, then *Run anyway*; on macOS allow it in the system settings
   under *Privacy & Security*.
3. Any key skips the intro pictures, `N` starts a new game.

Only the Windows version has been played by hand so far. The packages for Linux and macOS are built automatically and pass the same tests.
Reports are welcome as issues.

Saved games are stored here. On the first start under Windows the game copies existing saved games of the Godot version; the format is the same.

| System | Folder |
|---|---|
| Windows | `%APPDATA%\Die Dunkle Dimension\savegames` |
| Linux | `~/.local/share/Die Dunkle Dimension/savegames` |
| macOS | `~/Library/Application Support/Die Dunkle Dimension/savegames` |

### Keys

| Key | Action |
|---|---|
| Arrow keys | Walk, give a direction; in dungeons forward, turn around, turn left and right |
| `K` | In towns and buildings: talk to someone (then the direction). In dungeons: climb. On a ship: catapult |
| `B` | Outside: enter places, mount and dismount. In buildings and dungeons: use an item |
| `S` | Search |
| `I` | Inventory |
| `W`, `R` | Choose a weapon, put on armor |
| `Z` | Cast a spell, then the letter of the spell |
| `A` | In a fight: attack (then the direction) |
| `E` | In dungeons: light a torch or lamp |
| `H`, `L`, `P` | Gallop, fly and land, find your position |
| Space | Wait |
| `Q` | Outside: save |
| Key right of `0` | Pause (`ß` on a German keyboard, `-` on a US keyboard) |
| F11 or Alt+Enter | Full screen |

In a conversation you type the first four letters of a keyword, with `E` for umlauts (`KOEN` for König). Everybody knows `NAME`, `BERU`
(profession) and `GESU` (health); `WIED` or Enter ends the conversation. Questions are answered with `J` (yes) or `N` (no). You flee from a
fight by walking off the edge of the field.

## Build

You need CMake 3.25 or newer and a C++20 compiler. CMake uses SDL 3 from your system or downloads it and links it statically.

    cmake -S . -B build/game -DCMAKE_BUILD_TYPE=Release
    cmake --build build/game --config Release --parallel 4
    ctest --test-dir build/game -C Release -j 8
    cpack --config build/game/CPackConfig.cmake -C Release

The packages Linux needs for this are listed in [.github/workflows/build.yml](.github/workflows/build.yml).

## Layout

| Folder | Content |
|---|---|
| `src/game` | the game, sorted by topic |
| `src/engine` | runtime layer: values, nodes, scenes, drawing, sound, files |
| `src/platform` | window, keyboard, main loop |
| `res` | game data: `data` (maps, enemies, dialogues, prices as JSON), `assets` (graphics, music), `scenes`. The build packs it into the program |
| `tests` | the automatic tests |
| `tools` | conversion from GDScript, comparison with the Godot version, test run |

How it fits together and how to carry on is described in [docs/aufbau.md](docs/aufbau.md) (German; comments in the code are German, too).

Bug reports and ideas are welcome as issues, changes as pull requests. English is fine. This remake was written with
[Claude Code](https://claude.com/claude-code).

## License

The code is under the [MIT license](LICENSE). **It does not cover the content of the original game** (graphics, maps, texts, music, sounds,
name), which belongs to its owners and is included here with permission. Details: [THIRD-PARTY.md](THIRD-PARTY.md).
