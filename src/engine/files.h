// Woher die Spieldaten (`res://`) kommen: aus dem Programm selbst oder aus einem Ordner.
//
// Reihenfolge: Ordner aus der Umgebungsvariablen DDD_RES, sonst die an das Programm angehaengten Daten (siehe tools/pack.cpp), sonst ein
// Ordner neben dem Programm oder ueber dem aktuellen Verzeichnis. Pruefungen haengen weitere Ordner an.
#pragma once

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/string.h"

namespace ddd::files {

// Eintrag eines Verzeichnisses: Name und ob es selbst eines ist.
using Entries = std::vector<std::pair<String, bool>>;

std::filesystem::path to_path(const String& text);
String from_path(const std::filesystem::path& path);

std::optional<std::string> read(const String& path);
bool is_file(const String& path);
bool is_directory(const String& path);
Entries list(const String& path);

// Ordner, der zusaetzlich durchsucht wird.
void add_root(const String& directory);
// Echter Pfad eines `res://`-Pfads; bei angehaengten Daten der, an dem er in einem Ordner laege.
String resource_path(const String& path);
// `res://`-Pfade, die gelesen werden sollten, aber nirgends lagen.
std::set<std::string>& missing();
// Ordner der Spieldaten, deren Inhalt aufgelistet wurde (nur fuer den Testlauf)
std::set<std::string>& listed();

} // namespace ddd::files
