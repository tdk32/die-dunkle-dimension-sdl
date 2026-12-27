// Uebersetzt aus scripts/magic_orders/magic_order_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer einen Magierorden-Sonderbereich (Tempel des
// Weissen Zirkels / Turm des Schwarzen Zirkels). Siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 0/2/13:
// Original-Displaynamen sind "Tempel des Weissen Zirkels"/"Turm des
// Schwarzen Zirkels" -- die kurzen technischen IDs ("white_circle"/
// "black_tower") sind ausschliesslich stabile Bezeichner, keine
// Anzeige-Ersatzbezeichnung.
class MagicOrderData : public RefCounted {
    DDD_CLASS(MagicOrderData, RefCounted)
public:
    // Stabile technische ID (Dateiname, Szenenname, npc_id-Praefix).
    String id;
    // Original-Displayname, siehe Klassendoku -- niemals durch die
    // Kurzbezeichnung ersetzen.
    String display_name;
    Int area_id = -1;
    String map_data_path;
    String scene_path;
    // "weisse_magie" | "schwarze_magie" (docs/magic_orders_and_spell_learning_analysis.md
    // Abschnitt 3/7).
    String order;
    // Original-Weltkarten-Zugang (Analyse Abschnitt 2): genau eine Kachel,
    // keine Koordinaten-Disambiguierung noetig.
    String access_type = "world_map_tile"_s;
    Int world_tile_id = -1;
    Vector2i world_position = Vector2i(-1, -1);
    // Original-Eintrittsposition innerhalb der Karte (Analyse Abschnitt 2:
    // X=17,Y=36, identisch zum Stadt-/Schlossmuster).
    Vector2i entry_local_position = Vector2i::ZERO;
    // Rueckkehrziel beim Verlassen: immer die Aussenwelt (Original-Ortsmuster,
    // Analyse Abschnitt 9) -- kein Sub-Bereich, keine Stadtverzahnung.
    Int return_area_id = 0;
    TypedArray<String> spell_teacher_ids;
    TypedArray<String> spell_master_ids;
    String source_reference;
    String confidence = "unresolved"_s;

    static Ref<MagicOrderData> from_dict(Dictionary entry);
};

}  // namespace ddd
