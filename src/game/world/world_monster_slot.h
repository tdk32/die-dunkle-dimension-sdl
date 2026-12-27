// Uebersetzt aus scripts/world/world_monster_slot.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein einzelner wandernder Weltkarten-Gegner (siehe
// docs/world_map_monster_pursuit_analysis.md Abschnitt 1).
//
// Das Original haelt genau 10 solcher Slots in vier parallelen Byte-Arrays
// ($C010-$C037). Die Position ist dort **relativ zum Spieler** gespeichert,
// nicht absolut -- diese Klasse bildet das mit `offset` nach, weil daran die
// drei Reichweitengrenzen (zeichnen/bewegen/loeschen) haengen.
class WorldMonsterSlot : public RefCounted {
    DDD_CLASS(WorldMonsterSlot, RefCounted)
public:
    // Strukturkonstanten liegen bewusst HIER und nicht im Service: Slot und
    // State duerfen den Service nicht referenzieren (GDScript laedt sonst
    // zirkulaer und meldet "Identifier not declared in the current scope").
    // Der Service verweist seinerseits auf diese beiden Werte.
    static constexpr Int TILE_ID_OFFSET = 32;  // Kachel-ID = Gegnerindex + 32 (`l16A1`)
    static constexpr Int SLOT_COUNT = 10;      // genau 10 Plaetze (`ldx #$0A`)

    // Index in der 38-Eintraege-Weltkartentabelle (combat_enemy_stats.json).
    // -1 = Slot frei.
    Int enemy_index = -1;
    // 0 = Land, 1 = Wasser, 2 = Luft (Originaltabelle 50938).
    Int movement_type = 0;
    // Abstand zum Spieler in Feldern (x = Spalten, y = Zeilen).
    Vector2i offset = Vector2i::ZERO;

    bool is_active();
    void clear();
    Int tile_id();
    Dictionary to_dict();
    static Ref<WorldMonsterSlot> from_dict(Dictionary data);
};

}  // namespace ddd
