"""Uebersetzt das Godot-Projekt nach C++20.

Aufruf: gd2cpp.py <godot-projekt> <extension_api.json> <ziel>
Schreibt `<ziel>/src/game/**` und `<ziel>/tests/**`.
"""
import sys

from api import Api
from model import Program
from writer import Writer

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    prog = Program(sys.argv[1], Api(sys.argv[2])); prog.load()
    Writer(prog, sys.argv[3].replace("\\", "/")).run()
    print(f"{len(prog.units)} Dateien, {len(prog.problems)} Probleme")
    for x in prog.problems[:int(sys.argv[4]) if len(sys.argv) > 4 else 40]:
        print(" ", x)
    with open(sys.argv[3] + "/build/usage.txt", "w", encoding="utf-8") as f:
        for (c, n), k in sorted(prog.engine_use.items(), key=str):
            f.write(f"{c}.{n} {k}\n")
        for n, k in prog.report.most_common():
            f.write(f"dynamisch: {n} {k}\n")
