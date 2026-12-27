#include "game/items/equipment_service.h"

#include "game/character/character_data.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_result.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

Ref<EquipmentResult> EquipmentService::equip_weapon(Ref<CharacterData> character, Int weapon_id, bool attach_shield) {
    Ref<EquipmentResult> result = make<EquipmentResult>();
    result->slot = SLOT_WEAPON;
    result->item_id = weapon_id;
    result->previous_item_id = character->equipped_weapon_id;
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(weapon_id);
    if (weapon == nullptr) {
        result->blocked_reason = "unknown_item"_s;
        return result;
    }
    if (weapon_id != EquipmentCatalog::UNARMED_WEAPON_INDEX && !character->owned_weapon_ids.has(weapon_id)) {
        result->blocked_reason = "not_owned"_s;
        return result;
    }
    if (character->dexterity < weapon->minimum_dexterity) {
        result->blocked_reason = "insufficient_dexterity"_s;
        return result;
    }
    character->equipped_weapon_id = weapon_id;
    result->success = true;
    // Schild-Automatik nach Original (siehe Klassendoku): fuer
    // Zweihand-/Fernkampfwaffen wird der Schild immer entfernt, fuer
    // Einhandwaffen/unbewaffnet automatisch aus dem Besitz neu bestimmt.
    //
    // `attach_shield=false` bildet den "N"-Zweig der Rueckfrage aus Z. 3072
    // ab (Abweichung Nr. 201): dort kehrt das Unterprogramm zurueck, ohne
    // Z. 3080/3082 je zu erreichen -- das `SH=0:POKE49167,0` aus Z. 3050
    // bleibt also stehen. Der Vorgabewert `true` haelt alle bisherigen
    // Aufrufer unveraendert.
    if (!weapon->shield_compatible || !attach_shield) {
        character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
    } else {
        character->equipped_shield_id = best_owned_shield_id(character);
    }
    return result;
}

// Stellt das Original fuer diese Waffe die Frage "-SCHILD? (J/N)"?
//
// Nur fuer Index 18 (ZAUBERSCHWIN.) wahr, und das ergibt sich aus zwei
// Zeilen zusammen: Z. 3050 (`IFJ>6ANDJ<18THENRETURN`) faengt die
// schildunvertraeglichen Indizes 7..17 vorher ab, Z. 3060 schickt alle
// unter 18 an der Frage vorbei. Uebrig bleibt genau die 18.
//
// Die Frage haengt NICHT am Schildbesitz -- das Original fragt auch, wenn
// der Spieler gar keinen Schild hat, und Z. 3080/3082 laufen dann ins
// Leere.
bool EquipmentService::weapon_asks_for_shield(Int weapon_id) {
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(weapon_id);
    if (weapon == nullptr || !weapon->shield_compatible) {
        return false;
    }
    return weapon_id >= SHIELD_PROMPT_MIN_WEAPON_INDEX;
}

// "Ablegen" bedeutet Ruecksetzen auf die permanente Grundausstattung
// "Haende" (Index 0). Delegiert bewusst an equip_weapon(), damit die
// Schild-Automatik (siehe Klassendoku) identisch angewendet wird.
//
// NACHGEPRUEFT 2026-08-21 -- drei Praezisierungen zum alten Kommentar,
// der hier stand ("Original belegt Ablegen nicht als eigene Taste ...
// die immer verfuegbar ist und daher immer gelingt"):
//
// 1. **Den Effekt gibt es im Original sehr wohl.** `twna` Z. 235
//    `IFJTHENIFPEEK(49247+J)=.THEN"HAST DU NICHT!"` ueberspringt die
//    Besitzpruefung fuer J=0 -- der Buchstabe "A" an der Abfrage
//    "-WELCHE? (A-S)" setzt `WA=0` und legt damit die Haende an. Rueckgabe
//    ist aber Z. 238 **"BEREIT."**, nicht "DU LEGST DEINE WAFFE AB.".
//    Fuer die Ruestung dasselbe ueber Z. 250/254 ("ANGELEGT.", Index 0 =
//    KLEIDUNG). equip_weapon()/equip_armor() bilden diese Ausnahme ab.
// 2. **"Gelingt immer" ist formal falsch, praktisch richtig.** Index 0
//    traegt `minimum_dexterity: 2` bzw. `minimum_strength: 2`
//    (`ddd.code.prg $C540`). Der Charakter startet mit 5 in beiden Werten
//    (CharacterCreationRules.BASE_STAT_VALUE), und Attribute koennen im
//    Spiel nur steigen -- der Fall ist unerreichbar, aber die Pruefung
//    laeuft.
// 3. **Ein "Ablegen" kennt das Original nicht.** Bis zum 2026-08-23 standen
//    hier `unequip_weapon()`/`unequip_armor()` -- Einzeiler auf
//    `equip_weapon(0)`/`equip_armor(0)`, ohne einen einzigen Aufrufer, und
//    dazu die Wrapper in `GameStateData`. Sie stammten aus dem
//    Inventarmenue, das am 2026-08-21 entfernt wurde (Abweichung Nr. 101).
//    Der Effekt hat sehr wohl einen Originalweg -- er heisst nur anders:
//    `twna` Z. 235 ueberspringt die Besitzpruefung fuer `J=0`, der Buchstabe
//    "A" LEGT die HAENDE AN und Z. 238 meldet "BEREIT." (Ruestung:
//    Z. 250/254, "ANGELEGT.", Index 0 = KLEIDUNG). Wer ablegen will, legt
//    also die Grundausstattung an; ein eigener Vorgang dafuer waere eine
//    Erfindung. `unequip_shield()` bleibt: der Schild hat mit
//    NO_SHIELD_INDEX einen echten Leerwert, und Z. 577 meldet ihn
//    ("ABER KEIN SCHILD").

// Oeffentlich seit Abweichung Nr. 201: der "J"-Zweig der Schildrueckfrage
// (Z. 3074 `GOTO3080`) braucht dieselbe Wahl, laeuft aber NICHT durch
// equip_weapon() -- die Waffe steht da schon.
Int EquipmentService::best_owned_shield_id(Ref<CharacterData> character) {
    TypedArray<Ref<ShieldData>> shields = EquipmentCatalog::get_all_shields();
    // Original bevorzugt den grossen vor dem kleinen Schild (Analyse
    // Abschnitt 3, Z. 244-245) -- absteigend nach block_value sortiert.
    shields.sort_custom(lambda([=](Ref<ShieldData> a, Ref<ShieldData> b) mutable -> bool { return a->block_value > b->block_value; }));
    for (Ref<ShieldData> shield : shields) {
        if (character->owned_shield_ids.has(shield->index)) {
            return shield->index;
        }
    }
    return EquipmentCatalog::NO_SHIELD_INDEX;
}

// `allow_magic_armor_exception` bildet die Ortsgrenze der Sonderregel aus
// `twna` Z. 251 ab (siehe ArmorData.minimum_strength_override): auf der
// Weltkarte gilt sie, in den beiden Dungeontreibern nicht. Vorbelegt mit
// `true`, damit alle bestehenden Aufrufer (Weltkarte, Inventarmenue,
// Haendler) unveraendert bleiben.
Ref<EquipmentResult> EquipmentService::equip_armor(Ref<CharacterData> character, Int armor_id, bool allow_magic_armor_exception) {
    Ref<EquipmentResult> result = make<EquipmentResult>();
    result->slot = SLOT_ARMOR;
    result->item_id = armor_id;
    result->previous_item_id = character->equipped_armor_id;
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(armor_id);
    if (armor == nullptr) {
        result->blocked_reason = "unknown_item"_s;
        return result;
    }
    if (armor_id != EquipmentCatalog::DEFAULT_ARMOR_INDEX && !character->owned_armor_ids.has(armor_id)) {
        result->blocked_reason = "not_owned"_s;
        return result;
    }
    if (!armor->meets_strength_requirement(character->strength, allow_magic_armor_exception)) {
        result->blocked_reason = "insufficient_strength"_s;
        return result;
    }
    character->equipped_armor_id = armor_id;
    result->success = true;
    return result;
}

Ref<EquipmentResult> EquipmentService::equip_shield(Ref<CharacterData> character, Int shield_id) {
    Ref<EquipmentResult> result = make<EquipmentResult>();
    result->slot = SLOT_SHIELD;
    result->item_id = shield_id;
    result->previous_item_id = character->equipped_shield_id;
    Ref<WeaponData> current_weapon = EquipmentCatalog::get_weapon(character->equipped_weapon_id);
    if (current_weapon == nullptr || !current_weapon->shield_compatible) {
        result->blocked_reason = "weapon_incompatible"_s;
        return result;
    }
    Ref<ShieldData> shield = EquipmentCatalog::get_shield(shield_id);
    if (shield == nullptr) {
        result->blocked_reason = "unknown_item"_s;
        return result;
    }
    if (!character->owned_shield_ids.has(shield_id)) {
        result->blocked_reason = "not_owned"_s;
        return result;
    }
    character->equipped_shield_id = shield_id;
    result->success = true;
    return result;
}

// Die Startpruefung des Originals (Abweichung Nr. 206).
//
// `twna` Z. 471-473 und `twnm`/`twnp`/`twnn` Z. 11001/11003/11005 fuehren
// dieselben drei Zeilen aus, jeweils beim Start des Treibers:
//
//     J=PEEK(49246):IFJTHENIFPEEK(49247+J)=0THENPOKE49246,0   Waffe
//     J=PEEK(49247):IFJTHENIFPEEK(49266+J)=.THENPOKE49247,.   Ruestung
//     J=PEEK(49167):IFJTHENIFPEEK(49272+J)=0THENPOKE49167,0   Schild
//
// Wer etwas traegt, das er nicht besitzt, steht danach mit der
// Grundausstattung da. **Index 0 ist ausgenommen** -- das `IFJTHEN` davor
// ueberspringt HAENDE und KLEIDUNG, die immer verfuegbar sind.
//
// Der laufende Spielbetrieb des Ports braucht das nicht: er stellt den
// inkonsistenten Zustand nie her (siehe `InventoryService.revoke_item()`).
// Gebraucht wird es dort, wo Werte aus einer DATEI kommen -- beim Laden
// eines Spielstands. Im Original faengt genau das dieselbe Zeile ab, weil
// Z. 471-473 bei jedem `RUN` von `twna` laufen.
//
// Liefert die Zahl der zurueckgesetzten Felder (0 = alles war stimmig).
Int EquipmentService::normalize_equipment(Ref<CharacterData> character) {
    if (character == nullptr) {
        return 0;
    }
    Int fixed = 0;
    if (character->equipped_weapon_id != EquipmentCatalog::UNARMED_WEAPON_INDEX
        && !character->owned_weapon_ids.has(character->equipped_weapon_id)) {
        character->equipped_weapon_id = EquipmentCatalog::UNARMED_WEAPON_INDEX;
        fixed += 1;
    }
    if (character->equipped_armor_id != EquipmentCatalog::DEFAULT_ARMOR_INDEX
        && !character->owned_armor_ids.has(character->equipped_armor_id)) {
        character->equipped_armor_id = EquipmentCatalog::DEFAULT_ARMOR_INDEX;
        fixed += 1;
    }
    // Der Schild hat mit NO_SHIELD_INDEX einen echten Leerwert -- anders als
    // Waffe und Ruestung gibt es hier keinen "immer verfuegbaren" Index 0.
    if (character->equipped_shield_id != EquipmentCatalog::NO_SHIELD_INDEX
        && !character->owned_shield_ids.has(character->equipped_shield_id)) {
        character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
        fixed += 1;
    }
    return fixed;
}

Ref<EquipmentResult> EquipmentService::unequip_shield(Ref<CharacterData> character) {
    Ref<EquipmentResult> result = make<EquipmentResult>();
    result->slot = SLOT_SHIELD;
    result->item_id = EquipmentCatalog::NO_SHIELD_INDEX;
    result->previous_item_id = character->equipped_shield_id;
    character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
    result->success = true;
    return result;
}

static const ClassBinder<EquipmentService> binder_EquipmentService(
    "EquipmentService", "res://scripts/items/equipment_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
