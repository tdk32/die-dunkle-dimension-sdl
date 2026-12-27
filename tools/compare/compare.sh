#!/usr/bin/env bash
# compare.sh <Skript ohne .txt> ... -- spielt Tastenfolgen in beiden Fassungen und vergleicht die Bilder Punkt fuer Punkt.
# Erwartet unter build/godot-ref eine importierte Kopie des Godot-Projekts.
here=$(cd "$(dirname "$0")/../.." && (pwd -W 2>/dev/null || pwd))
export DDD_RES="$here/build/godot-ref"
for name in "$@"; do
    rm -rf "$here/build/shots/$name"
    mkdir -p "$here/build/shots/$name/cpp" "$here/build/shots/$name/godot" "$here/build/shots/$name/appdata"
    (cd "$DDD_RES" && unset DDD_RES && DDD_USER_DIR="$here/build/shots/$name/user" timeout "${LIMIT:-240}" "$here/build/win/die-dunkle-dimension.exe" \
        "--replay=$here/tools/compare/$name.txt" "--out=$here/build/shots/$name/cpp" > "$here/build/shots/$name/cpp.log" 2>&1) &
    (cd "$DDD_RES" && APPDATA="$here/build/shots/$name/appdata" timeout "${LIMIT:-240}" godot --path . --audio-driver Dummy --fixed-fps 60 --disable-vsync --script "$here/tools/compare/replay.gd" -- \
        "--replay=$here/tools/compare/$name.txt" "--out=$here/build/shots/$name/godot" > "$here/build/shots/$name/godot.log" 2>&1) &
    # Hoechstens vier Vergleiche zugleich
    while (($(jobs -r | wc -l) >= 8)); do sleep 0.2; done
done
wait
for name in "$@"; do
    python "$here/tools/compare/diff.py" "$here/build/shots/$name"
    grep -hE "SKRIPTFEHLER|SCRIPT ERROR|^ERROR" "$here/build/shots/$name/"*.log | sort | uniq -c | head -5
done
