// Uebersetzt aus scripts/dungeon3d/dungeon_trap_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnisstruktur eines einzelnen Fallen-Wurfs (DungeonTrapData.roll()).
// Reine Diagnose-/Effektdaten -- DungeonTurnProcessor wendet die Effekte
// auf CharacterData an, diese Klasse veraendert selbst nichts.
//
// **Es gibt hier kein `stunned`.** Die Fallentabelle des Originals
// (Z. 5200-5292) betaeubt an keiner Stelle: die Gasfalle vergiftet
// (Z. 5252 -> `GOSUB3404`), die Nadelfalle ebenfalls, nur um zwei Stufen.
// Das Feld gab es bis 2026-08-10 und war eine Porterfindung -- siehe
// docs/dungeon_trap_original_divergences.md.
//
// `trap_type` ist der GEWUERFELTE Typ, auch wenn ausgewichen wurde. Bei
// `evaded` bleiben `messages` und `sound_steps` trotzdem beim Ausweichen
// stehen und alle Effektfelder auf 0/false: Z. 5212 endet auf `GOTO100`.
class DungeonTrapResult : public RefCounted {
    DDD_CLASS(DungeonTrapResult, RefCounted)
public:
    struct Type {
        static constexpr Int NONE = 0;
        static constexpr Int TREASURE = 1;
        static constexpr Int ROCKFALL = 2;
        static constexpr Int WIND = 3;
        static constexpr Int ACID = 4;
        static constexpr Int GAS = 5;
        static constexpr Int ASTRAL_FIELD = 6;
        static constexpr Int ARROW = 7;
        static constexpr Int NEEDLE = 8;
        static constexpr Int EXPLOSION = 9;
    };

    Int trap_type = Type::NONE;
    TypedArray<String> messages;
    // Farbnummer je Meldung, gleich lang wie `messages`.
    TypedArray<Int> message_colors;
    // Der Zweig endet auf einem zweiten `SYS5681`: Goldfund Z. 3220, Gas- und
    // Nadelfalle Z. 3404, Windfalle ohne Licht Z. 5210.
    bool blank_line_after = false;
    Int damage = 0;
    Int gold_found = 0;
    Int astral_lost = 0;
    Int poison_added = 0;
    bool light_extinguished = false;
    bool evaded = false;
    // Klang und Bildschirmblitz dieser Falle, je Schritt
    // `{"sound_event_id": String, "flash_color_index": int, "variant_index": int}`.
    // `flash_color_index == -1` heisst "kein Blitz", `variant_index` waehlt bei
    // mehrteiligen Ereignissen die Klangstelle (siehe DungeonTrapData.build_sound_steps()).
    //
    // Dieselbe Bauform wie DungeonCombatState.last_combat_steps und aus demselben
    // Grund: Klang und Blitz sind NICHT deckungsgleich. Zwei der neun Zweige
    // klingen ohne Farbe (Ausweichen Z. 5212, Magischer Wind Z. 5233), einer
    // faerbt aus dem Effekt heraus statt aus dem Schritt (Explosion Z. 5290) --
    // wer zwei parallele Listen fuehrt und nach Position paart, haengt den
    // falschen Klang an den falschen Blitz.
    TypedArray<Dictionary> sound_steps;

    void say(Int color_index, TypedArray<String> lines);
};

}  // namespace ddd
