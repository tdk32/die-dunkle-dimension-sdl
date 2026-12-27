#include "game/world/world_encounter_roller.h"

#include "game/character/character_data.h"
#include "game/combat/enemy_group_composition_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

void WorldEncounterRoller::_init(Ref<RandomNumberGenerator> p_rng) {
    rng = p_rng != nullptr ? p_rng : make<RandomNumberGenerator>();
}

// Prueft fuer einen Zug, ob eine der drei code-bestaetigten
// terraingebundenen Sonderbegegnungen ausloest (Analyse Abschnitt 2.1).
// Liefert null, wenn keine Begegnung ausgeloest wurde oder die Eingaben
// ungueltig sind (siehe last_warning).
//
// **KEINE Schrittbedingung.** Bis zum 2026-08-20 nahm diese Methode ein
// `movement_result` entgegen und kehrte ohne `WorldPlayer.RESULT_MOVED`
// sofort zurueck; die Begruendung lautete, Z. 9-12 folgten "im Code direkt
// auf eine erfolgreiche Bewegungsausgabe". Das ist falsch gelesen: Z. 9-12
// stehen im **Rundenkopf** hinter Z. 4, und dorthin fuehrt jedes `GOTO4` --
// also auch "WARTEN..." (Z. 34), "BLOCKIERT!" (Z. 39), "WIE BITTE..?"
// (Z. 33), Suchen (Z. 23), Zaubern (Z. 25), Inventur (Z. 26), der
// Galoppumschalter (Z. 41/42) und die Landung (Z. 55). Ein Spieler, der auf
// einem Sumpffeld wartet, wird im Original mit denselben 10 % ueberfallen
// wie einer, der gerade dorthin gelaufen ist.
//
// `PEEK(2)` ist dabei immer das Feld UNTER dem Spieler: `SYS5966` in Z. 4
// schreibt es in jedem Rundenkopf neu (siehe WorldGallopService zur selben
// Zelle).
Ref<WorldEncounterData> WorldEncounterRoller::roll(Vector2i world_position, Int terrain_id, Ref<CharacterData> character, Int travel_mode) {
    last_warning = ""_s;
    if (!WorldTileTypes::is_valid_id(terrain_id)) {
        last_warning = "Unbekannte Terrain-ID %d -- keine Begegnungspruefung moeglich."_s % terrain_id;
        return nullptr;
    }
    if (character == nullptr) {
        last_warning = "CharacterData fehlt -- keine Begegnungspruefung moeglich."_s;
        return nullptr;
    }
    TypedArray<Ref<WorldEnemyData>> candidates = _special_candidates_for(terrain_id, character->level, travel_mode);
    if (candidates.is_empty()) {
        return nullptr;
    }
    for (Ref<WorldEnemyData> enemy : candidates) {
        if (rng->randf() < enemy->encounter_weight) {
            return _build_special_encounter(enemy, world_position, terrain_id, character->level, travel_mode);
        }
    }
    return nullptr;
}

// Liefert alle terraingebundenen Sonderbegegnungs-Gegner, die fuer das
// angegebene Terrain/Stufe/Fortbewegungsmittel infrage kommen (Analyse 2.1).
TypedArray<Ref<WorldEnemyData>> WorldEncounterRoller::_special_candidates_for(Int terrain_id, Int player_level, Int travel_mode) {
    TypedArray<Ref<WorldEnemyData>> result;
    for (Ref<WorldEnemyData> enemy : WorldEnemyCatalog::build()) {
        if (!enemy->is_special_encounter_only) {
            continue;
        }
        if (!enemy->allows_terrain(terrain_id)) {
            continue;
        }
        if (!enemy->matches_level(player_level)) {
            continue;
        }
        if (!enemy->allows_travel_mode(travel_mode)) {
            continue;
        }
        result.append(enemy);
    }
    return result;
}

Ref<WorldEncounterData> WorldEncounterRoller::_build_special_encounter(
    Ref<WorldEnemyData> enemy, Vector2i world_position, Int terrain_id, Int player_level, Int travel_mode) {
    Ref<WorldEncounterData> encounter =
        make<WorldEncounterData>("encounter_%d_%d_%d"_s % array({world_position.x, world_position.y, rng->randi()}));
    encounter->enemy_original_id = enemy->original_id;
    encounter->enemy_name = enemy->name;
    encounter->enemy_count = _roll_group_size(player_level, enemy->minimum_group_size, enemy->maximum_group_size);
    encounter->terrain_id = terrain_id;
    encounter->world_position = world_position;
    encounter->player_level = player_level;
    encounter->travel_mode = travel_mode;
    encounter->is_special_encounter = WorldEnemyCatalog::is_special(enemy);
    encounter->special_encounter_type = WorldEnemyCatalog::get_special_encounter_type_for(enemy);
    encounter->source_rolls = array({enemy->encounter_weight});
    return encounter;
}

// Gruppengroesse gemaess Original Z. 504: `MZ=INT(SQR(SU)*1.74*RND(TI))`.
//
// `MZ` ist dort ein 0-BASIERTER HOECHSTINDEX -- jede Folgeschleife laeuft
// `FORI=0TOMZ`, die Gruppe hat also `MZ+1` Mitglieder (siehe
// docs/mixed_enemy_groups_analysis.md Abschnitt 2). Frueher wurde `MZ` hier
// direkt als Anzahl weitergegeben, was durchgaengig einen Gegner zu wenig
// ergab. Die Formel selbst steht in EnemyGroupCompositionService, weil sie
// im Original Teil derselben Routine ist wie die Typmischung.
Int WorldEncounterRoller::_roll_group_size(Int player_level, Int minimum_size, Int maximum_size) {
    Int count = EnemyGroupCompositionService::roll_group_size(player_level, rng);
    return clampi(count, minimum_size, maxi(minimum_size, maximum_size));
}

// Baut eine Wasserbegegnung (Original `K=2`, Z. 505-507) fuer die angegebene
// Position/Stufe/Fortbewegungsmittel.
//
// Frueher stand hier zusaetzlich ein `select_water_enemy()`, das EINE
// Gegnerart fuer die ganze Gruppe wuerfelte. Das ist entfallen: das Original
// wuerfelt je Gruppenmitglied (Z. 506), und diese Mischung macht jetzt
// EnemyGroupCompositionService beim Kampfaufbau -- der Begegnung genuegt der
// Leittyp `K=2` (PIRATENSCHIFF), siehe
// docs/mixed_enemy_groups_analysis.md Abschnitt 3.2.
//
// Ausloeser ist kein eigener Terrainwurf, sondern der Kontakt mit einem
// Kartengegner des Tabellenindex 2 (Z. 9 `IFPEEK(892)>31GOTO57`, Z. 57
// `K=PEEK(892)-32`) -- diesen Weg fahren die wandernden Weltkarten-Gegner
// ueber WorldMonsterService/WorldMapView._build_monster_encounter(). Die
// Methode hier bleibt fuer gezielte Tests und Debugaufrufe bestehen.
Ref<WorldEncounterData> WorldEncounterRoller::build_water_encounter(
    Vector2i world_position, Int terrain_id, Ref<CharacterData> character, Int travel_mode) {
    if (character == nullptr) {
        last_warning = "CharacterData fehlt -- keine Wasserbegegnung moeglich."_s;
        return nullptr;
    }
    Ref<WorldEnemyData> enemy = WorldEnemyCatalog::find_by_original_id(WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    if (enemy == nullptr) {
        last_warning = "Gegnerkatalog enthaelt keinen Wasserbegegnungs-Eintrag."_s;
        return nullptr;
    }
    return _build_special_encounter(enemy, world_position, terrain_id, character->level, travel_mode);
}

static const ClassBinder<WorldEncounterRoller> binder_WorldEncounterRoller(
    "WorldEncounterRoller", "res://scripts/world/world_encounter_roller.gd",
    [](ClassInfo& c) { c.field("rng", &WorldEncounterRoller::rng); });

}  // namespace ddd
