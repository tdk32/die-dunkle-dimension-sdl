// Uebersetzt aus scripts/world/world_monster_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class WorldMonsterSlot;

// Die 10 Gegner-Slots der Weltkarte (siehe
// docs/world_map_monster_pursuit_analysis.md Abschnitt 1).
//
// Feste Groesse, kein dynamisches Anhaengen: das Original hat exakt 10
// Plaetze, und "kein freier Platz = kein Spawn" ist eine echte Spielregel,
// keine Implementierungsgrenze.
class WorldMonsterState : public RefCounted {
    DDD_CLASS(WorldMonsterState, RefCounted)
public:
    // Feste Startseeschlange (ddd.prep.prg Z. 1450, siehe
    // docs/new_game_start_analysis.md Abschnitt 4):
    //
    //     POKE49168,35 : POKE49178,1 : POKE49188,250 : POKE49198,2
    //
    // `35 = 32 + 3` -> Gegnerindex 3 = SEESCHLANGE (Namens-DATA-Zeile
    // ddd.twna.prg Z. 592), Bewegungsart 1 = Wasser, dx = 250 im
    // Zweierkomplement = -6, dy = +2. Das Loesungsheft (Z. 98) warnt
    // ausdruecklich vor ihr.
    //
    // Der Slot startet damit auf einem Gebirgsfeld, was Absicht ist: `|dx| = 6`
    // liegt ausserhalb des Zeichenrahmens (+-5), aber innerhalb des
    // Bewegungsrahmens (+-6). Die Schlange ist im ersten Zug also unsichtbar,
    // zieht sofort und landet auf Wasser -- die Bewegungsregel prueft nur das
    // Zielfeld. Die Spawn-Terrainpruefung gilt nur fuer gewuerfelte Spawns.
    static constexpr Int START_SEA_SERPENT_ENEMY_INDEX = 3;
    static constexpr Int START_SEA_SERPENT_MOVEMENT_TYPE = 1;
    static constexpr Vector2i START_SEA_SERPENT_OFFSET = Vector2i(-6, 2);

    TypedArray<Ref<WorldMonsterSlot>> slots;
    // Eingefrorener Spawn-Nenner der laufenden Weltkartensitzung (siehe
    // WorldMonsterService.spawn_mask_for_level()). Das Original rechnet die
    // Maske NICHT pro Zug, sondern einmal beim Betreten der Weltkarte
    // (`ddd.twna.prg` Z. 0-2 laufen beim `RUN` des Treibers) und schreibt sie in
    // den Maschinencode. Wer unterwegs aufsteigt, spielt bis zum naechsten
    // Ortsbesuch mit der alten Rate weiter.
    //
    // Bewusst NICHT im Spielstand gefuehrt: das Original pokt die Maske beim
    // Laden genauso neu wie bei jedem anderen Betreten der Weltkarte. `0` heisst
    // "noch nicht gesetzt" -- dann leitet advance() sie aus der aktuellen Stufe
    // ab, was dem Betreten mit eben dieser Stufe entspricht.
    Int spawn_chance_denominator = 0;

    void _init();
    static Ref<WorldMonsterState> for_new_game();
    void reset();
    TypedArray<Ref<WorldMonsterSlot>> active_slots();
    Int active_count();
    Ref<WorldMonsterSlot> find_free_slot();
    bool has_slot_at(Vector2i offset, Ref<WorldMonsterSlot> except_slot = nullptr);
    void clear_all();
    Dictionary to_dict();
    static Ref<WorldMonsterState> from_dict(Dictionary data);
};

}  // namespace ddd
