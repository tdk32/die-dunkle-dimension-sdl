#!/usr/bin/env bash
# sound.sh <Skript ohne .txt> ... -- wie compare.sh, vergleicht aber den Ton. Godot schreibt ihn mit seinem Filmschreiber mit.
here=$(cd "$(dirname "$0")/../.." && (pwd -W 2>/dev/null || pwd))
export DDD_RES="$here/build/godot-ref"
for name in "$@"; do
    out="$here/build/sound/$name"
    mkdir -p "$out"
    (cd "$DDD_RES" && unset DDD_RES && DDD_USER_DIR="$out/user" "$here/build/win/die-dunkle-dimension.exe" \
        "--replay=$here/tools/compare/$name.txt" "--out=$out" > "$out/cpp.log" 2>&1) &
    (cd "$DDD_RES" && timeout 100 godot --path . --fixed-fps 60 --write-movie "$out/film.avi" --script "$here/tools/compare/replay.gd" -- \
        "--replay=$here/tools/compare/$name.txt" "--out=$out" > "$out/godot.log" 2>&1) &
    while (($(jobs -r | wc -l) >= 8)); do sleep 0.2; done
done
wait
