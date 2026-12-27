#include "game/combat/combat_movement_rules.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

const TypedArray<Int>& CombatMovementRules::FLY_TERRAIN_TALL_TILES() {
    static const TypedArray<Int> value = array_of<Int>({70, 85});
    return value;
}

Vector2i CombatMovementRules::get_target_position(Ref<CombatActorState> actor, Vector2i direction) {
    return actor->position + direction;
}

bool CombatMovementRules::is_occupied(Ref<CombatState> combat_state, Vector2i position) {
    return combat_state->get_all_occupied_positions().has(position);
}

bool CombatMovementRules::is_terrain_allowed(Int movement_type, Ref<CombatMapData> map_data, Vector2i position) {
    if (map_data == nullptr || !map_data->is_inside(position)) {
        return false;
    }
    Int tile_id = map_data->get_tile(position);
    switch (movement_type) {
        case WorldEnemyData::MovementType::SWIM: {
            return tile_id >= 0 && tile_id < SWIM_TERRAIN_MAX_EXCLUSIVE;
        }
        case WorldEnemyData::MovementType::FLY: {
            return (tile_id >= 0 && tile_id < FLY_TERRAIN_MAX_EXCLUSIVE) || FLY_TERRAIN_TALL_TILES().has(tile_id);
        }
        default: {
            return tile_id >= WALK_TERRAIN_MIN && tile_id <= WALK_TERRAIN_MAX;
        }
    }
}

// Aufstellung vor dem ersten Zug (`twna` Z. 486-488 und 516-518, Nr. 405):
// jede Figur wird einzeln nach ihrer Bewegungsart geprueft. Schwimmer
// brauchen Wasser (`PEEK(Z)>2` wird verworfen), Laeufer Land
// (`PEEK(Z)<3` wird verworfen), und ueber 11 stellt das Original niemanden
// auf -- anders als beim Flug selbst auch keinen Flieger.
bool CombatMovementRules::is_spawn_allowed(Int movement_type, Ref<CombatMapData> map_data, Vector2i position) {
    return is_terrain_allowed(movement_type, map_data, position) && map_data->get_tile(position) <= WALK_TERRAIN_MAX;
}

// Liefert "" wenn die Bewegung erlaubt ist, sonst einen Blockierungsgrund
// ("out_of_bounds"/"occupied"/"terrain_blocked").
String CombatMovementRules::get_block_reason(Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction) {
    if (combat_state == nullptr || combat_state->map_data == nullptr) {
        return "no_map"_s;
    }
    Vector2i target = get_target_position(actor, direction);
    if (!combat_state->map_data->is_inside(target)) {
        return "out_of_bounds"_s;
    }
    if (is_occupied(combat_state, target)) {
        return "occupied"_s;
    }
    if (!is_terrain_allowed(actor->movement_type, combat_state->map_data, target)) {
        return "terrain_blocked"_s;
    }
    return ""_s;
}

bool CombatMovementRules::can_move_actor(Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction) {
    return get_block_reason(combat_state, actor, direction) == ""_s;
}

// Chebyshev-Nachbarschaft (docs/combat_turn_system_analysis.md Abschnitt
// 4.2: "ABS(DX)<2 UND ABS(DY)<2" -- schliesst diagonale Nachbarschaft ein).
// Wird fuer den Gegner-Angriffsausloeser verwendet (Gegner koennen
// diagonal angreifen, der Spieler nicht, siehe Analyse Abschnitt 4.2).
bool CombatMovementRules::is_chebyshev_adjacent(Vector2i position_a, Vector2i position_b) {
    return absi(position_a.x - position_b.x) < 2 && absi(position_a.y - position_b.y) < 2;
}

// Die Schrittkette des Gegnerzugs, Z. 202-213 -- bewusst als Ablauf und
// nicht als Kandidatenliste, weil zwei ihrer Eigenheiten sich nur so
// abbilden lassen (siehe Abweichung Nr. 156).
//
//   202 DX=X-X(I):DY=Y-Y(I):IFZ1THENDX=-DX:DY=-DY
//   203 IFABS(DX)>ABS(DY)GOTO209
//   204 DY=SGN(DY):Z=832+X(I)+11*(Y(I)+DY):GOSUB223:IFKTHENDX=.:GOTO214
//   205 DX=SGN(DX):Z=832+X(I)+DX+11*Y(I):GOSUB223:IFKTHENDY=.:GOTO214
//   206 DX=-DX:Z=832+X(I)+DX+11*Y(I):GOSUB223:IFKTHENDY=.:GOTO214
//   207 IFZ1=2GOTO217
//   208 Z1=2:DX=SGN(INT(FNR(3)-2)):DY=SGN(INT(FNR(3)-2)):GOTO204
//   209-213 dasselbe mit vertauschten Achsen
//
// **Drei** Kandidaten je Zweig, nicht zwei: nach der primaeren und der
// sekundaeren Achse kommt die sekundaere Achse noch einmal mit
// umgekehrtem Vorzeichen (Z. 206 bzw. 211). Danach EIN Wiederholungslauf
// mit einem Zufallspaar aus {-1,0,1}, dann steht der Gegner still.
//
// `Z1` traegt dabei zwei Bedeutungen: vor dem Schritt ist es der
// Fluchtzustand aus Z. 162, ab Z. 208/213 der Merker "schon einmal
// gewuerfelt". Das ist kein Schoenheitsfehler, sondern hat eine Folge:
// Z. 228 gibt `K=2` nur bei `Z1=1` aus, also verliert ein fliehender
// Gegner mit dem Wiederholungswurf seinen Fluchtweg ueber den Feldrand.
Dictionary CombatMovementRules::resolve_enemy_step(
    Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i target_position, bool flee, Ref<RandomNumberGenerator> rng) {
    Int dx = target_position.x - actor->position.x;
    Int dy = target_position.y - actor->position.y;
    if (flee) {
        dx = -dx;
        dy = -dy;
    }
    // Z. 203 entscheidet EINMAL, welcher Zweig gilt; der Wiederholungslauf
    // springt auf 204 bzw. 209 zurueck, nie auf 203.
    bool x_dominant = absi(dx) > absi(dy);
    bool may_flee_off_field = flee;
    bool already_retried = false;
    while (true) {
        // Z. 228 prueft die Feldgrenze nicht am geprueften Zielfeld,
        // sondern an `X(I)+DX` UND `Y(I)+DY` -- mit dem jeweils AKTUELLEN
        // Stand beider Variablen. Beim ersten Kandidaten steht die andere
        // Achse noch auf ihrem Rohwert und landet damit auf der
        // Spielerspalte bzw. -zeile, also immer im Feld. Ab dem zweiten
        // Kandidaten steht dort der bereits verworfene Schritt: fuehrt der
        // aus dem Feld heraus, faellt die ganze restliche Kette mit.
        // Deshalb fuehrt die Kette `bounds` als eigenen Zustand mit.
        TypedArray<Vector2i> chain;
        TypedArray<Vector2i> bounds;
        if (x_dominant) {
            Int raw_dy = dy;
            dx = signi(dx);
            chain.append(Vector2i(dx, 0));  // Z. 209
            bounds.append(Vector2i(dx, raw_dy));
            dy = signi(dy);
            chain.append(Vector2i(0, dy));  // Z. 210
            bounds.append(Vector2i(dx, dy));
            dy = -dy;
            chain.append(Vector2i(0, dy));  // Z. 211
            bounds.append(Vector2i(dx, dy));
        } else {
            Int raw_dx = dx;
            dy = signi(dy);
            chain.append(Vector2i(0, dy));  // Z. 204
            bounds.append(Vector2i(raw_dx, dy));
            dx = signi(dx);
            chain.append(Vector2i(dx, 0));  // Z. 205
            bounds.append(Vector2i(dx, dy));
            dx = -dx;
            chain.append(Vector2i(dx, 0));  // Z. 206
            bounds.append(Vector2i(dx, dy));
        }
        for (Int index = 0, index_end = chain.size(); index < index_end; ++index) {
            Int result = _check_candidate(combat_state, actor, chain[index], bounds[index], may_flee_off_field);
            if (result != STEP_NONE) {
                return dict({{"step"_s, result}, {"direction"_s, chain[index]}});
            }
        }
        // Z. 207/212 "IFZ1=2GOTO217": der Wiederholungslauf gibt es genau
        // einmal. Ohne Wuerfel bricht die Kette hier ebenfalls ab -- das
        // ist kein Ersatzverhalten, sondern der Zustand vor Nr. 156.
        if (already_retried || rng == nullptr) {
            return dict({{"step"_s, STEP_NONE}, {"direction"_s, Vector2i::ZERO}});
        }
        already_retried = true;
        // Z. 208/213. `Z1=2` ist zugleich der Merker und das Ende des
        // Fluchtzustands.
        may_flee_off_field = false;
        dx = _random_offset(rng);
        dy = _random_offset(rng);
    }
    return dict({{"step"_s, STEP_NONE}, {"direction"_s, Vector2i::ZERO}});
}

// `FNR(3)` ist `INT(3*RND(TI)+1)`, also 1..3; `INT(FNR(3)-2)` damit
// -1, 0 oder 1 zu je einem Drittel.
Int CombatMovementRules::_random_offset(Ref<RandomNumberGenerator> rng) {
    return rng->randi_range(1, 3) - 2;
}

Int CombatMovementRules::_check_candidate(
    Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i candidate, Vector2i bounds_offset, bool may_flee_off_field) {
    if (combat_state == nullptr || combat_state->map_data == nullptr) {
        return STEP_NONE;
    }
    if (actor->movement_type == WorldEnemyData::MovementType::FLY
        && !_flier_reaches_bounds_check(combat_state, actor->position + candidate)) {
        return STEP_NONE;
    }
    // Z. 228, der Grenzteil: er kommt NACH der Terrainpruefung und
    // ueberschreibt deren Ergebnis in beide Richtungen.
    if (!combat_state->map_data->is_inside(actor->position + bounds_offset)) {
        return may_flee_off_field ? STEP_FLED : STEP_NONE;
    }
    if (candidate == Vector2i::ZERO) {
        // `SGN(0)` ist 0: der Kandidat zeigt auf das eigene Feld, in dem
        // im Original die eigene Spielfigur steht (Z. 215 `POKEZ,M(I)+32`).
        // Der Wert liegt ausserhalb jeder Begehbarkeitsspanne, also nie K=1.
        return STEP_NONE;
    }
    if (!can_move_actor(combat_state, actor, candidate)) {
        return STEP_NONE;
    }
    return STEP_MOVE;
}

// Nr. 540: fuer Flieger (Arten 5-9) gilt Z. 230/231 statt Z. 224-227 --
//
//   230 IFPEEK(Z)<27ORPEEK(Z)=70ORPEEK(Z)=85THENK=1:GOTO228
//   231 RETURN
//
// Ist das Feld nicht ueberfliegbar oder besetzt, kehrt die Unterroutine
// zurueck, OHNE Z. 228 zu erreichen: kein Feldabgang. `Z` ist linear
// gerechnet, links vom Rand liest es also das letzte Feld der Zeile
// darueber. Ueber und unter dem Feld stehen im Speicher nur kleine Werte,
// dort ist der Weg frei.
bool CombatMovementRules::_flier_reaches_bounds_check(Ref<CombatState> combat_state, Vector2i target) {
    Int width = combat_state->map_data->width;
    Int index = target.x + width * target.y;
    if (index < 0 || index >= width * combat_state->map_data->height) {
        return true;
    }
    Vector2i read = Vector2i(imod(index, width), floori(double(index) / double(width)));
    return !is_occupied(combat_state, read) && is_terrain_allowed(WorldEnemyData::MovementType::FLY, combat_state->map_data, read);
}

// Rueckwaertsvertraeglicher Zugang fuer Aufrufer, die nur die Richtung
// brauchen. Ein Feldabgang im Fluchtzustand liefert hier `Vector2i.ZERO`
// -- er ist kein Schritt, sondern das Ende des Gegners.
Vector2i CombatMovementRules::choose_step_direction(
    Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i target_position, bool flee, Ref<RandomNumberGenerator> rng) {
    Dictionary result = resolve_enemy_step(combat_state, actor, target_position, flee, rng);
    if (to_int(result.get("step"_s, STEP_NONE)) == STEP_MOVE) {
        return result.get("direction"_s, Vector2i::ZERO).to<Vector2i>();
    }
    return Vector2i::ZERO;
}

static const ClassBinder<CombatMovementRules> binder_CombatMovementRules(
    "CombatMovementRules", "res://scripts/combat/combat_movement_rules.gd", [](ClassInfo&) {

    });

}  // namespace ddd
