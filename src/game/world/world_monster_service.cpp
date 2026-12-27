#include "game/world/world_monster_service.h"

#include "game/character/character_data.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/map/map_data.h"
#include "game/world/world_monster_state.h"

namespace ddd {

// Z. 0/1: die Bitmaske, die das Original in `$16A5` schreibt.
Int WorldMonsterService::spawn_mask_for_level(Int level) {
    Int j = Int((level - 1) / 3.3);
    Int k = 0;
    for (Int i = 1, i_end = j + 1; i < i_end; ++i) {
        k += Int(1) << (8 - i);
    }
    Int mask = k & 240;
    if (level > 17) {
        mask = SPAWN_MASK_HIGH_LEVEL;
    }
    if (level == 21) {
        mask = SPAWN_MASK_LEVEL_21;
    }
    if (level == 1) {
        mask = SPAWN_MASK_LEVEL_1;
    }
    return mask;
}

// Wie viele Zuege im Mittel auf einen Spawnversuch kommen: `($DC04 AND
// maske) = 0` trifft auf `2^(8-bits)` von 256 Werten zu, also `1/2^bits`.
Int WorldMonsterService::spawn_chance_denominator_for_level(Int level) {
    Int mask = spawn_mask_for_level(level);
    Int bits = 0;
    for (Int bit_index = 0; bit_index < 8; ++bit_index) {
        if ((mask & (Int(1) << bit_index)) != 0) {
            bits += 1;
        }
    }
    return Int(1) << bits;
}

// Beim Betreten der Weltkarte aufzurufen -- friert die Spawnrate fuer diese
// Sitzung ein, so wie `ddd.twna.prg` Z. 0-2 die Maske beim `RUN` des
// Treibers einmalig in den Maschinencode pokt.
//
// Zu rufen bei: Spielstart, Rueckkehr aus einem Ort, Laden eines
// Spielstands -- also ueberall dort, wo das Original `ddd.twna.prg` neu
// startet.
void WorldMonsterService::begin_world_map_session(Ref<WorldMonsterState> state, Ref<CharacterData> character) {
    if (state == nullptr) {
        return;
    }
    Int level = character != nullptr ? character->level : 1;
    state->spawn_chance_denominator = spawn_chance_denominator_for_level(level);
}

// Ergebnis eines Zuges. `contact_slot` ist gesetzt, wenn ein Gegner das
// Spielerfeld erreicht hat -- dann startet der Kampf (Original: BASIC Z. 9
// `IFPEEK(892)>31GOTO57`).
// Nr. 422: Bewegungsart (0-2) des Gegners, dessen Erscheinen in diesem Zug
// versucht wurde, sonst -1. Das Original legt sie mit `$16C0 STA $02` auf
// genau die Zelle, aus der BASIC mit `PEEK(2)` das Gelaende liest.

// Ein kompletter Zug in Originalreihenfolge (u174E): aufraeumen, bewegen,
// spawnen. Das Zeichnen macht der Aufrufer.
Ref<WorldMonsterService::TurnResult> WorldMonsterService::advance(
    Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, Ref<CharacterData> character,
    Ref<RandomNumberGenerator> rng, TypedArray<Vector2i> vehicle_cells) {
    Ref<WorldMonsterService::TurnResult> result = make<WorldMonsterService::TurnResult>();
    if (state == nullptr || map_data == nullptr || rng == nullptr) {
        return result;
    }
    clear_contact_slots(state);
    result->despawned_count = _despawn_out_of_range(state);
    result->moved_count = _pursue(state, map_data, player_position, vehicle_cells, rng);
    result->spawned_slot = _try_spawn(state, map_data, player_position, character, rng, result, vehicle_cells);
    for (Ref<WorldMonsterSlot> slot : state->active_slots()) {
        if (slot->offset == Vector2i::ZERO) {
            result->contact_slot = slot;
            break;
        }
    }
    return result;
}

// Die Gegnerpositionen sind **relativ zum Spieler** gespeichert (dx/dy in
// `$C024`-`$C02D` bzw. `$C02E`-`$C037`, siehe
// docs/world_map_monster_pursuit_analysis.md Abschnitt 1). Damit ein
// stehender Gegner beim Laufen des Spielers an seinem Weltplatz bleibt,
// muessen alle zehn Offsets bei JEDEM Spielerschritt gegengerechnet
// werden -- und genau das tut das Original am Ende jeder der vier
// Schrittroutinen:
//
// | Richtung | Routine | Schleife |
// |---|---|---|
// | Norden | `$11D3` (`SYS4563`) | `LDX #$0A : INC $C02D,X` -> dy += 1 |
// | Sueden | `$120D` (`SYS4621`) | `LDX #$0A : DEC $C02D,X` -> dy -= 1 |
// | Westen | `$124D` (`SYS4685`) | `LDX #$0A : INC $C023,X` -> dx += 1 |
// | Osten  | `$128F` (`SYS4751`) | `LDX #$0A : DEC $C023,X` -> dx -= 1 |
//
// Es ist also schlicht `offset -= richtung`, angewandt auf alle Slots --
// auch auf die inaktiven, was ohne Wirkung bleibt.
//
// **Das fehlte im Port bis 2026-08-20** (Nutzerbeobachtung: "das bild der
// schlange ist irgendwie teil des characters, bewegt sich also die ganze
// zeit als eine art spiegelbild mit"). Ohne die Gegenrechnung behaelt ein
// Gegner seinen Abstand zum Spieler bei, egal wohin dieser laeuft -- er
// klebt an ihm fest, statt stehen zu bleiben.
//
// Aufzurufen ist das bei jedem Schritt, der im Original ueber eine der vier
// Routinen laeuft: normaler Schritt und jeder einzelne Galoppschritt
// (Z. 15-18/35-38), jeder Flugschritt der Feuerechse (Z. 45-54) und der
// Rueckstoss durch Lava (Z. 286-289, dort mit umgekehrter Richtung).
Int WorldMonsterService::shift_offsets_after_player_step(Ref<WorldMonsterState> state, Vector2i direction) {
    if (state == nullptr || direction == Vector2i::ZERO) {
        return 0;
    }
    Int shifted = 0;
    for (Ref<WorldMonsterSlot> slot : state->slots) {
        if (!slot->is_active()) {
            continue;
        }
        slot->offset -= direction;
        shifted += 1;
    }
    return shifted;
}

// `l16CB`: Gegner, die auf dem Spielerfeld stehen, werden zu Beginn des
// naechsten Zuges entfernt. Im Original raeumt das genau den Gegner weg,
// der gerade den Kampf ausgeloest hat -- ohne diesen Schritt wuerde der
// Kampf nach der Rueckkehr sofort erneut starten (betrifft auch den
// ESC-Abbruch des Ports, siehe CombatFieldController.perform_debug_return()).
Int WorldMonsterService::clear_contact_slots(Ref<WorldMonsterState> state) {
    if (state == nullptr) {
        return 0;
    }
    Int cleared = 0;
    for (Ref<WorldMonsterSlot> slot : state->slots) {
        if (slot->is_active() && slot->offset == Vector2i::ZERO) {
            slot->clear();
            cleared += 1;
        }
    }
    return cleared;
}

// `l14C3`/`u176E`: exakter Vergleich auf 16 -- funktioniert, weil sich
// Spieler und Gegner pro Zug um hoechstens 1 Feld je Achse bewegen.
Int WorldMonsterService::_despawn_out_of_range(Ref<WorldMonsterState> state) {
    Int despawned = 0;
    for (Ref<WorldMonsterSlot> slot : state->slots) {
        if (!slot->is_active()) {
            continue;
        }
        if (absi(slot->offset.x) >= DESPAWN_DISTANCE || absi(slot->offset.y) >= DESPAWN_DISTANCE) {
            slot->clear();
            despawned += 1;
        }
    }
    return despawned;
}

// `l14C3`: ein Feld pro Zug auf den Spieler zu, Diagonale erlaubt. Bei
// Blockade erst nur X, dann nur Y -- keine Wegfindung, notfalls stehen
// bleiben. Ausserhalb +-6 friert der Gegner ein (`l1429`).
//
// Nr. 422b: die Schleife laeuft vom zehnten Platz abwaerts (`LDX #$0A ... DEX`)
// -- stehen sich zwei Gegner im Weg, zieht der hoehere Platz zuerst.
Int WorldMonsterService::_pursue(
    Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, TypedArray<Vector2i> vehicle_cells,
    Ref<RandomNumberGenerator> rng) {
    Int moved = 0;
    for (Int index = state->slots.size() - 1; index > -1; --index) {
        Ref<WorldMonsterSlot> slot = state->slots[index];
        if (!slot->is_active()) {
            continue;
        }
        if (absi(slot->offset.x) > PURSUIT_RANGE || absi(slot->offset.y) > PURSUIT_RANGE) {
            continue;
        }
        Vector2i step = Vector2i(-signi(slot->offset.x), -signi(slot->offset.y));
        if (step == Vector2i::ZERO) {
            continue;
        }
        TypedArray<Vector2i> candidates = array_of<Vector2i>(
            {slot->offset + step, Vector2i(slot->offset.x + step.x, slot->offset.y), Vector2i(slot->offset.x, slot->offset.y + step.y)});
        for (Vector2i candidate : candidates) {
            if (candidate == slot->offset) {
                continue;
            }
            if (!_can_enter(state, map_data, player_position, slot, candidate, vehicle_cells, rng)) {
                continue;
            }
            slot->offset = candidate;
            moved += 1;
            break;
        }
    }
    return moved;
}

// `l15DA`: Zielfeld muss zur Bewegungsart passen UND frei von anderen
// Gegnern sein (Gegner blockieren sich gegenseitig).
bool WorldMonsterService::_can_enter(
    Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, Ref<WorldMonsterSlot> slot, Vector2i target_offset,
    TypedArray<Vector2i> vehicle_cells, Ref<RandomNumberGenerator> rng) {
    if (state->has_slot_at(target_offset, slot)) {
        return false;
    }
    // Abweichung Nr. 275: das SPIELERFELD ist kein Terrainfeld.
    //
    // `l1468` liest die Zielzelle aus dem KARTENPUFFER, und ins Zentrum
    // schreibt `u11B9` vorher den Spieler:
    //
    //     11B9: lda $C005      ; Fortbewegungsart
    //     11BD: adc #$1A       ; + 26
    //
    // `twna` Z. 418 (`POKE49157,1`) zeigt: **zu Fuss ist die
    // Fortbewegungsart 1**, nicht 0 -- der Spieler steht also als **27** im
    // Puffer, beritten/zu Schiff als 28-31. Und der Wasserzweig
    // (`l1495`) sperrt nur 3..26:
    //
    //     14A5: cmp #$03 : bmi -> frei      (Wasser 0-2)
    //     14AB: cmp #$1B : bmi -> blockiert (Terrain 3-26)
    //     14AF: rts           -> frei       (Figuren 27-31)
    //
    // Der Test trennt **Terrain von Figuren**, nicht Land von Wasser. Auch
    // der Landzweig (`l14B0`) laesst 27-31 durch. Ein Wassergegner kann den
    // Spieler deshalb sehr wohl am Ufer erreichen -- am 2026-09-06 im
    // laufenden Original beobachtet (Seeschlange, Spieler zu Fuss an Land).
    //
    // Bis dahin pruefte der Port hier das WELTKARTEN-TERRAIN unter dem
    // Spieler und liess Wassergegner nie an Land. Die Analyse in
    // docs/world_map_monster_pursuit_analysis.md Abschnitt 6 behauptete
    // dasselbe und hat den `cmp #$1B`-Zweig uebersehen.
    if (target_offset == Vector2i::ZERO) {
        return true;
    }
    Int tile_id = _buffer_tile(map_data, player_position, target_offset, vehicle_cells, rng);
    // Auch abgestellte Reittiere und Schiffe sind Figuren.
    return tile_id >= PLAYER_TILE || can_move_onto(slot->movement_type, tile_id);
}

// `$1468`: die Zielzelle im 11x11-Kartenpuffer ab `$0340`, OHNE Pruefung, ob
// das Feld ueberhaupt darin liegt. Verfolgt wird aber schon ab Abstand 6
// (PURSUIT_RANGE), einem Feld ausserhalb -- dort liest das Original die
// Nachbarzelle im Speicher (Nr. 422b, am Original gemessen):
//   rechts/links daneben  die naechste/vorige Pufferzeile
//   darunter              Reste der entpackten Karte: Zeile y+3
//   darueber              die leeren Zellen vor dem Puffer (0 = Wasser) --
//                         bis auf `$033C`, zwei Felder rechts vom Spieler: das
//                         ist der Bildzaehler der Wasserbewegung, 1 bis 12 (Nr. 483)
Int WorldMonsterService::_buffer_tile(
    Ref<MapData> map_data, Vector2i player_position, Vector2i offset, TypedArray<Vector2i> vehicle_cells, Ref<RandomNumberGenerator> rng) {
    Int index = (offset.y + DRAW_RANGE) * VIEW_SIZE + offset.x + DRAW_RANGE;
    if (index == WATER_COUNTER_CELL) {
        return rng->randi_range(1, WATER_COUNTER_MAX);
    }
    if (index < 0) {
        return 0;
    }
    if (index >= VIEW_SIZE * VIEW_SIZE) {
        // `$1085` entpackt 15 Felder je Zeile und schiebt sie danach auf 11
        // zusammen; der Rest bleibt stehen.
        Int phase = posmod(player_position.x + 1, 3);
        Int column = index - VIEW_SIZE * VIEW_SIZE + 1;
        return _ring_tile(map_data, player_position + Vector2i(column - DRAW_RANGE - phase, 3));
    }
    Vector2i cell = Vector2i(imod(index, VIEW_SIZE) - DRAW_RANGE, idiv(index, VIEW_SIZE) - DRAW_RANGE);
    if (cell == Vector2i::ZERO || vehicle_cells.has(player_position + cell)) {
        return PLAYER_TILE;
    }
    return _ring_tile(map_data, player_position + cell);
}

Int WorldMonsterService::_ring_tile(Ref<MapData> map_data, Vector2i position) {
    return _tile_at(map_data, Vector2i(posmod(position.x, map_data->width), position.y));
}

// Terrainregel fuer die BEWEGUNG (`l1495`-`l14C2`) -- bewusst grosszuegiger
// als die Spawnregel: Landgegner duerfen z. B. ueber Bruecken und
// Ortsfelder ziehen, auf denen sie nie entstehen wuerden.
bool WorldMonsterService::can_move_onto(Int movement_type, Int tile_id) {
    switch (movement_type) {
        case MOVEMENT_AIR: {
            return true;
        }
        case MOVEMENT_WATER: {
            return tile_id < WATER_TILE_LIMIT;
        }
        default: {
            if (tile_id < WATER_TILE_LIMIT) {
                return false;
            }
            return tile_id != TILE_MOUNTAIN && tile_id != TILE_LAVA;
        }
    }
}

// Terrainregel fuer den SPAWN (`l13AA`-`l1422`).
bool WorldMonsterService::can_spawn_onto(Int movement_type, Int tile_id) {
    if (tile_id >= SPAWN_TILE_LIMIT) {
        return false;
    }
    switch (movement_type) {
        case MOVEMENT_AIR: {
            return true;
        }
        case MOVEMENT_WATER: {
            return tile_id < WATER_TILE_LIMIT;
        }
        default: {
            return tile_id >= WATER_TILE_LIMIT && tile_id < LAND_SPAWN_LIMIT;
        }
    }
}

// `l16A1` + `l1352`. Liefert den belegten Slot oder null.
Ref<WorldMonsterSlot> WorldMonsterService::_try_spawn(
    Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, Ref<CharacterData> character,
    Ref<RandomNumberGenerator> rng, Ref<WorldMonsterService::TurnResult> result, TypedArray<Vector2i> vehicle_cells) {
    Int player_level = character != nullptr ? character->level : 1;
    // 1. Zeitfilter -- die Rate steht seit dem Betreten der Weltkarte fest
    // (siehe begin_world_map_session()). Ist sie nicht gesetzt, wird sie aus
    // der aktuellen Stufe abgeleitet; das entspricht einem Betreten mit eben
    // dieser Stufe.
    Int denominator = state->spawn_chance_denominator;
    if (denominator <= 0) {
        denominator = spawn_chance_denominator_for_level(player_level);
    }
    if (denominator > 1 && rng->randi_range(1, denominator) != 1) {
        return nullptr;
    }
    // 2. Gegnerauswahl inkl. Originalverwerfung bei >= 38. Gleichverteilt --
    // live gegengeprueft (236 Wuerfe, 7,6 % in der Stufe-1-Menge gegen 7,8 %
    // nominell), der Rasterzaehler ist als Zufallsquelle unauffaellig.
    Int enemy_index = rng->randi_range(0, ENEMY_ROLL_RANGE - 1);
    if (enemy_index >= ENEMY_COUNT) {
        return nullptr;
    }
    Dictionary stats = CombatEnemyStats::get_stats_by_index(enemy_index);
    if (stats.is_empty()) {
        return nullptr;
    }
    // 3. Stufengate: minimum_level <= Spielerstufe.
    if (to_int(stats.get("minimum_level"_s, 1)) > player_level) {
        return nullptr;
    }
    // `$16BD LDA $C6FA,X : STA $02` -- noch VOR der Platzsuche.
    Int movement_type = to_int(stats.get("movement_type"_s, MOVEMENT_LAND));
    result->spawn_attempt_movement_type = movement_type;
    // 4. freier Slot (sonst kein Spawn -- harte Obergrenze 10).
    Ref<WorldMonsterSlot> slot = state->find_free_slot();
    if (slot == nullptr) {
        return nullptr;
    }
    Vector2i offset = _roll_spawn_offset(rng);
    Int tile_id = _ring_tile(map_data, player_position + offset);
    if (tile_id < 0 || !can_spawn_onto(movement_type, tile_id)) {
        return nullptr;
    }
    // `$13A5 CMP #$14`: ein abgestelltes Reittier (28-31) sperrt das Feld.
    // Ein Gegner auf demselben Feld sperrt es NICHT -- die zeichnet `$13F3`
    // erst danach in den Puffer (Nr. 422b).
    if (vehicle_cells.has(player_position + offset)) {
        return nullptr;
    }
    slot->enemy_index = enemy_index;
    slot->movement_type = movement_type;
    slot->offset = offset;
    return slot;
}

// Startposition am Rand des sichtbaren 11x11-Fensters: eine Achse auf +-5,
// die andere zufaellig. Die schiefe Verteilung des Originals
// (Rasterzeile & 15, Werte >= 11 minus 8, dann -5) wird bewusst exakt
// nachgebildet -- sie bevorzugt Ecken/Mitte messbar anders als eine
// Gleichverteilung.
Vector2i WorldMonsterService::_roll_spawn_offset(Ref<RandomNumberGenerator> rng) {
    Int raw = rng->randi_range(0, 15);
    if (raw >= 11) {
        raw -= 8;
    }
    Int free_axis = raw - 5;
    Int edge = rng->randi_range(0, 1) == 0 ? SPAWN_EDGE : -SPAWN_EDGE;
    if (rng->randi_range(0, 1) == 0) {
        return Vector2i(edge, free_axis);
    }
    return Vector2i(free_axis, edge);
}

Int WorldMonsterService::_tile_at(Ref<MapData> map_data, Vector2i position) {
    if (map_data == nullptr) {
        return -1;
    }
    if (position.x < 0 || position.y < 0 || position.x >= map_data->width || position.y >= map_data->height) {
        return -1;
    }
    return map_data->get_tile_id(position);
}

// Sichtbare Gegner fuer den Renderer: nur innerhalb +-5 (`l13DA`).
TypedArray<Ref<WorldMonsterSlot>> WorldMonsterService::visible_slots(Ref<WorldMonsterState> state) {
    TypedArray<Ref<WorldMonsterSlot>> result;
    if (state == nullptr) {
        return result;
    }
    for (Ref<WorldMonsterSlot> slot : state->active_slots()) {
        if (absi(slot->offset.x) <= DRAW_RANGE && absi(slot->offset.y) <= DRAW_RANGE) {
            result.append(slot);
        }
    }
    // `$13F3` zeichnet von Slot 10 nach 1: auf einem gemeinsamen Feld bleibt
    // der niedrigste Slot stehen (Nr. 492).
    result.reverse();
    return result;
}

static const ClassBinder<WorldMonsterService> binder_WorldMonsterService(
    "WorldMonsterService", "res://scripts/world/world_monster_service.gd", [](ClassInfo&) {

    });

bool WorldMonsterService::TurnResult::has_contact() {
    return contact_slot != nullptr;
}

static const ClassBinder<WorldMonsterService::TurnResult> binder_WorldMonsterService_TurnResult(
    "WorldMonsterService::TurnResult", "", [](ClassInfo&) {

    });

}  // namespace ddd
