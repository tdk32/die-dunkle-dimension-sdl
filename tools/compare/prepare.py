"""Legt unter build/godot-ref eine Kopie des Godot-Projekts an, deren Ablauf wiederholbar ist.

Aufruf: python tools/compare/prepare.py <Godot-Projekt>
Zufallsquellen beginnen der Reihe nach mit 1, 2, 3 ..., und die Uhr zaehlt Bilder statt Millisekunden --
genau wie `--replay` in der C++-Fassung. Das Godot-Projekt selbst bleibt unberuehrt.
"""
import glob
import os
import re
import shutil
import sys

HELPER = """class_name DddRepeatable
extends RefCounted

static var frame := 0
static var last_seed := 0


static func make() -> RandomNumberGenerator:
\tvar random := RandomNumberGenerator.new()
\tagain(random)
\treturn random


static func again(random: RandomNumberGenerator) -> void:
\tlast_seed += 1
\trandom.seed = last_seed


static func msec() -> int:
\treturn usec() / 1000


static func usec() -> int:
\treturn frame * 1000000 / 60
"""

source, here = sys.argv[1], os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
target = os.path.join(here, "build", "godot-ref")
os.makedirs(target, exist_ok=True)
for name in ("assets", "data", "scenes", "scripts", "tools", "tests"):
    shutil.copytree(os.path.join(source, name), os.path.join(target, name), dirs_exist_ok=True)
for path in glob.glob(target + "/scripts/**/*.gd", recursive=True):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    text = text.replace("RandomNumberGenerator.new()", "DddRepeatable.make()")
    text = re.sub(r"([\w.]+)\.randomize\(\)", r"DddRepeatable.again(\1)", text)
    text = text.replace("Time.get_ticks_msec", "DddRepeatable.msec").replace("Time.get_ticks_usec", "DddRepeatable.usec")
    text = text.replace("Time.get_datetime_string_from_system(true, true)", '"2000-01-01 00:00:00"')
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
with open(target + "/scripts/core/ddd_repeatable.gd", "w", encoding="utf-8", newline="\n") as f:
    f.write(HELPER)
with open(source + "/project.godot", encoding="utf-8") as f:
    text = f.read()
# Eigener Name = eigener Spielstandordner
text = text.replace('config/name="Die Dunkle Dimension"', 'config/name="DDD Vergleichskopie"')
text = re.sub(r"(?m)^(_mcp_game_helper|enabled=PackedStringArray).*\n", "", text)
# Ton in der Rate der Aufnahmen mitschreiben (sound.sh): so entfaellt ein Umrechnen
text = text.replace("[editor]\n", "[editor]\n\nmovie_writer/mix_rate=44100", 1)
with open(target + "/project.godot", "w", encoding="utf-8", newline="\n") as f:
    f.write(text)
shutil.copy(source + "/icon.png", target)
print("Kopie steht; jetzt importieren: godot --headless --path build/godot-ref --import")
