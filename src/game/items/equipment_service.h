// Uebersetzt aus scripts/items/equipment_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class EquipmentResult;

// Prueft und vollzieht Ausruestungswechsel (siehe
// docs/equipment_system_analysis.md Abschnitt 1/2/3). Veraendert
// CharacterData kontrolliert (einzige Quelle der Spielerausruestung), kennt
// keine UI. EquipmentCatalog bleibt einzige Quelle der Gegenstandsdaten.
//
// Original-Sonderregel (Analyse Abschnitt 1, Z. 238): jeder Waffenwechsel
// setzt den Schild zurueck; bei Einhandwaffen/unbewaffnet wird er danach
// automatisch aus dem Besitz neu bestimmt (grosser Schild vor kleinem
// Schild), bei Zweihand-/Fernkampfwaffen bleibt kein Schild aktiv.
//
// **Dieser Dienst traegt keinen Anzeigetext** (Abweichung Nr. 133/118). Er
// meldet nur `success` und den maschinellen `blocked_reason`; welche Worte
// der Spieler sieht, entscheidet allein `EquipmentChangeLines` -- die
// einzige Stelle im Port, die die Absagen der Originalzeilen `twna` Z. 236/237
// und Z. 252/253 an ihren PRINT-Grenzen kennt.
//
// Bis zum 2026-08-21 stand hier eine zweite Fassung derselben Texte, als
// `result.messages`. Sie wurde von niemandem gelesen und war genau deshalb
// abgedriftet: aus den vier Bildschirmzeilen `DU BIST ZU` / `SCHWACH, UM EINE` /
// `SO SCHWERE RÜS-` / `TUNG ZU TRAGEN.` war ein Satz von 57 Zeichen geworden,
// **ohne den Trennstrich**, den das Original in Z. 253 setzt. Zwei
// Umsetzungen derselben Originalzeile driften auseinander, und die
// ungelesene gewinnt nie (siehe docs/befundmuster_2026-08-21.md 1.2).
class EquipmentService : public RefCounted {
    DDD_CLASS(EquipmentService, RefCounted)
public:
    inline static const String SLOT_WEAPON = "weapon"_s;
    inline static const String SLOT_ARMOR = "armor"_s;
    inline static const String SLOT_SHIELD = "shield"_s;
    // Ab diesem Waffenindex fragt das Original nach dem Schild, statt ihn
    // selbst zu waehlen: `twnm`/`twnp` Z. 3060 `IFJ<18THEN...GOTO3080`
    // (gleichlautend `twna` Z. 239).
    static constexpr Int SHIELD_PROMPT_MIN_WEAPON_INDEX = 18;

    static Ref<EquipmentResult> equip_weapon(Ref<CharacterData> character, Int weapon_id, bool attach_shield = true);
    static bool weapon_asks_for_shield(Int weapon_id);
    static Int best_owned_shield_id(Ref<CharacterData> character);
    static Ref<EquipmentResult> equip_armor(Ref<CharacterData> character, Int armor_id, bool allow_magic_armor_exception = true);
    static Ref<EquipmentResult> equip_shield(Ref<CharacterData> character, Int shield_id);
    static Int normalize_equipment(Ref<CharacterData> character);
    static Ref<EquipmentResult> unequip_shield(Ref<CharacterData> character);
};

}  // namespace ddd
