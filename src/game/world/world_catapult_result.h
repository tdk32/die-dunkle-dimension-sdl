// Uebersetzt aus scripts/world/world_catapult_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Katapultschusses (DDD-Quellcode.bas Z. 440-456, siehe
// docs/ship_system_analysis.md Abschnitt 4). Reine Ergebnisstruktur --
// die Animation der Flugbahn baut der Aufrufer aus `path`.
class WorldCatapultResult : public RefCounted {
    DDD_CLASS(WorldCatapultResult, RefCounted)
public:
    // Ausgang des Schusses.
    struct Outcome {
        // Getroffen: der Gegner ist vertrieben, `slot_index` war sein Platz.
        static constexpr Int HIT = 0;
        // Z. 451 "DANEBEN!": Reichweite erschoepft oder das Geschoss haengt
        // an Wald(5)/Gebirge(9) bzw. am Kartenrand. (Etikett korrigiert
        // 2026-08-15: hier stand "Buschland" -- Kachel 5 ist der Wald,
        // siehe WorldCatapultService.BLOCKING_TILE_IDS und Nr. 60.)
        static constexpr Int MISS = 1;
        // Z. 440: ohne Schiff gibt es kein Katapult.
        static constexpr Int NOT_ON_A_SHIP = 2;
    };

    Int outcome = Outcome::MISS;
    // Die ueberflogenen Weltfelder in Flugreihenfolge, das Trefferfeld
    // eingeschlossen. Leer, wenn gar nicht geschossen wurde.
    TypedArray<Vector2i> path;
    // Platz in der 10er-Verfolgertabelle, der geleert wurde; -1 ohne Treffer.
    Int slot_index = -1;
    // Name des vertriebenen Gegners (Z. 456 `M$(J-32)`), leer ohne Treffer.
    String enemy_name;
    // Der gewuerfelte Trefferwert `FNR(20)` und die Geschicklichkeit, gegen
    // die er lief -- nur zur Nachvollziehbarkeit in Tests und Debugausgabe.
    Int roll = 0;
    Int dexterity = 0;
    // Klaenge des Schusses (Stufe A4, siehe
    // docs/sound_effect_event_mapping_implementation.md).
    //
    // ZWEI Felder und keine Liste, weil die beiden zu verschiedenen Momenten
    // desselben Schusses gehoeren: Z. 449 `GOSUB590` steht VOR der Flugschleife,
    // Z. 453 `GOSUB592` darin. Der Port animiert die Flugbahn dazwischen -- eine
    // Liste haette beide im selben Moment abgespielt.
    //
    // `launch` ist auch bei einem Fehlschuss gesetzt (Z. 449 laeuft immer),
    // `impact` nur beim Treffer. Ohne Schiff bleiben beide leer: Z. 440
    // `IFPEEK(49157)<>4GOTO33` springt vor Z. 441 weg.
    String launch_sound_event_id;
    String impact_sound_event_id;

    bool is_hit();
    TypedArray<String> messages();
};

}  // namespace ddd
