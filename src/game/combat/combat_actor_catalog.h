// Uebersetzt aus scripts/combat/combat_actor_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt Kampfakteur-Grafikmetadaten aus assets/combat/actors/combat_actors.json
// (siehe tools/extract_combat_actors.py, docs/combat_screen_analysis.md
// Abschnitt 8/9/17). Keine Atlaspositionen werden hart kodiert -- alles kommt
// aus der JSON-Datei. Fuer nicht sicher identifizierte Grafiken (aktuell nur
// "Seeschlange", siehe combat_actors.json project_encounter_mapping) wird
// niemals eine andere echte Gegnergrafik untergeschoben, sondern der als
// solcher gekennzeichnete technische Debug-Platzhalter geliefert.
//
// Bewusst kein static-var-Caching (siehe combat_tileset_builder.gd fuer den
// gleichen Grund).
class CombatActorCatalog : public RefCounted {
    DDD_CLASS(CombatActorCatalog, RefCounted)
public:
    static constexpr Int SOURCE_ID = 0;
    inline static const String DATA_FILE_PATH = "res://assets/combat/actors/combat_actors.json"_s;
    inline static const String ATLAS_PATH = "res://assets/combat/actors/combat_actors_16x16.png"_s;
    inline static const String PLACEHOLDER_ACTOR_ID = "unresolved_placeholder"_s;
    inline static const String PLAYER_FOOT_ACTOR_ID = "player_foot"_s;
    inline static const String PLAYER_DOWN_ACTOR_ID = "player_down"_s;

    // Eingelesene Datendateien: Pfad -> {"modified": int, "data": Dictionary}.
    // Abweichung Nr. 351: jede Einzelabfrage las die Datei neu (rund 1 ms), und
    // ein Kampffeld fragt 121 Felder ab -- 112 ms je Neuzeichnen, zweimal je
    // Zug, stand das Bild. Eine geaenderte Datei wird am Zeitstempel erkannt.
    // Das Ergebnis ist geteilt: nur lesen.
    static Dictionary& _data_cache();

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_actor_by_id(String actor_id, String data_file_path = DATA_FILE_PATH);
    static Dictionary get_actor_by_graphic_id(Int graphic_id, String data_file_path = DATA_FILE_PATH);
    static Dictionary get_actor_for_project_encounter(String project_name, String data_file_path = DATA_FILE_PATH);
    static Dictionary get_player_actor(bool is_down = false, String data_file_path = DATA_FILE_PATH);
    static Dictionary get_project_encounter_mapping(String project_name, String data_file_path = DATA_FILE_PATH);
    static Int get_atlas_x_for_actor_id(String actor_id, String data_file_path = DATA_FILE_PATH);
    static Ref<TileSet> build_tileset(Int tile_size = 16, String atlas_path = ATLAS_PATH, String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
