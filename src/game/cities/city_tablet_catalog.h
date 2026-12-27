// Uebersetzt aus scripts/cities/city_tablet_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt data/cities/tablets.json -- die Fundstellen der Tontafeln und ihre
// vorgerenderten Bilder. Reine Ladeklasse ohne Zustand (Projektmuster,
// siehe HerbalistCatalog/OldSailorCatalog).
//
// Die Tafeln tragen je einen Buchstaben des Namens des Boesen; erst alle
// sieben zusammen ergeben das Wort, das die Schaedelfeste abfragt. Das
// Original fuehrt darueber **keinen** Zaehler und kein Inventarobjekt
// (Z. 3204 endet mit GOTO100) -- der Spieler notiert die Buchstaben selbst.
// Deshalb hat dieser Katalog auch keine "gefunden"-Verwaltung.
//
// Mubrak fehlt: dort findet SUCHEN nie etwas, die zweite Tafel haengt an
// der Peep-Show-Luke. Siehe docs/tablet_quest_analysis.md Abschnitt 5.
class CityTabletCatalog : public RefCounted {
    DDD_CLASS(CityTabletCatalog, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/cities/tablets.json"_s;

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static TypedArray<Dictionary> build(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_for_city(String city_id, String data_file_path = DATA_FILE_PATH);
    static Dictionary find_at(String city_id, Vector2i position, String data_file_path = DATA_FILE_PATH);
    static String solution_word(String data_file_path = DATA_FILE_PATH);
    static Ref<Texture2D> texture_for(Dictionary entry);
};

}  // namespace ddd
