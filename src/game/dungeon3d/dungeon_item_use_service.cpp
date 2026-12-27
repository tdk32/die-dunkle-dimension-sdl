#include "game/dungeon3d/dungeon_item_use_service.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/quests/quest_item_state.h"

namespace ddd {

const TypedArray<String>& DungeonItemUseService::MSG_DOOR_OPENS_LINES() {
    static const TypedArray<String> value = array_of<String>({"DIE TÜR ÖFFNET"_s, "SICH!"_s});
    return value;
}

const TypedArray<String>& DungeonItemUseService::MSG_PLAYS_TONE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SPIELST EINEN"_s, "TON AN."_s});
    return value;
}

const TypedArray<String>& DungeonItemUseService::MSG_SHARD_REACTS_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER SPLITTER"_s, "REAGIERT!"_s});
    return value;
}

const TypedArray<String>& DungeonItemUseService::MSG_SHARD_TAKEN_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU NIMMST DEN"_s, "SPLITTER!"_s});
    return value;
}

const TypedArray<String>& DungeonItemUseService::MSG_SHARD_DESCENDS_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER SCHWEBT"_s, "HERAB!"_s});
    return value;
}

// Z. 5320 `GETU$:IFU$<"A"ORU$>"Z"GOTO5320` -- der BENUTZE-Prompt nimmt
// ausschliesslich Buchstaben an und verwirft alles andere kommentarlos,
// `CHR$(20)` eingeschlossen. Es gibt hier also KEINE Ruecktaste: was steht,
// steht. Die fast gleich aussehende Stadtabfrage `GOSUB900` hat dafuer eine
// eigene Zeile (Z. 912 `IFU$=CHR$(20)ANDZ>0THENZ=Z-1:N$=LEFT$(N$,Z)`) --
// eine der Stellen, an denen dieselbe Taste in zwei Treibern Verschiedenes
// bedeutet. Der Port hatte die Stadtfassung bis 2026-08-16 auch im Dungeon.
bool DungeonItemUseService::accepts_letter_key(Int keycode) {
    return keycode >= KEY_A && keycode <= KEY_Z;
}

// Rueckgabe: Nachrichtenliste. Ob dabei ein Questgegenstand vergeben
// wurde, ermittelt der Aufrufer (DungeonTurnProcessor) ueber einen
// Vorher/Nachher-Vergleich von `quest_item_state` -- kein Out-Parameter
// noetig, da `QuestItemState.grant_quest_item()` ohnehin idempotent und
// synchron ist.
// `sound_event_ids` nimmt die Klaenge auf (Ausgabeparameter, damit
// bestehende Aufrufer und Tests unveraendert bleiben).
// `character` wird nur fuer die Ruestungsbedingung der Tuer gebraucht
// (Z. 5405 der G64) und ist deshalb der letzte, vorbelegte Parameter --
// bestehende Aufrufer und Tests bleiben unveraendert. Ohne Charakter
// entfaellt die Bedingung.
TypedArray<String> DungeonItemUseService::use_word(
    Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<QuestItemState> quest_item_state, String keyword,
    TypedArray<String> sound_event_ids, Ref<CharacterData> character, Dictionary message_color_indices) {
    String normalized = keyword.strip_edges().to_upper();
    if (normalized == "DRAC"_s || normalized == "KRAL"_s) {
        return _use_dragon_claw(level, state, quest_item_state, sound_event_ids, character, message_color_indices);
    }
    if (normalized == "FLOE"_s || normalized == "GLAS"_s) {
        return _use_glass_flute(level, state, quest_item_state, sound_event_ids, message_color_indices);
    }
    return _not_now(message_color_indices);
}

// Z. 5400 `IFPEEK(49358)=.GOTO5370` -- ohne Drachenklaue "HAST DU NICHT!".
//
// Z. 5405 der G64 stellt eine zweite Bedingung davor:
//
//   GD   5405 IFPEEK(P+A(A))<>5GOTO5360
//   G64  5405 IFRS<6ORPEEK(P+A(A))<>5GOTO5360
//
// `RS` ist der Index der angelegten Ruestung (`twna` Z. 254 `RS=J`), und
// Index 6 ist die MAG. RUESTUNG -- genau die, deren eigener Text sagt, sie
// "VERMAG DEM FEUER EINES RIESENLINDWURMS EINIGERMASSEN ZU WIDERSTEHEN"
// (`twnh` Z. 1176-1178). Hinter dieser Tuer liegt der Riesenlindwurm. Die
// spaetere Auflage laesst also niemanden mehr ungeruestet hinein; die
// Absage ist dieselbe wie bei der falschen Zelle ("NICHT JETZT", Z. 5360).
// Uebernommen am 2026-08-23, Abweichung Nr. 173.
//
// Dieselbe Bedingung steht in der REFERENZAUFLAGE schon vor dem
// Drachenlager: `twnn` Z. 5330 `IFRS=6GOTO5340` wirft ungeruestet zurueck
// ("DIE RUESTUNG, DIE / DU TRAEGST, KANN / DICH NICHT DAGEGEN
// SCHUETZEN"). Die G64 zieht die Regel also nur an die zweite Tuer nach,
// hinter der derselbe Gegner wartet -- deshalb auch dieselbe Konstante
// wie dort (`DungeonDoorService.MAGIC_ARMOR_ID`).
TypedArray<String> DungeonItemUseService::_use_dragon_claw(
    Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<QuestItemState> quest_item_state, TypedArray<String> sound_event_ids,
    Ref<CharacterData> character, Dictionary message_color_indices) {
    if (quest_item_state == nullptr || !quest_item_state->has_quest_item(DRAGON_CLAW_ITEM)) {
        return _dont_have(message_color_indices);
    }
    if (level == nullptr || state == nullptr) {
        return _not_now(message_color_indices);
    }
    if (character != nullptr && character->equipped_armor_id < DungeonDoorService::MAGIC_ARMOR_ID) {
        return _not_now(message_color_indices);
    }
    Int target_row = state->row + DungeonRuntimeState::row_offset(state->facing);
    Int target_col = state->col + DungeonRuntimeState::col_offset(state->facing);
    if (level->get_tile_code(target_row, target_col) != DungeonCellData::LOCKED) {
        return _not_now(message_color_indices);
    }
    state->door_pass_flag = true;
    // Z. 5420 `JJ=1` -- die EINZIGE Stelle, die `JJ` setzt.
    state->door_pass_from_claw = true;
    // Z. 5410: der Klang steht VOR "DIE TÜR ÖFFNET SICH!" (Z. 5420).
    sound_event_ids.append(SOUND_DOOR_OPENS);
    TypedArray<String> opened;
    DungeonTurnResult::append_coloured(opened, message_color_indices, MSG_DOOR_OPENS_LINES(), DungeonTurnResult::COLOR_CYAN);
    return opened;
}

TypedArray<String> DungeonItemUseService::_use_glass_flute(
    Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<QuestItemState> quest_item_state, TypedArray<String> sound_event_ids,
    Dictionary message_color_indices) {
    if (quest_item_state == nullptr || !quest_item_state->has_quest_item(GLASS_FLUTE_ITEM)) {
        return _dont_have(message_color_indices);
    }
    if (level == nullptr || state == nullptr) {
        return _not_now(message_color_indices);
    }
    if (level->get_tile_code(state->row, state->col) != DungeonCellData::LOCKED) {
        return _not_now(message_color_indices);
    }
    if (quest_item_state->has_quest_item(CRYSTAL_SHARD_ITEM)) {
        return _not_now(message_color_indices);
    }
    quest_item_state->grant_quest_item(CRYSTAL_SHARD_ITEM);
    // Z. 5510-5552: drei Klaenge, jeder hinter seinem Satz. "ER SCHWEBT
    // HERAB!" (Z. 5534) ist stumm -- dort laeuft nur die Bildfolge von
    // Z. 5540/5542.
    sound_event_ids.append(SOUND_TONE_PLAYED);
    sound_event_ids.append(SOUND_SHARD_ANSWERS);
    sound_event_ids.append(SOUND_SHARD_TAKEN);
    TypedArray<String> lines = MSG_PLAYS_TONE_LINES().duplicate();
    lines.append_array(MSG_SHARD_REACTS_LINES());
    lines.append_array(MSG_SHARD_DESCENDS_LINES());
    // Nr. 325: Z. 5550 `SYS5681:SYS5681` -- Leerzeile vor `DU NIMMST DEN`.
    lines.append(""_s);
    lines.append_array(MSG_SHARD_TAKEN_LINES());
    return lines;
}

// Z. 5360 `SYS5681:PRINT"{96}NICHT JETZT{13}"` -- die Sammelabsage jedes
// BENUTZE-Zweigs, hellrot mit eigenem Farbbyte (Abweichung Nr. 243.7).
TypedArray<String> DungeonItemUseService::_not_now(Dictionary message_color_indices) {
    TypedArray<String> lines;
    DungeonTurnResult::append_coloured(lines, message_color_indices, array({MSG_NOT_NOW}), DungeonTurnResult::COLOR_LIGHT_RED);
    return lines;
}

// Z. 5370 `SYS5681:PRINT"{96}HAST DU NICHT!{13}"` -- ebenfalls hellrot, aber
// **global nicht eintragbar**: `twnj` Z. 4129 zeigt dieselbe Zeile hellgruen
// (der Kartenspieler des Kasinos, wo Z. 4128 mit `{99}` endet und Z. 4129
// ohne Sprung dahinter folgt). Deshalb der Farbkanal statt eines Eintrags in
// `IngameScreen._LINE_COLOR_OVERRIDES`.
TypedArray<String> DungeonItemUseService::_dont_have(Dictionary message_color_indices) {
    TypedArray<String> lines;
    DungeonTurnResult::append_coloured(lines, message_color_indices, array({MSG_DONT_HAVE}), DungeonTurnResult::COLOR_LIGHT_RED);
    return lines;
}

static const ClassBinder<DungeonItemUseService> binder_DungeonItemUseService(
    "DungeonItemUseService", "res://scripts/dungeon3d/dungeon_item_use_service.gd", [](ClassInfo& c) {
        c.constant("MSG_NOT_NOW", [] { return Variant(DungeonItemUseService::MSG_NOT_NOW); });
        c.constant("MSG_DONT_HAVE", [] { return Variant(DungeonItemUseService::MSG_DONT_HAVE); });
        c.constant("MSG_DOOR_OPENS_LINES", [] { return Variant(DungeonItemUseService::MSG_DOOR_OPENS_LINES()); });
        c.constant("MSG_PLAYS_TONE_LINES", [] { return Variant(DungeonItemUseService::MSG_PLAYS_TONE_LINES()); });
        c.constant("MSG_SHARD_REACTS_LINES", [] { return Variant(DungeonItemUseService::MSG_SHARD_REACTS_LINES()); });
        c.constant("MSG_SHARD_TAKEN_LINES", [] { return Variant(DungeonItemUseService::MSG_SHARD_TAKEN_LINES()); });
        c.constant("MSG_SHARD_DESCENDS_LINES", [] { return Variant(DungeonItemUseService::MSG_SHARD_DESCENDS_LINES()); });
    });

}  // namespace ddd
