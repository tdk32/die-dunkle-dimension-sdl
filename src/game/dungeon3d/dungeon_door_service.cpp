#include "game/dungeon3d/dungeon_door_service.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/dungeon3d/dungeon_turn_result.h"

namespace ddd {

const TypedArray<String>& DungeonDoorService::MSG_FOUND_SECRET_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU FINDEST EINEN"_s, "GEHEIMGANG!"_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU FINDEST EINE"_s, "MAGISCHE TÜR!"_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DU TRÄGST DIE"_s, "MAG. RÜSTUNG"_s, "AUS DRACHEN-"_s, "SCHUPPEN. DIE"_s, "TÜR REAGIERT AUF"_s, "DIE ANGEBLICHE"_s,
         "ANNÄHERUNG DES"_s, "RIESENLINDWURMS."_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"ES ERSCHEINT"_s, "EIN SCHLÜSSEL-"_s, "LOCH IN FORM"_s, "EINER DRACHEN-"_s, "KRALLE."_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_NOTHING_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU FINDEST"_s, "NICHTS."_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU FINDEST EINE"_s, "SCHWERE HOLZTÜR!"_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES() {
    static const TypedArray<String> value = array_of<String>({"OB SIE WOHL VER-"_s, "SCHLOSSEN IST?"_s});
    return value;
}

const TypedArray<String>& DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_2_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"NEIN, EIN DRUCK"_s, "AUF DIE KLINKE,"_s, "UND DIE TÜR"_s, "SCHWINGT AUF..."_s});
    return value;
}

// `has_light` entspricht Original-Zeile 6012 ("Zielzelle = 5 UND Licht
// aktiv"). KORREKTUR (per direkter Analyse von ddd.twnm.prg Zeile
// 6200-6220, widerspricht der vorherigen Annahme in Analysedokument
// Abschnitt 2.3, Punkt 2): `T=1` (Passierschein) wird bei Zeile 6204
// IMMER gesetzt, sobald der Torbogen gezeichnet ist -- noch VOR der
// Ruestungspruefung bei Zeile 6206. Ohne die magische Ruestung (RS<6)
// springt Zeile 6206 direkt zurueck zur Hauptschleife (`GOTO100`), OHNE
// `T` je zurueckzusetzen -- der Passierschein bleibt also gesetzt. NUR
// wenn die Ruestung getragen wird (RS>=6), laeuft die Flavourtext-
// Sequenz bis Zeile 6220 durch, die dort explizit `T=.` (T=0) setzt --
// die Ruestung deaktiviert den Passierschein also wieder, statt ihn zu
// gewaehren (vermutlich ein Original-Bug, aber originalgetreu
// uebernommen statt "korrigiert", siehe Projektkonvention). Das
// eigentliche dauerhafte Oeffnen (Kartenaenderung) erfolgt weiterhin nur
// ueber BENUTZE DRAC/KRAL (siehe dungeon_item_use_service.gd) -- hier
// geht es nur um den EINMALIGEN Passierschein fuer den naechsten Schritt.
// `dungeon_id` waehlt den Tile-5-Fundtext (siehe KROLOC_DUNGEON_ID oben) --
// leer/unbekannt faellt auf die Schatzhoehlen-Texte zurueck (bestehendes
// Verhalten bleibt fuer Aufrufer ohne dieses Argument unveraendert).
// `sound_event_ids` nimmt die Klaenge des Suchergebnisses auf, in der
// Reihenfolge des Originals. Ein Ausgabeparameter statt einer geaenderten
// Rueckgabe, damit die vorhandenen Aufrufer und Tests unveraendert bleiben --
// wer keinen uebergibt, bekommt wie bisher nur die Meldungen.
// `message_color_indices` wird gefuellt wie `sound_event_ids`: der Aufrufer
// reicht das Woerterbuch herein, der Dienst traegt je Meldung den
// Farbindex ein (Abweichung Nr. 243.7).
//
// Die Farben stehen alle in **einer** Zeile des Originals und werden von den
// folgenden geerbt -- keine der Folgezeilen ist Sprungziel, der Fluss ist
// also geradlinig (gegengeprueft mit `grep -oE "(GOTO|GOSUB|THEN) ?<nr>"`):
//
//     6000  SYS5681:PRINT"{9E}DU FINDEST";     gelb, gilt bis Z. 6090
//     6207  SYS5681:PRINT"{9F}DU TRÄGST DIE"   cyan, gilt bis Z. 6212
//
// `MSG_SEARCHING` bleibt ohne Eintrag: Z. 6000 druckt `"SUCHEN";` **vor**
// dem Farbbyte, das Wort erbt also das `{05}` des Schleifenkopfs Z. 106.
TypedArray<String> DungeonDoorService::search(
    Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, bool has_light, String dungeon_id,
    TypedArray<String> sound_event_ids, Dictionary message_color_indices, TypedArray<Int> key_pause_before_message,
    TypedArray<Dictionary> stages) {
    TypedArray<String> messages = array_of<String>({MSG_SEARCHING});
    if (level == nullptr || state == nullptr) {
        DungeonTurnResult::append_coloured(messages, message_color_indices, MSG_NOTHING_LINES(), DungeonTurnResult::COLOR_YELLOW);
        return messages;
    }
    Int target_row = state->row + DungeonRuntimeState::row_offset(state->facing);
    Int target_col = state->col + DungeonRuntimeState::col_offset(state->facing);
    Int target_tile = level->get_tile_code(target_row, target_col);
    if (target_tile == DungeonCellData::DOOR) {
        DungeonTurnResult::append_coloured(messages, message_color_indices, MSG_FOUND_SECRET_LINES(), DungeonTurnResult::COLOR_YELLOW);
        // Z. 6022: `IFH=1THENGOSUB30050:T=1` -- der Klang steht hinter dem
        // Text und vor dem Passierschein.
        sound_event_ids.append(SOUND_SECRET_PASSAGE);
        state->door_pass_flag = true;
        // Z. 6022 trennt beides: `T=1` gilt immer, der Bogen nur bei Licht
        // (`IFFTHENGOSUB6100`). Nr. 300.
        state->door_arch_state = has_light ? DungeonStampRenderer::ARCH_CLOSED : DungeonStampRenderer::ARCH_NONE;
        return messages;
    }
    if (target_tile == DungeonCellData::LOCKED && has_light) {
        // Z. 6206: neun Anschlaege begleiten den Aufbau des Torbogens, in
        // BEIDEN Dungeons und noch vor der Ruestungspruefung.
        for (Int repeat = 0; repeat < MAGIC_DOOR_FOUND_REPEATS; ++repeat) {
            sound_event_ids.append(SOUND_MAGIC_DOOR_FOUND);
        }
        // Z. 6200-6204 zeichnen den breiten Torbogen, in BEIDEN Dungeons und
        // vor jeder weiteren Pruefung -- der Bogen haengt also am FUND, nicht
        // am Passierschein (Nr. 300).
        state->door_arch_state = DungeonStampRenderer::ARCH_CLOSED;
        if (dungeon_id == KROLOC_DUNGEON_ID) {
            // Original Zeile 6204: T=1 wird hier IMMER gesetzt (vor der
            // Ruestungspruefung) -- anders als bei M oeffnet sich die
            // Kroloc-Tuer bereits durch das Suchen selbst, kein separates
            // BENUTZE-Wort noetig (siehe Abschnitt 7.1 der Inventaranalyse).
            state->door_pass_flag = true;
            DungeonTurnResult::append_coloured(
                messages, message_color_indices, MSG_FOUND_HEAVY_DOOR_LINES(), DungeonTurnResult::COLOR_YELLOW);
            stages.append(DungeonTurnResult::make_stage(messages.size(), MAGIC_DOOR_FOUND_REPEATS, DungeonStampRenderer::ARCH_CLOSED));
            if (character != nullptr && character->equipped_armor_id == MAGIC_ARMOR_ID) {
                // Nr. 325: Z. 6207 `SYS5681:SYS5681` -- eine Leerzeile vor
                // dem ersten Satz.
                messages.append(BLANK_LINE);
                DungeonTurnResult::append_coloured(
                    messages, message_color_indices, MSG_KROLOC_ARMOR_REACTION_1_LINES(), DungeonTurnResult::COLOR_CYAN);
                // Nr. 325: Z. 6208 `GOSUB6230` -- die Wartemarke auf
                // Spalte 15 (bleibt nach der Taste als Leerzeile stehen);
                // 6230 endet auf `SYS5681`, Z. 6211 beginnt mit `SYS5681`,
                // also noch eine Leerzeile vor `NEIN, EIN DRUCK`.
                key_pause_before_message.append(messages.size());
                messages.append(BLANK_LINE);
                // Z. 6210: der Klang steht ZWISCHEN den beiden Saetzen, nach
                // dem Wartepunkt aus Z. 6208.
                sound_event_ids.append(SOUND_KROLOC_DOOR_OPENS);
                stages.append(DungeonTurnResult::make_stage(messages.size(), 1, DungeonStampRenderer::ARCH_OPENED));
                // **Nr. 300, zweiter Teil:** Z. 6210 loescht mit
                // `SPC(8)"        "` in neun Zeilen die MITTE des Bogens --
                // der Rahmen bleibt, die Zierzeichen verschwinden. Am
                // 2026-09-12 in Burg Kroloc gemessen; der Port zeichnete dort
                // weiter den geschlossenen Bogen.
                state->door_arch_state = DungeonStampRenderer::ARCH_OPENED;
                DungeonTurnResult::append_coloured(
                    messages, message_color_indices, MSG_KROLOC_ARMOR_REACTION_2_LINES(), DungeonTurnResult::COLOR_CYAN);
            }
            return messages;
        }
        DungeonTurnResult::append_coloured(messages, message_color_indices, MSG_FOUND_MAGIC_DOOR_LINES(), DungeonTurnResult::COLOR_YELLOW);
        stages.append(DungeonTurnResult::make_stage(messages.size(), MAGIC_DOOR_FOUND_REPEATS, DungeonStampRenderer::ARCH_CLOSED));
        if (character != nullptr && character->equipped_armor_id == MAGIC_ARMOR_ID) {
            // Nr. 325: Z. 6207 `SYS5681:SYS5681` -- Leerzeile vor `DU TRÄGST`.
            messages.append(BLANK_LINE);
            DungeonTurnResult::append_coloured(
                messages, message_color_indices, MSG_MAGIC_ARMOR_REACTION_1_LINES(), DungeonTurnResult::COLOR_CYAN);
            // Nr. 325: Z. 6210 `GOSUB6230:PRINT"{9F}ES ERSCHEINT"` -- die
            // Wartemarke; danach druckt Z. 6210 ohne eigenes `SYS5681` in die
            // offene Zeile aus 6230, die geraeumte Marke ist die einzige
            // Leerzeile.
            key_pause_before_message.append(messages.size());
            DungeonTurnResult::append_coloured(
                messages, message_color_indices, MSG_MAGIC_ARMOR_REACTION_2_LINES(), DungeonTurnResult::COLOR_CYAN);
            // Z. 6220: hier steht der Klang HINTER dem letzten Satz, zusammen
            // mit dem Schluesselloch (`POKE1598,163`).
            sound_event_ids.append(SOUND_TREASURE_CAVE_DOOR_OPENS);
            stages.append(DungeonTurnResult::make_stage(messages.size(), 1, DungeonStampRenderer::ARCH_KEYHOLE));
            // **Nr. 300, der gemessene Teil:** das vierte Zeichen erscheint
            // genau hier -- `$A3` in Bildschirmzeile 14, Spalte 14, direkt
            // unter dem `$A4` aus Z. 6206. Der Bogen bleibt stehen, obwohl
            // Z. 6220 den Passierschein (`T=.`) zuruecknimmt; bis zum
            // 2026-09-12 zeichnete der Port in genau diesem Fall nichts.
            state->door_arch_state = DungeonStampRenderer::ARCH_KEYHOLE;
            // Z. 6220 `T=.`: auch ein schon offener Passierschein verfaellt (Nr. 460).
            state->door_pass_flag = false;
        } else {
            state->door_pass_flag = true;
        }
        return messages;
    }
    DungeonTurnResult::append_coloured(messages, message_color_indices, MSG_NOTHING_LINES(), DungeonTurnResult::COLOR_YELLOW);
    return messages;
}

static const ClassBinder<DungeonDoorService> binder_DungeonDoorService(
    "DungeonDoorService", "res://scripts/dungeon3d/dungeon_door_service.gd", [](ClassInfo& c) {
        c.constant("MSG_SEARCHING", [] { return Variant(DungeonDoorService::MSG_SEARCHING); });
        c.constant("MSG_FOUND_PREFIX", [] { return Variant(DungeonDoorService::MSG_FOUND_PREFIX); });
        c.constant("MSG_FOUND_SECRET_LINES", [] { return Variant(DungeonDoorService::MSG_FOUND_SECRET_LINES()); });
        c.constant("MSG_FOUND_MAGIC_DOOR_LINES", [] { return Variant(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()); });
        c.constant("MSG_MAGIC_ARMOR_REACTION_1_LINES", [] { return Variant(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES()); });
        c.constant("MSG_MAGIC_ARMOR_REACTION_2_LINES", [] { return Variant(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES()); });
        c.constant("MSG_NOTHING_LINES", [] { return Variant(DungeonDoorService::MSG_NOTHING_LINES()); });
        c.constant("MSG_NOTHING", [] { return Variant(DungeonDoorService::MSG_NOTHING); });
        c.constant("MSG_FOUND_HEAVY_DOOR_LINES", [] { return Variant(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()); });
        c.constant("MSG_KROLOC_ARMOR_REACTION_1_LINES", [] { return Variant(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES()); });
        c.constant("MSG_KROLOC_ARMOR_REACTION_2_LINES", [] { return Variant(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_2_LINES()); });
    });

}  // namespace ddd
