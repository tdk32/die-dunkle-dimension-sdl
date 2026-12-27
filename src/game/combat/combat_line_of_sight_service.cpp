#include "game/combat/combat_line_of_sight_service.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/combat/line_of_sight_result.h"

namespace ddd {

// Prueft die Schusslinie ab `actor.position + direction` (der Startpunkt
// selbst wird nie geprueft, Analyse Abschnitt 5: Mindestreichweite 1 Feld).
// `pierces_terrain=true` bildet die ELBENBOGEN-Ausnahme ab (Analyse
// Abschnitt 5, Z. 117: "IFWA<>17ORZZ>.GOTO120").
// `maximum_range` begrenzt die Bahn auf so viele Felder; **-1 heisst „bis
// Rand oder Hindernis"** und ist der Regelfall (`Z=1` in twna Z. 110/114).
// Nur der TODESBLITZ setzt `Z` wieder auf 0 und reicht damit genau ein Feld
// weit -- Abweichung Nr. 259.
Ref<LineOfSightResult> CombatLineOfSightService::check(
    Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction, bool pierces_terrain, Int maximum_range) {
    Ref<LineOfSightResult> result = make<LineOfSightResult>();
    result->source_position = actor->position;
    if (combat_state == nullptr || combat_state->map_data == nullptr) {
        result->errors.append("no_map"_s);
        result->in_range = false;
        return result;
    }
    if (direction == Vector2i::ZERO) {
        result->errors.append("no_direction"_s);
        result->in_range = false;
        return result;
    }
    Ref<CombatMapData> map_data = combat_state->map_data;
    Vector2i position = actor->position;
    TypedArray<Int> blocking_tile_ids = CombatTilesetBuilder::get_projectile_blocking_tile_ids(true);
    // Obergrenze statt `while true` (rein fuer die statische GDScript-
    // Rueckgabepruefung "not all code paths return a value") -- die Schleife
    // endet in der Praxis stets vorher am Kartenrand (max. `width+height`
    // Schritte koennen die Karte nie verlassen).
    Int max_steps = map_data->width + map_data->height;
    if (maximum_range > 0) {
        max_steps = mini(max_steps, maximum_range);
    }
    for (Int _i = 0, i_end = max_steps; _i < i_end; ++_i) {
        position += direction;
        result->checked_cells.append(position);
        result->distance += 1;
        if (!map_data->is_inside(position)) {
            result->in_range = false;
            result->clear = false;
            return result;
        }
        Ref<CombatActorState> blocking_enemy = _find_enemy_at(combat_state, position);
        if (blocking_enemy != nullptr) {
            result->clear = true;
            result->target_position = position;
            result->blocking_actor_id = blocking_enemy->actor_instance_id;
            return result;
        }
        if (!pierces_terrain && blocking_tile_ids.has(map_data->get_tile(position))) {
            result->clear = false;
            result->blocking_position = position;
            result->blocking_tile_id = map_data->get_tile(position);
            return result;
        }
    }
    // Ohne `maximum_range` unerreichbar (siehe max_steps oben) -- mit ihm
    // der Regelfall: die Bahn ist zu Ende, ohne ein Ziel getroffen zu haben.
    result->in_range = false;
    result->clear = false;
    return result;
}

// Gegner-Geschossbahn (Distanzangriff, siehe
// docs/combat_message_flow_analysis.md Abschnitt 10, Z. 178-182). Bewusst
// eine EIGENE Methode statt eines weiteren Parameters an check(): das
// Original wertet die Gegnerbahn nach anderen Regeln aus als die
// Spielerbahn, und die bestehende Spielerlogik soll davon unberuehrt
// bleiben. Die drei Unterschiede:
//
// 1. **Richtung**: `DX=SGN(DX):DY=SGN(DY)` (Z. 178) -- die Bahn laeuft auch
//    diagonal, waehrend die Spielerbahn (Z. 116) auf eine Kardinalrichtung
//    festgelegt ist.
// 2. **Andere Gegner blockieren nicht**: Z. 181 stoppt nur bei den
//    Zeichencodes 24/25/>=70, waehrend Monstergrafiken (32-69) die Bahn
//    passieren lassen. Die Spielerbahn stoppt dagegen am ersten Akteur.
// 3. **Ziel** ist immer der Spieler (Z. 180: `HQ=27ORHQ=26`, also der
//    Spieler in normalem oder betaeubtem Zustand).
//
// Die Terrainblockade liest dieselbe datengetriebene Quelle wie check(),
// nur mit dem Gegner-Schluessel (`blocks_enemy_projectile`) -- Tile 5
// blockiert dadurch korrekt NUR die Spielerbahn (Z. 117 vs. Z. 181).
//
// `clear` ist true, wenn die Bahn die Spielerposition erreicht.
Ref<LineOfSightResult> CombatLineOfSightService::check_enemy_projectile(Ref<CombatState> combat_state, Ref<CombatActorState> enemy) {
    Ref<LineOfSightResult> result = make<LineOfSightResult>();
    if (combat_state == nullptr || combat_state->map_data == nullptr || combat_state->player_actor == nullptr) {
        result->errors.append("no_map"_s);
        result->in_range = false;
        return result;
    }
    result->source_position = enemy->position;
    Vector2i target = combat_state->player_actor->position;
    Vector2i direction = Vector2i(signi(target.x - enemy->position.x), signi(target.y - enemy->position.y));
    if (direction == Vector2i::ZERO) {
        result->errors.append("no_direction"_s);
        result->in_range = false;
        return result;
    }
    Ref<CombatMapData> map_data = combat_state->map_data;
    Vector2i position = enemy->position;
    TypedArray<Int> blocking_tile_ids = CombatTilesetBuilder::get_projectile_blocking_tile_ids(false);
    Int max_steps = map_data->width + map_data->height;
    for (Int _i = 0, i_end = max_steps; _i < i_end; ++_i) {
        position += direction;
        result->checked_cells.append(position);
        result->distance += 1;
        // Z. 179: verlaesst die Bahn das Kampffeld, verpufft sie wirkungslos.
        if (!map_data->is_inside(position)) {
            result->in_range = false;
            result->clear = false;
            result->checked_cells.remove_at(result->checked_cells.size() - 1);
            return result;
        }
        // Z. 180: der Spieler ist das einzige gueltige Ziel -- geprueft VOR der
        // Terrainblockade, damit ein Spieler auf unwegsamem Gelaende (z. B. im
        // Wasser stehend) trotzdem getroffen werden kann.
        if (position == target) {
            result->clear = true;
            result->target_position = position;
            return result;
        }
        if (blocking_tile_ids.has(map_data->get_tile(position))) {
            result->clear = false;
            result->blocking_position = position;
            result->blocking_tile_id = map_data->get_tile(position);
            return result;
        }
    }
    result->in_range = false;
    result->clear = false;
    return result;
}

Ref<CombatActorState> CombatLineOfSightService::_find_enemy_at(Ref<CombatState> combat_state, Vector2i position) {
    for (Ref<CombatActorState> enemy : combat_state->enemy_actors) {
        if (enemy->position == position) {
            return enemy;
        }
    }
    return nullptr;
}

static const ClassBinder<CombatLineOfSightService> binder_CombatLineOfSightService(
    "CombatLineOfSightService", "res://scripts/combat/combat_line_of_sight_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
