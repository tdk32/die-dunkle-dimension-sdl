// Spielt eine Tastenfolge ohne Fenster ab und legt Bildschirmfotos ab -- fuer Vergleiche mit der Godot-Fassung.
#pragma once

#include <string>

namespace ddd {

int run_replay(const std::string& script, const std::string& output);

} // namespace ddd
