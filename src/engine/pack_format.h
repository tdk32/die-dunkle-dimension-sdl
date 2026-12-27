// Aufbau der angehaengten Spieldaten: Inhalte, Verzeichnis (je Zeile `Lage Groesse Pfad`), Abschluss.
#pragma once

#include <cstdint>

namespace ddd {

inline constexpr char PACK_MAGIC[8] = {'D', 'D', 'D', 'P', 'A', 'C', 'K', '1'};

struct PackTrailer {
    std::uint64_t index_at = 0;  // ab Beginn der Daten
    std::uint64_t count = 0;
    std::uint64_t size = 0;  // Inhalte und Verzeichnis
    char magic[8] = {};
};

} // namespace ddd
