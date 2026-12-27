// Uebersetzt aus scripts/items/equipment_change_lines.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class EquipmentResult;

// Die Meldungszeilen des Waffen- und Ruestungswechsels, an ihren
// Original-PRINT-Grenzen.
//
// Das Unterprogramm steht im Original DREIMAL wortgleich:
//
//   `twna` Z. 232-246 / 247-254     Weltkarte (und von dort der Kampf, Z. 82)
//   `twnm` Z. 3000-3084 / 3100-3150 Schatzhoehle
//   `twnp` Z. 3000-3084 / 3100-3150 Burg Kroloc
//
// Im Port stand es bis zum 2026-08-21 ZWEIMAL, wortgleich abgeschrieben --
// in `CombatFieldController` und in `Dungeon3DController`. Als die Weltkarte
// vom Inventarmenue auf die Originalabfrage umgestellt wurde (Abweichung
// Nr. 101), waere daraus eine dritte Kopie geworden. Zwei Umsetzungen
// derselben Originalregel driften auseinander -- am selben Tag hatte
// Abweichung Nr. 126 genau das gezeigt (zwei Goldformeln, eine davon um
// eins verschoben). Deshalb hier: **eine** Umsetzung, drei Aufrufer.
//
// Die Farbe gehoert nicht hierher: Z. 235/3030 druckt `{96}` VOR dem
// Gegenstandsnamen, und ein PETSCII-Farbbyte gilt bis zum naechsten -- alle
// Folgezeilen sind deshalb hellrot. Das setzt der Aufrufer beim Zeichnen.
class EquipmentChangeLines : public RefCounted {
    DDD_CLASS(EquipmentChangeLines, RefCounted)
public:
    // Z. 244/245 bzw. 3080/3082 drucken den Schild im **Akkusativ**, als festes
    // Literal -- nicht den Gegenstandsnamen aus der DATA-Zeile 595:
    //
    //   3080 IFPEEK(I)THEN...PRINT"{96}DU BENUTZT DEN{13}":SYS5681:PRINT"GROSSEN SCHILD.{13}"
    //   3082 IFPEEK(49273)THEN...PRINT"{96}DU BENUTZT DEN{13}":SYS5681:PRINT"KLEINEN SCHILD.{13}
    //
    // Der Port setzte `item_name` ein und schrieb `GROSSER SCHILD.` (Abweichung
    // Nr. 306). Beide Auflagen und alle drei Treiber sind wortgleich. Der
    // Schluessel ist die Besitzadresse, die die jeweilige Zeile abfragt
    // (`I=49274` aus Z. 239/3060, bzw. 49273) -- dieselbe, die
    // `ShieldData.ownership_address` traegt.
    static const Dictionary& SHIELD_OBJECT_LINES();

    static TypedArray<String> weapon_lines(
        Ref<CharacterData> shield_owner, Int weapon_index, Ref<EquipmentResult> result, bool include_shield_lines = true);
    static TypedArray<String> shield_lines(Ref<CharacterData> shield_owner);
    static Int open_line_breaks(TypedArray<String> lines, Ref<EquipmentResult> result);
    static Int shield_answer_open_line_breaks(bool accepted, TypedArray<String> shield_lines_printed);
    static TypedArray<String> armor_lines(Int armor_index, Ref<EquipmentResult> result);
};

}  // namespace ddd
