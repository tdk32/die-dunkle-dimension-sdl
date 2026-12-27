#include "game/items/equipment_change_lines.h"

#include "game/character/character_data.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_result.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

// Z. 235/3030-3050: der Gegenstandsname, dann das Ergebnis.
//
// `shield_owner` ist der Charakter, dessen Schild in den Zeilen 244/245
// (bzw. 3080/3082) mitgenannt wird -- sie haengen an der NEUEN Waffe, nicht
// am Wechsel selbst.
//
// `include_shield_lines=false` haelt bei "BEREIT." an. Das braucht der
// Aufrufer, der die Rueckfrage "-SCHILD? (J/N)" aus Z. 3070 stellt
// (Abweichung Nr. 201): dort steht die Frage ZWISCHEN "BEREIT." und den
// Schildzeilen, und die Schildzeilen kommen erst nach einem "J". Wer nicht
// fragt, laesst den Vorgabewert stehen und bekommt wie bisher alles.
//
// Die Rueckfrage ist inzwischen bei allen drei Aufrufern gebaut: Dungeon
// (Nr. 201), Weltkarte und Kampf (Nr. 202). (Hier stand bis zum 2026-09-15
// noch, die Weltkarten-/Kampffassung stehe auf der Sperrliste.)
TypedArray<String> EquipmentChangeLines::weapon_lines(
    Ref<CharacterData> shield_owner, Int weapon_index, Ref<EquipmentResult> result, bool include_shield_lines) {
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(weapon_index);
    TypedArray<String> lines = array_of<String>({weapon != nullptr ? weapon->item_name : "?"_s});
    if (result == nullptr) {
        return lines;
    }
    if (result->success) {
        // Z. 238/3050
        lines.append("BEREIT."_s);
        if (include_shield_lines && weapon != nullptr && weapon->shield_compatible) {
            // Z. 239/3060 `IFJ<18THENSYS5681:GOTO244` -- ein ZWEITES
            // `SYS5681` hinter dem aus Z. 238, also eine Leerzeile vor den
            // Schildzeilen (Abweichung Nr. 306, am Original gemessen). Sie
            // steht auch dann, wenn gar kein Schild folgt.
            lines.append(""_s);
            lines.append_array(shield_lines(shield_owner));
        }
    } else if (result->blocked_reason == "not_owned"_s) {
        // Z. 235/3040
        lines.append("HAST DU NICHT!"_s);
    } else if (result->blocked_reason == "insufficient_dexterity"_s) {
        // Z. 236/237 bzw. 3042/3044
        lines.append_array(array({"DU BIST NICHT"_s, "GESCHICKT GENUG,"_s, "EINE SOLCHE"_s, "WAFFE ZU FÜHREN."_s}));
    }
    return lines;
}

// Z. 244/245 bzw. 3080/3082 -- die beiden Zeilen, die den automatisch
// gewaehlten Schild nennen. Leer, wenn keiner angelegt wurde: Z. 3080/3082
// sind beide an `IFPEEK(...)` gebunden, ohne Schildbesitz druckt das
// Original gar nichts und Z. 3084 kehrt wortlos zurueck.
//
// Eigene Funktion seit Abweichung Nr. 201, weil sie nach einem "J" auf die
// Rueckfrage aus Z. 3070 nachgereicht werden muss -- getrennt von den
// Zeilen davor.
TypedArray<String> EquipmentChangeLines::shield_lines(Ref<CharacterData> shield_owner) {
    TypedArray<String> lines;
    if (shield_owner == nullptr || shield_owner->equipped_shield_id < 0) {
        return lines;
    }
    Ref<ShieldData> shield = EquipmentCatalog::get_shield(shield_owner->equipped_shield_id);
    if (shield == nullptr) {
        return lines;
    }
    lines.append("DU BENUTZT DEN"_s);
    lines.append(SHIELD_OBJECT_LINES().get(shield->ownership_address, "%s."_s % shield->item_name).to<String>());
    return lines;
}

const Dictionary& EquipmentChangeLines::SHIELD_OBJECT_LINES() {
    static const Dictionary value = dict({{49274, "GROSSEN SCHILD."_s}, {49273, "KLEINEN SCHILD."_s}});
    return value;
}

// **Wie viele Zeilenwechsel das Unterprogramm OFFEN laesst** (Abweichung
// Nr. 306). Im Original beginnt jedes `SYS5681` eine neue Zeile; endet ein
// Ausgang auf `...{13}":SYS5681:RETURN`, steht der Cursor schon auf einer
// frischen, leeren Zeile. Die Hauptschleife druckt ihren Cursor danach mit
// `SYS5681:PRINT"▶"` (`twna` Z. 9, `twnm` Z. 106) -- die offene Zeile bleibt
// also leer stehen.
//
// Am laufenden Original gemessen (2026-09-15, `twnm`):
//
//   HAST DU NICHT! / ANGELEGT. / BEREIT. (Index 7-17)   -> 1 Leerzeile
//   BEREIT. + Leerzeile aus Z. 3060, kein Schild         -> 1 weitere
//   ... GROSSEN SCHILD.{13}":RETURN                      -> 0
//   die zwei vierzeiligen Absagen (...{13}":RETURN)      -> 0
//
// Nur die Aufrufer mit der gemessenen Hauptschleife (Weltkarte, Dungeon)
// ziehen sie nach; der Kampf springt ueber Z. 82 `GOSUB232:GOTO153` in eine
// andere Schleife, dort ist es nicht gemessen.
Int EquipmentChangeLines::open_line_breaks(TypedArray<String> lines, Ref<EquipmentResult> result) {
    if (result == nullptr || lines.is_empty()) {
        return 0;
    }
    if (result->success) {
        String last = lines[lines.size() - 1];
        // Schildzeilen enden auf `{13}":RETURN`, alles andere auf `SYS5681`.
        return SHIELD_OBJECT_LINES().values().has(last) ? 0 : 1;
    }
    return result->blocked_reason == "not_owned"_s ? 1 : 0;
}

// Dasselbe fuer die Antwort auf `-SCHILD? (J/N)` (Z. 241-244 bzw.
// 3072-3080). Die Aufforderung endet auf `;`, die Antwort haengt sich an:
//
//   N  `PRINT"N{13}":RETURN`              -> kein offener Wechsel
//   J  `PRINT"J{13}":SYS5681:GOTO3080`    -> EIN Wechsel, und die
//      Schildzeilen stehen direkt darunter -- KEINE Leerzeile dazwischen
//      (am Original gemessen; der Port hatte hier eine eingeschoben).
//      Ohne Schild laufen Z. 3080/3082 ins Leere, und genau dieser eine
//      Wechsel bleibt offen.
Int EquipmentChangeLines::shield_answer_open_line_breaks(bool accepted, TypedArray<String> shield_lines_printed) {
    if (!accepted) {
        return 0;
    }
    return shield_lines_printed.is_empty() ? 1 : 0;
}

// Z. 250/3130-3150. Die Weltkarten-Ausnahme fuer die Magische Ruestung
// (`twna` Z. 251 `IFU$="G"ANDSR>9GOTO254`) steht NICHT hier, sondern in
// `EquipmentService.equip_armor(..., allow_magic_armor_exception)` -- sie
// entscheidet ueber Erfolg oder Absage, nicht ueber den Text.
TypedArray<String> EquipmentChangeLines::armor_lines(Int armor_index, Ref<EquipmentResult> result) {
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(armor_index);
    TypedArray<String> lines = array_of<String>({armor != nullptr ? armor->item_name : "?"_s});
    if (result == nullptr) {
        return lines;
    }
    if (result->success) {
        // Z. 254/3150
        lines.append("ANGELEGT."_s);
    } else if (result->blocked_reason == "not_owned"_s) {
        // Z. 250/3140
        lines.append("HAST DU NICHT!"_s);
    } else if (result->blocked_reason == "insufficient_strength"_s) {
        // Z. 252/253 bzw. 3142/3144
        lines.append_array(array({"DU BIST ZU"_s, "SCHWACH, UM EINE"_s, "SO SCHWERE RÜS-"_s, "TUNG ZU TRAGEN."_s}));
    }
    return lines;
}

static const ClassBinder<EquipmentChangeLines> binder_EquipmentChangeLines(
    "EquipmentChangeLines", "res://scripts/items/equipment_change_lines.gd", [](ClassInfo&) {

    });

}  // namespace ddd
