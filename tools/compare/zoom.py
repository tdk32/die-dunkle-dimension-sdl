"""Verdichtet ein Tastenskript: ab Zeile <von> bis <bis> alle <schritt> Bilder ein Foto. zoom.py name von bis schritt"""
import os
import sys

here = os.path.dirname(os.path.abspath(__file__))
name, first, last, step = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
out, n = [], 0
for i, line in enumerate(open(f"{here}/{name}.txt", encoding="utf-8").read().splitlines(), 1):
    if i > last:
        break
    if line.startswith("shot"):
        continue
    if i < first or not line.startswith("wait"):
        out.append(line)
        if i >= first:
            n += 1; out.append(f"shot {n:04d}_z{i}")
        continue
    rest = int(line.split()[1])
    while rest > 0:
        w = min(step, rest); rest -= w; n += 1
        out += [f"wait {w}", f"shot {n:04d}_z{i}"]
open(f"{here}/zoom.txt", "w", newline="\n", encoding="utf-8").write("\n".join(out) + "\n")
