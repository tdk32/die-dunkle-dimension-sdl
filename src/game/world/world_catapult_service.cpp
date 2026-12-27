#include "game/world/world_catapult_service.h"

#include "game/character/character_data.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/map/map_data.h"
#include "game/map/world_tile_types.h"
#include "game/world/travel_state.h"
#include "game/world/world_catapult_result.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"

namespace ddd {

const TypedArray<Int>& WorldCatapultService::BLOCKING_TILE_IDS() {
    static const TypedArray<Int> value = array_of<Int>({WorldTileTypes::Id::TERRAIN_FOREST, WorldTileTypes::Id::TERRAIN_MOUNTAIN});
    return value;
}

// `direction` ist ein Einheitsvektor (Vector2i.UP/DOWN/LEFT/RIGHT).
// `rng` wuerfelt `FNR(20)`; Tests setzen ihn fest.
Ref<WorldCatapultResult> WorldCatapultService::fire(
    Ref<TravelState> travel_state, Ref<WorldMonsterState> monster_state, Ref<MapData> map_data, Vector2i player_position,
    Vector2i direction, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Ref<WorldCatapultResult> result = make<WorldCatapultResult>();
    // Z. 440: `IFPEEK(49157)<>4GOTO33` -- ohne Schiff gibt es kein Katapult.
    if (travel_state == nullptr || !travel_state->is_aboard_ship()) {
        result->outcome = WorldCatapultResult::Outcome::NOT_ON_A_SHIP;
        return result;
    }
    result->dexterity = character != nullptr ? character->dexterity : 0;
    if (direction == Vector2i::ZERO || map_data == nullptr) {
        return result;
    }
    // Z. 449 `POKE51221,15:GOSUB590`: der Abschuss klingt, sobald die Richtung
    // steht -- vor jedem Flugschritt und unabhaengig vom Ausgang.
    result->launch_sound_event_id = "world_catapult_fires"_s;
    Vector2i position = player_position;
    for (Int step = 0; step < RANGE_IN_FIELDS; ++step) {
        position += direction;
        result->path.append(position);
        // Z. 450: ein Gegner auf dem Feld wird geprueft, BEVOR Reichweite
        // und Gelaende zaehlen -- ein Treffer im dritten Feld gilt noch.
        Int slot_index = _slot_index_at(monster_state, position - player_position);
        if (slot_index >= 0) {
            result->roll = rng->randi_range(1, HIT_ROLL_SIDES);
            if (result->roll <= result->dexterity) {
                Ref<WorldMonsterSlot> slot = monster_state->slots[slot_index];
                result->enemy_name = _enemy_name(slot->enemy_index);
                result->slot_index = slot_index;
                result->outcome = WorldCatapultResult::Outcome::HIT;
                // Z. 453 `POKE51223,10:POKEH,23:SYS4361:GOSUB592` -- der
                // Einschlag, auf derselben Zeile wie die Trefferkachel.
                //
                // PORTVEREINFACHUNG, bewusst: im Original steht Z. 453 hinter
                // `IFHQ>31ANDFNR(20)<=GE` in Z. 450, also hinter JEDER
                // belegten Kachel mit gelungenem Wurf. Findet die
                // Slot-Schleife dort keinen Gegner, geht es ueber Z. 454
                // zurueck nach 451 -- der Einschlag hat dann trotzdem
                // geklungen. Diese Fassung wuerfelt ueberhaupt nur, wenn ein
                // Gegner auf dem Feld steht, und kann den Klang daher nur beim
                // Treffer erzeugen.
                result->impact_sound_event_id = "world_catapult_impact"_s;
                // Z. 456 `POKE49168+I,0`: der Platz wird geleert, der
                // Gegner verschwindet von der Karte.
                slot->clear();
                return result;
            }
            // Verfehlt: das Geschoss fliegt weiter. Das Gelaende UNTER dem
            // Gegner haelt es nicht auf -- in Z. 451 traegt `HQ` dann die
            // Gegnerkachel (>31), nicht den Gelaendewert.
            continue;
        }
        if (_blocks(map_data, position)) {
            return result;
        }
    }
    // Z. 451 `ABS(X)=3ORABS(Y)=3`: Reichweite erschoepft.
    return result;
}

// Z. 453: `PEEK(49188+I)`/`PEEK(49198+I)` sind die Abstaende zum Spieler,
// im Original als Byte mit Ueberlauf (`(256+X)AND255`). Der Port haelt
// denselben Wert vorzeichenbehaftet in `WorldMonsterSlot.offset`.
Int WorldCatapultService::_slot_index_at(Ref<WorldMonsterState> monster_state, Vector2i offset) {
    if (monster_state == nullptr) {
        return -1;
    }
    for (Int index = 0, index_end = monster_state->slots.size(); index < index_end; ++index) {
        Ref<WorldMonsterSlot> slot = monster_state->slots[index];
        if (slot->is_active() && slot->offset == offset) {
            return index;
        }
    }
    return -1;
}

bool WorldCatapultService::_blocks(Ref<MapData> map_data, Vector2i position) {
    // Ausserhalb der Karte gibt es keine Zelle mehr, in der das Geschoss
    // weiterfliegen koennte -- im Original kann das nicht auftreten, weil
    // das Sichtfenster am Kartenrand ohnehin endet.
    if (!map_data->is_in_bounds(position)) {
        return true;
    }
    return BLOCKING_TILE_IDS().has(map_data->get_tile_id(position));
}

// Z. 456 `PRINT""M$(J-32)`: `J` ist die Gegnerkachel, `M$` wird 0-basiert
// gelesen (Z. 472) -- der Index entspricht damit genau
// `WorldMonsterSlot.enemy_index`.
String WorldCatapultService::_enemy_name(Int enemy_index) {
    Dictionary stats = CombatEnemyStats::get_stats_by_index(enemy_index);
    return to_string(stats.get("name"_s, ""_s)).to_upper();
}

static const ClassBinder<WorldCatapultService> binder_WorldCatapultService(
    "WorldCatapultService", "res://scripts/world/world_catapult_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
