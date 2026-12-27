#include "game/combat/enemy_group_composition_service.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/combat/enemy_group_composition.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

const Dictionary& EnemyGroupCompositionService::WATER_DISPLAY_NAME_OVERRIDES() {
    static const Dictionary value = dict({{WATER_MEMBER_INDEX, "PIRAT"_s}});
    return value;
}

// Z. 504 `MZ=INT(SQR(SU)*1.74*RND(TI))`, geliefert als **Anzahl** (`MZ+1`):
// jede Folgeschleife des Originals laeuft `FORI=0TOMZ`, die Gruppe hat also
// ein Mitglied mehr als der gewuerfelte Hoechstindex. `MZ=0` (ein Gegner) ist
// regulaer.
Int EnemyGroupCompositionService::roll_group_size(Int player_level, Ref<RandomNumberGenerator> rng) {
    if (rng == nullptr) {
        return 1;
    }
    Int mz = Int(sqrtf(double(maxi(player_level, 0))) * GROUP_SIZE_FACTOR * rng->randf());
    return clampi(mz + 1, 1, MAX_GROUP_SLOTS);
}

// Der im Original an `GOSUB504` uebergebene Hoechstindex `MZ` zu einer
// Gruppengroesse. Nur die Goldformel braucht ihn in dieser Form
// (Z. 70 `1+FNR(20+SU*(1+MZ/16))`), siehe LootRollService.roll_combat_loot().
Int EnemyGroupCompositionService::group_size_to_original_mz(Int group_size) {
    return maxi(group_size, 1) - 1;
}

// Setzt eine Gruppe der Groesse `group_size` zusammen.
//
// `primary_index`  -- Leittyp `K`, Kampfwerttabellenindex 0-37. Im Original das
//                     Kartentile minus 32 (Z. 57) bzw. der festgesetzte Wert
//                     der drei terraingebundenen Sonderbegegnungen.
// `world_terrain_id` -- Original `L` (Z. 58 `L=PEEK(892)`), das
//                     WELTKARTEN-Terrain am Kampfort, nicht die Kampfkarten-
//                     variante. Nur fuer den Bruecken-Sonderfall gebraucht.
// `top_left_tile_id` -- Original `PEEK(832)`, Zelle (0,0) des 11x11-Kampf-
//                     rasters. Nur gebraucht, wenn der Leittyp ein Flieger
//                     ist (Z. 512).
Ref<EnemyGroupComposition> EnemyGroupCompositionService::compose(
    Int primary_index, Int group_size, Int player_level, Int world_terrain_id, Int top_left_tile_id, Ref<RandomNumberGenerator> rng) {
    Ref<EnemyGroupComposition> result = make<EnemyGroupComposition>();
    Int count = clampi(group_size, 1, MAX_GROUP_SLOTS);
    if (rng == nullptr) {
        result->errors.append("Kein RNG -- Gruppenzusammensetzung nicht moeglich."_s);
        return _fill_uniform(result, MODE_UNIFORM_UNKNOWN_PRIMARY, primary_index, count);
    }
    // Z. 504: Bruecke + TROLL -- der einzige belegte Fall einer garantiert
    // homogenen Gruppe.
    if (world_terrain_id == WorldTileTypes::Id::TERRAIN_BRIDGE && primary_index == BRIDGE_UNIFORM_PRIMARY_INDEX) {
        return _fill_uniform(result, MODE_BRIDGE_UNIFORM, BRIDGE_UNIFORM_PRIMARY_INDEX, count);
    }
    // Z. 505-507: Wasserbegegnung, Wurf je Mitglied.
    if (primary_index == WATER_PRIMARY_INDEX) {
        result->mode = MODE_WATER;
        for (Int _i = 0, i_end = count; _i < i_end; ++_i) {
            Int member_index = WATER_MEMBER_INDEX;
            if (player_level >= WATER_WIZARD_MINIMUM_LEVEL) {
                double roll = rng->randf();
                result->source_rolls.append(roll);
                if (roll < WATER_WIZARD_CHANCE) {
                    member_index = WATER_WIZARD_INDEX;
                }
            }
            result->member_indices.append(member_index);
        }
        result->primary_member_count = result->count_of(WATER_MEMBER_INDEX);
        return result;
    }
    // `primary_index < 0` bedeutet "kein Tabellenindex belegt" und ist ein
    // regulaerer Zustand (Debug-Platzhalter, Dungeon-Indexraum) -- nicht per
    // get_stats_by_index() nachfragen, das meldet eine unbekannte ID zu Recht
    // als Fehler.
    Dictionary primary_stats;
    if (primary_index >= 0) {
        primary_stats = CombatEnemyStats::get_stats_by_index(primary_index);
    }
    if (primary_stats.is_empty()) {
        result->errors.append("Leittyp %d hat keinen Eintrag in der 38er-Kampfwerttabelle -- keine Mischung moeglich."_s % primary_index);
        return _fill_uniform(result, MODE_UNIFORM_UNKNOWN_PRIMARY, primary_index, count);
    }
    // Z. 508: Aufteilung. `MZ` ist der 0-basierte Hoechstindex, deshalb
    // count - 1.
    result->mode = MODE_GENERAL;
    Int mz = count - 1;
    double split_roll = rng->randf();
    result->source_rolls.append(split_roll);
    Int j = Int(double(mz) / (1.0 + split_roll));
    j = clampi(j, 0, mz);
    result->primary_member_count = j + 1;
    for (Int _i = 0, i_end = result->primary_member_count; _i < i_end; ++_i) {
        result->member_indices.append(primary_index);
    }
    // Z. 508 `IFMZ-J=.THENRETURN` -- greift praktisch nur bei MZ=0, siehe
    // Analyse Abschnitt 3.3.
    if (mz - j == 0) {
        return result;
    }
    Int required_movement = _required_filler_movement(primary_stats, top_left_tile_id);
    Int required_category = to_int(primary_stats.get("category"_s, 1));
    // Die Kampfwerttabelle einmal je Zusammensetzung laden, nicht je Wurf --
    // CombatEnemyStats cachet bewusst nicht (siehe dortige Klassendoku), und
    // die Ablehnungsstichprobe zieht pro Platz mehrfach.
    Array table = CombatEnemyStats::load_data().get("enemies"_s, Array()).to<Array>();
    for (Int _i = j + 1, i_end = mz + 1; _i < i_end; ++_i) {
        result->member_indices.append(_draw_filler(primary_index, required_category, required_movement, player_level, table, rng, result));
    }
    return result;
}

// Anzeigename eines Mitglieds. Weicht nur im Wasserkampf vom Tabellennamen ab
// (Z. 506 `M$(34)="PIRAT"`, Z. 150/157 setzen zurueck) -- deshalb haengt die
// Ueberschreibung an der Betriebsart, nicht an den Katalogdaten.
String EnemyGroupCompositionService::display_name_for(Ref<EnemyGroupComposition> composition, Int member_index, String table_name) {
    if (composition != nullptr && composition->mode == MODE_WATER) {
        if (WATER_DISPLAY_NAME_OVERRIDES().has(member_index)) {
            return WATER_DISPLAY_NAME_OVERRIDES()[member_index].to<String>();
        }
    }
    return table_name;
}

// Z. 512 `Z1=PEEK(50938+M(0)):IFZ1=2THENZ1=1:IFPEEK(832)>2THENZ1=0`.
// Bewegungsart, die ein beigemischter NICHT-Flieger treffen muss. Ist der
// Leittyp selbst ein Flieger, wird er auf die Umgebung abgebildet: Wasser,
// ausser Zelle (0,0) des Kampffeldes ist Land.
Int EnemyGroupCompositionService::_required_filler_movement(Dictionary primary_stats, Int top_left_tile_id) {
    Int primary_movement = to_int(primary_stats.get("movement_type"_s, WorldEnemyData::MovementType::WALK));
    if (primary_movement != WorldEnemyData::MovementType::FLY) {
        return primary_movement;
    }
    if (top_left_tile_id > WATER_TILE_MAXIMUM) {
        return WorldEnemyData::MovementType::WALK;
    }
    return WorldEnemyData::MovementType::SWIM;
}

// Z. 510-513: Ablehnungsstichprobe. `INT(38*RND(TI))` ist gleichverteilt ueber
// 0..37 -- es gibt keine Gewichtung je Gegnerart und keine Duplikatspruefung
// (Analyse Abschnitt 10).
Int EnemyGroupCompositionService::_draw_filler(
    Int primary_index, Int required_category, Int required_movement, Int player_level, Array table, Ref<RandomNumberGenerator> rng,
    Ref<EnemyGroupComposition> result) {
    for (Int _attempt = 0; _attempt < FILLER_DRAW_LIMIT; ++_attempt) {
        Int candidate = rng->randi_range(0, maxi(table.size(), 1) - 1);
        result->source_rolls.append(candidate);
        // Z. 511: Index 2 nie als Mitglied.
        if (candidate == EXCLUDED_FILLER_INDEX) {
            continue;
        }
        Dictionary stats = _table_entry(table, candidate);
        if (stats.is_empty()) {
            continue;
        }
        // Z. 510: Mindeststufe und Kategorie.
        if (to_int(stats.get("minimum_level"_s, 1)) > player_level) {
            continue;
        }
        if (to_int(stats.get("category"_s, 1)) != required_category) {
            continue;
        }
        // Z. 513: Flieger immer erlaubt, sonst muss die Bewegungsart passen.
        Int movement = to_int(stats.get("movement_type"_s, WorldEnemyData::MovementType::WALK));
        if (movement != WorldEnemyData::MovementType::FLY && movement != required_movement) {
            continue;
        }
        return candidate;
    }
    result->fallback_member_count += 1;
    return primary_index;
}

Ref<EnemyGroupComposition> EnemyGroupCompositionService::_fill_uniform(
    Ref<EnemyGroupComposition> result, String mode, Int member_index, Int count) {
    result->mode = mode;
    for (Int _i = 0, i_end = count; _i < i_end; ++_i) {
        result->member_indices.append(member_index);
    }
    result->primary_member_count = count;
    return result;
}

// Nachschlagen im bereits geladenen Tabellenabbild (siehe compose()).
Dictionary EnemyGroupCompositionService::_table_entry(Array table, Int index) {
    for (Variant entry : table) {
        if (to_int(invoke(entry, "get"_s, "index"_s, -1)) == index) {
            return entry.to<Dictionary>();
        }
    }
    return Dictionary();
}

static const ClassBinder<EnemyGroupCompositionService> binder_EnemyGroupCompositionService(
    "EnemyGroupCompositionService", "res://scripts/combat/enemy_group_composition_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
