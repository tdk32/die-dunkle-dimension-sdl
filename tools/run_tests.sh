#!/usr/bin/env bash
# run_tests.sh [Filter] -- alle Pruefungen in acht Teilen nebeneinander, jeder mit eigenem Spielstandordner.
# DDD_GODOT=<Godot-Projekt>: auch die Pruefungen, die dessen Quelltext lesen.
cd "$(dirname "$0")/.."
out=$PWD/build/test
exe=$(realpath "${EXE:-build/win/ddd_tests.exe}")
mkdir -p "$out"
: > "$out/rc.txt"
# Einige Pruefungen starten Werkzeuge des Godot-Projekts und erwarten es als aktuellen Ordner
[ -n "$DDD_GODOT" ] && { export DDD_RES="${DDD_RES:-$PWD/res}"; cd "$DDD_GODOT"; }
for i in 0 1 2 3 4 5 6 7; do
    DDD_USER_DIR="$out/user$i" timeout "${LIMIT:-300}" "$exe" $1 --part=$i/8 > "$out/$i.txt" 2> "$out/err$i.txt" || echo "Teil $i: Rueckgabe $?" >> "$out/rc.txt" &
done
wait
grep -h '^SUITEN' "$out"/?.txt | sed 's/[A-Z]*=//g' | awk '{s+=$1;t+=$2;f+=$3;k+=$4;n++} END {print n " Teile fertig: SUITEN=" s " TESTS=" t " FEHLER=" f " UEBERSPRUNGEN=" k}'
grep -v ' 1$' "$out/rc.txt"
grep -h '^  FEHLER' "$out"/?.txt > "$out/failures.txt"
cut -c1-240 "$out/failures.txt" | head -20
[ ! -s "$out/failures.txt" ]
