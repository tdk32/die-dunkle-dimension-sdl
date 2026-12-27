#include "game/dungeon3d/dungeon_transition_service.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

String DungeonTransitionService::_finish(TypedArray<String> lines, String outcome) {
    last_messages = lines;
    last_message = !lines.is_empty() ? lines[lines.size() - 1] : ""_s;
    return outcome;
}

// Z. 920 (Abweichungen Nr. 204 und 235): "HINAUF" oder "HINAB"?
//
// Das Original druckt "LEITER HINAB" und ueberschreibt das "B" nur dann per
// Cursor-links mit "UF", wenn die Kachel den Rohwert 3 traegt -- der
// Wortlaut haengt also allein am KACHELTYP, in beiden Dungeons gleich.
//
// Bis Nr. 235 rechnete diese Funktion `towards_exit == exit_is_upward`, weil
// der Kroloc-Erzeuger die Rohwerte 3<->4 vertauschte und "LADDER_UP" portweit
// "Richtung Ausgang" bedeutete. Diese Normalisierung ist zurueckgenommen (sie
// hatte die Leitergrafik mitgedreht, siehe DungeonStampRenderer); die Kacheln
// sind jetzt die Originalwerte, und der Wortlaut folgt ihnen direkt.
String DungeonTransitionService::_ladder_word(Int tile_code) {
    return tile_code == DungeonCellData::LADDER_UP ? MSG_UP : MSG_DOWN;
}

// Z. 900: das Aktionswort steht vor jeder Verzweigung, auch vor der Absage.
String DungeonTransitionService::_blocked() {
    return _finish(array_of<String>({MSG_CLIMB_ACTION, MSG_NOT_A_LADDER}), RESULT_NOT_A_LADDER);
}

String DungeonTransitionService::try_climb(Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state) {
    last_message = ""_s;
    last_messages = TypedArray<String>();
    if (map_data == nullptr || state == nullptr) {
        return _blocked();
    }
    Ref<DungeonLevelData> level = map_data->get_level(state->level_index);
    if (level == nullptr) {
        return _blocked();
    }
    Int current_tile = level->get_tile_code(state->row, state->col);
    if (current_tile != DungeonCellData::LADDER_UP && current_tile != DungeonCellData::LADDER_DOWN) {
        return _blocked();
    }
    // Z. 920, das eine Vorzeichen, das die beiden Dungeons unterscheidet:
    // `twnm` rechnet `P=P+144` und korrigiert bei Kachel 3 auf `P-144`,
    // `twnp` rechnet `P=P-400` und korrigiert bei Kachel 3 auf `P+400`.
    // In BEIDEN faellt die Ebenennummer Richtung Ausgang (Z. 940/950: 0 ist
    // draussen). Welche Kachel dorthin fuehrt, sagt `exit_is_upward`:
    // in der Schatzhoehle Kachel 3 ("hinauf ins Freie"), in Burg Kroloc
    // Kachel 4 ("hinab ins Freie", eine Burg liegt ueber der Erde).
    bool climbs_up = current_tile == DungeonCellData::LADDER_UP;
    Int direction = climbs_up == map_data->exit_is_upward ? -1 : 1;
    Int target_index = state->level_index + direction;
    if (target_index < 0) {
        return _exit(map_data, state, current_tile);
    }
    if (!map_data->has_level(target_index)) {
        return _blocked();
    }
    state->level_index = target_index;
    state->door_pass_flag = false;
    state->door_pass_from_claw = false;
    Ref<DungeonLevelData> target_level = map_data->get_level(target_index);
    Int target_number = target_level != nullptr ? target_level->gewoelbe_nr : target_index + 1;
    TypedArray<String> lines = array_of<String>(
        {MSG_CLIMB_ACTION, MSG_CLIMB_LEAD_IN, MSG_LADDER_PREFIX + _ladder_word(current_tile),
         MSG_TARGET_FORMAT % array({map_data->level_name_prefix, target_number})});
    return _finish(lines, RESULT_MOVED);
}

// `tile_code` ist die Kachel, auf der geklettert wurde -- sie bestimmt den
// Wortlaut auch hier (Nr. 235). In Burg Kroloc traegt die Ausgangszelle
// Rohwert 4, das Original druckt also "LEITER HINAB / NACH DRAUSSEN"
// (live bestaetigt 2026-08-28); in der Schatzhoehle fuehrt Kachel 3 hinaus
// und es heisst "HINAUF".
String DungeonTransitionService::_exit(Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Int tile_code) {
    state->level_index = map_data->exit_level_index;
    state->is_active = false;
    // Z. 950 ueberschreibt die Zielzeile aus Z. 930 per CRSR UP -- der
    // Spieler sieht "NACH GEWÖLBE 0." nie, deshalb steht hier nur der
    // Ersatztext.
    TypedArray<String> lines =
        array_of<String>({MSG_CLIMB_ACTION, MSG_CLIMB_LEAD_IN, MSG_LADDER_PREFIX + _ladder_word(tile_code), MSG_EXIT});
    return _finish(lines, RESULT_EXITED);
}

static const ClassBinder<DungeonTransitionService> binder_DungeonTransitionService(
    "DungeonTransitionService", "res://scripts/dungeon3d/dungeon_transition_service.gd", [](ClassInfo& c) {
        c.constant("MSG_NOT_A_LADDER", [] { return Variant(DungeonTransitionService::MSG_NOT_A_LADDER); });
        c.constant("MSG_UP", [] { return Variant(DungeonTransitionService::MSG_UP); });
        c.constant("MSG_DOWN", [] { return Variant(DungeonTransitionService::MSG_DOWN); });
        c.constant("MSG_CLIMB_ACTION", [] { return Variant(DungeonTransitionService::MSG_CLIMB_ACTION); });
        c.constant("MSG_CLIMB_LEAD_IN", [] { return Variant(DungeonTransitionService::MSG_CLIMB_LEAD_IN); });
        c.constant("MSG_LADDER_PREFIX", [] { return Variant(DungeonTransitionService::MSG_LADDER_PREFIX); });
        c.constant("MSG_TARGET_FORMAT", [] { return Variant(DungeonTransitionService::MSG_TARGET_FORMAT); });
        c.constant("MSG_EXIT", [] { return Variant(DungeonTransitionService::MSG_EXIT); });
    });

}  // namespace ddd
