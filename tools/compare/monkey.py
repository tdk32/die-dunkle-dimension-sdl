"""Erzeugt Skripte mit zufaelligen Tasten fuer compare.sh: python tools/compare/monkey.py <Name> <Zufallszahl> <Tastenzahl> <Vorrat> <Anfang ...>
Vorrat: menue | erschaffung | kampf | pause | alles. Anfang: ein Befehl je Argument, z. B. "scene res://scenes/boot/start_menu.tscn"."""
import random
import sys
from pathlib import Path

ARROWS = ["Up", "Down", "Left", "Right"]
KEYS = {
    "menue": ARROWS + ["Enter", "Space", "Escape"] + list("JNLSAE0123456789"),
    "erschaffung": ARROWS * 2 + ["Enter"] * 5 + ["Space", "Backspace", "Escape"] + list("JNMWABCDEXYZ123456789"),
    "pause": ARROWS * 2 + ["Minus"] * 4 + ["Space", "Enter", "I", "A", "K"],
    "kampf": ARROWS * 4 + ["A"] * 6 + ["W", "Space", "Enter", "J", "N", "F", "Z", "1", "2", "Escape"],
    "alles": ARROWS * 4 + ["Enter", "Space", "Escape"] + list("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"),
}
name, seed, count, stock, *start = sys.argv[1:]
dice = random.Random(int(seed))
lines = ["wait 10", "newgame", *start, "wait 30"]
for i in range(1, int(count) + 1):
    key = dice.choice(KEYS[stock])
    lines += [f"key {key}", f"wait {dice.choice([3, 8, 12, 30, 60])}"]
    if i % 6 == 0:
        lines.append(f"shot {i:04}_{key}")
lines += ["wait 90", "shot ende", "save 1"]
Path(__file__).with_name(name + ".txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
