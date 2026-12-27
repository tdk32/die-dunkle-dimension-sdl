// Uebersetzt aus scripts/combat/combat_completion_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatLootResult;
class ExperienceResult;

// Ergebnis eines regulaeren Kampfabschlusses (siehe
// CombatCompletionService.complete(), docs/combat_completion_analysis.md).
// Reine Datenklasse.
class CombatCompletionResult : public RefCounted {
    DDD_CLASS(CombatCompletionResult, RefCounted)
public:
    struct Outcome {
        static constexpr Int NONE = 0;
        static constexpr Int VICTORY = 1;
        static constexpr Int DEFEAT = 2;
        static constexpr Int ESCAPED = 3;
    };

    Int outcome = Outcome::NONE;
    bool victory = false;
    bool defeat = false;
    // Nur als Feld vorbereitet (siehe Aufgabenstellung), Flucht bleibt
    // unimplementiert -- immer false.
    bool escaped = false;
    Ref<ExperienceResult> experience_result;
    Int defeated_enemy_count = 0;
    // Beuteergebnis (Aufgabenstufe 3, siehe docs/combat_loot_analysis.md).
    // Identisches Objekt wie `CombatState.loot_result` (kein Kopieren) --
    // `gold_total`/`item_results` sind bereits seit Kampfbeginn gefuellt
    // (Aufgabenstufe 2), `gold_collected`/`item_collection_results`/
    // `rejected_items`/`inventory_full_items` erst nach diesem Aufruf, sofern
    // `victory` zutrifft (siehe CombatCompletionService._process_loot()).
    Ref<CombatLootResult> loot_result;
    // true, sobald der Controller zur Aussenwelt zurueckkehren darf.
    bool return_allowed = false;
    Vector2i world_position = Vector2i::ZERO;
    bool character_alive = true;
    // true, wenn dieser Aufruf tatsaechlich verarbeitet hat (false bei einem
    // wiederholten complete()-Aufruf fuer denselben bereits abgeschlossenen
    // Kampf, siehe docs/combat_completion_analysis.md Abschnitt 4).
    bool progression_processed = false;
    // Abschlussmeldungen OHNE den Beuteblock -- im Original die Siegzeile plus
    // die darauf folgende Leerzeile (Z. 157).
    TypedArray<String> messages;
    // Beuteblock, bewusst GETRENNT von `messages` gefuehrt: das Original zeigt
    // ihn in einer anderen Farbe (gelb) als die Siegzeile (weiss), live per
    // VICE-Pixelvergleich 2026-08-06 bestaetigt -- siehe
    // docs/combat_message_flow_analysis.md Abschnitt 12. Die Trennung ist reine
    // Datenstruktur, keine Anzeigelogik: welche Farbe daraus wird, entscheidet
    // allein CombatFieldController.
    TypedArray<String> loot_messages;
    TypedArray<String> errors;
};

}  // namespace ddd
