#!/usr/bin/env bash
# Erzeugt src/game und tests neu aus dem Godot-Projekt und formatiert sie.
set -e
cd "$(dirname "$0")/.."
python tools/gd2cpp/gd2cpp.py "${1:?Ordner des Godot-Projekts angeben}" build/api/extension_api.json . "${2:-40}"
format=$(ls -d "/c/Program Files/Microsoft Visual Studio/"*/*/VC/Tools/Llvm/x64/bin/clang-format.exe | head -1)
find src/game tests -name '*.h' -o -name '*.cpp' | xargs -P 8 -n 60 "$format" --style=file -i
