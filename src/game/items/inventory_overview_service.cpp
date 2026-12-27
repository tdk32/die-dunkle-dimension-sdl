#include "game/items/inventory_overview_service.h"

#include "game/character/character_data.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/inventory_overview_page.h"
#include "game/items/inventory_overview_page_catalog.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/magic/ingredient_catalog.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"

namespace ddd {

const String& InventoryOverviewService::VARIANT_WORLD() {
    static const String value = InventoryOverviewPageCatalog::VARIANT_WORLD;
    return value;
}

const String& InventoryOverviewService::VARIANT_DUNGEON() {
    static const String value = InventoryOverviewPageCatalog::VARIANT_DUNGEON;
    return value;
}

const TypedArray<Int>& InventoryOverviewService::_ARMOR_SUFFIX_MASCULINE() {
    static const TypedArray<Int> value = array_of<Int>({1, 4});
    return value;
}

const TypedArray<Int>& InventoryOverviewService::_ARMOR_SUFFIX_FEMININE() {
    static const TypedArray<Int> value = array_of<Int>({2, 5, 6});
    return value;
}

const TypedArray<Int>& InventoryOverviewService::_WEAPON_SUFFIX_NEUTER() {
    static const TypedArray<Int> value = array_of<Int>({1, 3, 4, 5, 8, 13});
    return value;
}

const TypedArray<Int>& InventoryOverviewService::_WEAPON_SUFFIX_MASCULINE() {
    static const TypedArray<Int> value = array_of<Int>({2, 6, 7, 10, 12, 14, 17});
    return value;
}

const Dictionary& InventoryOverviewService::_READY_WEAPON_HEADLINE() {
    static const Dictionary value = dict({{VARIANT_WORLD(), "ALS WAFFE HAST"_s}, {VARIANT_DUNGEON(), "ALS WAFFE HÄLST"_s}});
    return value;
}

// `flag_state` und `quest_items` werden nur fuer die Seite SONSTIGES
// gebraucht. Fehlen sie, bleibt diese Seite leer (nur Ueberschrift) --
// dasselbe Ergebnis wie bei einem Charakter ohne einen einzigen
// Schluesselgegenstand, also kein Sonderfall fuer den Aufrufer.
TypedArray<Ref<InventoryOverviewPage>> InventoryOverviewService::build_pages(
    Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items, String variant) {
    TypedArray<Ref<InventoryOverviewPage>> pages;
    if (character == nullptr) {
        return pages;
    }
    for (Variant definition : InventoryOverviewPageCatalog::get_pages()) {
        Ref<InventoryOverviewPage> page = _build_page(definition.to<Dictionary>(), character, flag_state, quest_items, variant);
        if (page != nullptr) {
            pages.append(page);
        }
    }
    return pages;
}

Ref<InventoryOverviewPage> InventoryOverviewService::_build_page(
    Dictionary definition, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items, String variant) {
    Ref<InventoryOverviewPage> page = make<InventoryOverviewPage>();
    page->page_id = to_string(definition.get("page_id"_s, ""_s));
    page->title = InventoryOverviewPageCatalog::page_title(definition, variant);
    const String subject = InventoryOverviewPageCatalog::page_kind(definition);
    if (subject == InventoryOverviewPageCatalog::KIND_WORN_SUMMARY) {
        page->lines = _worn_summary_lines(character, variant);
    } else if (subject == InventoryOverviewPageCatalog::KIND_EQUIPMENT_RANGE) {
        page->lines = _equipment_range_lines(definition, character);
    } else if (subject == InventoryOverviewPageCatalog::KIND_SPELL_RANGE) {
        page->lines = _spell_range_lines(definition, character);
    } else if (subject == InventoryOverviewPageCatalog::KIND_INGREDIENT_LIST) {
        page->lines = _ingredient_lines(character);
    } else if (subject == InventoryOverviewPageCatalog::KIND_MISC_LIST) {
        page->lines = _misc_lines(definition, flag_state, quest_items);
    } else {
        return nullptr;
    }
    return page;
}

// --- Listenseiten ------------------------------------------------------

// Z. 540-545 / 14000-14078. Der Buchstabe vor dem Namen ist derselbe, den
// `W`/`R` zur Auswahl erwarten: `CHR$(J+65)` fuer Waffen, `CHR$(J+46)`
// fuer Ruestungen -- mit dem 0-basierten Katalogindex dieses Ports beides
// `chr(65 + Index)`. Schilde bekommen keinen Buchstaben (Z. 545 druckt
// nur `PRINTW$(J)`).
//
// `always_listed_index` bildet die Sonderbedingung `ORJ=0` (Haende) bzw.
// `ORJ=19` (Kleidung) ab: die permanente Grundausstattung steht auch dann
// in der Liste, wenn kein Besitzflag gesetzt ist.
TypedArray<String> InventoryOverviewService::_equipment_range_lines(Dictionary definition, Ref<CharacterData> character) {
    TypedArray<String> lines;
    String catalog = to_string(definition.get("catalog"_s, ""_s));
    Int first = to_int(definition.get("first_index"_s, 0));
    Int last = to_int(definition.get("last_index"_s, -1));
    Int always = to_int(definition.get("always_listed_index"_s, -1));
    bool with_letter = truthy(definition.get("letter_prefix"_s, true));
    for (Int index = first, index_end = last + 1; index < index_end; ++index) {
        String item_name = _equipment_name(catalog, index);
        if (item_name.is_empty()) {
            continue;
        }
        if (index != always && !_owns_equipment(catalog, index, character)) {
            continue;
        }
        if (with_letter) {
            lines.append("%s %s"_s % array({chr(65 + index), item_name}));
        } else {
            lines.append(item_name);
        }
    }
    return lines;
}

String InventoryOverviewService::_equipment_name(String catalog, Int index) {
    if (catalog == InventoryOverviewPageCatalog::CATALOG_WEAPON) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(index);
        return weapon != nullptr ? weapon->item_name : ""_s;
    } else if (catalog == InventoryOverviewPageCatalog::CATALOG_ARMOR) {
        Ref<ArmorData> armor = EquipmentCatalog::get_armor(index);
        return armor != nullptr ? armor->item_name : ""_s;
    } else if (catalog == InventoryOverviewPageCatalog::CATALOG_SHIELD) {
        Ref<ShieldData> shield = EquipmentCatalog::get_shield(index);
        return shield != nullptr ? shield->item_name : ""_s;
    }
    return ""_s;
}

bool InventoryOverviewService::_owns_equipment(String catalog, Int index, Ref<CharacterData> character) {
    if (catalog == InventoryOverviewPageCatalog::CATALOG_WEAPON) {
        return character->owned_weapon_ids.has(index);
    } else if (catalog == InventoryOverviewPageCatalog::CATALOG_ARMOR) {
        return character->owned_armor_ids.has(index);
    } else if (catalog == InventoryOverviewPageCatalog::CATALOG_SHIELD) {
        return character->owned_shield_ids.has(index);
    }
    return false;
}

// Z. 546/547 und 14080-14110: `IFPEEK(49304+J)THEN … PRINTCHR$(J+65)" "Z$(J)`
// mit J=0..7 (weiss) bzw. J=8..15 (schwarz). Die Zauber-IDs dieses Ports
// sind 1-basiert, der Buchstabe bleibt also `chr(65 + ID - 1)` und laeuft
// damit ueber beide Seiten hinweg von A bis P weiter -- die schwarze Seite
// faengt bei I an, nicht wieder bei A.
TypedArray<String> InventoryOverviewService::_spell_range_lines(Dictionary definition, Ref<CharacterData> character) {
    TypedArray<String> lines;
    Int first = to_int(definition.get("first_spell_id"_s, 0));
    Int last = to_int(definition.get("last_spell_id"_s, -1));
    for (Int spell_id = first, spell_id_end = last + 1; spell_id < spell_id_end; ++spell_id) {
        if (!character->known_spell_ids.has(spell_id)) {
            continue;
        }
        Ref<SpellData> spell = SpellCatalog::get_spell(spell_id);
        if (spell == nullptr) {
            continue;
        }
        lines.append("%s %s"_s % array({chr(65 + spell_id - 1), spell->display_name}));
    }
    return lines;
}

// Z. 548 / 14120-14132. Diese Seite listet **immer alle acht** Zutaten,
// unabhaengig vom Besitz -- es gibt keine `IFPEEK(...)`-Bedingung, nur die
// Menge davor. Ueberschrift + Leerzeile + acht Eintraege fuellen die zehn
// Zeilen des Kastens exakt aus.
TypedArray<String> InventoryOverviewService::_ingredient_lines(Ref<CharacterData> character) {
    TypedArray<String> lines;
    for (Int ingredient_id = 0; ingredient_id < IngredientCatalog::INGREDIENT_COUNT; ++ingredient_id) {
        lines.append(
            "%s %s"_s
            % array(
                {_digits(character->get_ingredient_quantity(ingredient_id), _INGREDIENT_DIGITS),
                 IngredientCatalog::get_ingredient_name(ingredient_id)}));
    }
    return lines;
}

// Z. 548-565 / 14140-14180: eine Kette aus `IFPEEK(...)=.GOTO<naechste>`.
// Gelistet wird nur, was vorhanden ist.
//
// ORIGINALFEHLER, hier bewusst nachgebaut: Z. 549 endet auf `GOTO552`
// statt `GOTO550` (im Dungeon Z. 14152 `GOTO14155` statt `GOTO14153`).
// Wer den Splitter besitzt, sieht die Drachenkralle also **nie** in der
// Inventur. Beide Gegenstaende funktionieren weiter, nur die Anzeige
// verschluckt einen Eintrag -- kein Sackgassenfehler, deshalb bleibt der
// Port beim Original (siehe docs/port_vs_original_deviations.md Nr. 46).
// Nebenwirkung des Fehlers: die Seite kann nie mehr als acht Eintraege
// haben und passt damit immer in die zehn Zeilen des Kastens.
TypedArray<String> InventoryOverviewService::_misc_lines(
    Dictionary definition, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items) {
    TypedArray<String> lines;
    Array entries = InventoryOverviewPageCatalog::misc_entries(definition);
    Int index = 0;
    while (index < entries.size()) {
        Dictionary entry = entries[index].to<Dictionary>();
        Int amount = _misc_amount(entry, flag_state, quest_items);
        if (amount <= 0) {
            index += 1;
            continue;
        }
        if (truthy(entry.get("counted"_s, false))) {
            lines.append("%d %s"_s % array({amount, to_string(entry.get("label"_s, ""_s))}));
        } else {
            lines.append(to_string(entry.get("label"_s, ""_s)));
        }
        index += truthy(entry.get("skips_next_entry"_s, false)) ? 2 : 1;
    }
    return lines;
}

// Ein Sonstiges-Eintrag kann im Port an einer Weltflagge, an einem
// Questgegenstand oder an beidem haengen (der Port setzt bei der
// Drachenkralle z.B. beide). Deshalb zaehlt hier, was IRGENDEINE der
// eingetragenen Quellen meldet -- so bleibt die Anzeige richtig, egal
// welchen Weg der Erwerb genommen hat.
Int InventoryOverviewService::_misc_amount(Dictionary entry, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items) {
    Int amount = 0;
    String flag_id = to_string(entry.get("flag_id"_s, ""_s));
    if (flag_state != nullptr && !flag_id.is_empty()) {
        Variant value = flag_state->get_value(flag_id);
        if (typeof_(value) == TYPE_INT) {
            amount = maxi(amount, to_int(value));
        } else if (typeof_(value) == TYPE_BOOL && truthy(value)) {
            amount = maxi(amount, 1);
        }
    }
    String item_id = to_string(entry.get("quest_item_id"_s, ""_s));
    if (quest_items != nullptr && !item_id.is_empty()) {
        amount = maxi(amount, quest_items->get_quest_item_amount(item_id));
    }
    return amount;
}

// --- Satzseite ---------------------------------------------------------

// Originaltext Z. 569-580 / 14920-14956, **an den Original-PRINT-Grenzen
// vorgebrochen**.
//
// KORRIGIERT 2026-08-12 (Live-Vergleich im Original, Bildschirmspeicher bei
// $0400 ausgelesen): diese Seite lieferte frueher vier lange Saetze und
// ueberliess den Umbruch dem Label. Der Umbruch ist aber rein zeichenbasiert
// (siehe [[feedback_message_wrap_is_char_based_not_word_based]]) und traf
// damit nur zufaellig die Originalzeilen. Das Original setzt die Umbrueche
// selbst -- jedes `PRINT` ohne abschliessendes Semikolon ist einer:
//
//   DU TRÄGST DEINE / KLEIDUNG UND / DARÜBER EINE / MAG. RÜSTUNG. /
//   ALS WAFFE HAST / DU JETZT DEINE / HÄNDE / BEREIT. /
//   DU BENUTZT ABER / KEINEN SCHILD.
//
// Ohne Ruestung faellt die zweite und dritte Zeile weg, die erste endet
// dann auf "KLEIDUNG." (Z. 569 `IFJ=0GOTO574`).
TypedArray<String> InventoryOverviewService::_worn_summary_lines(Ref<CharacterData> character, String variant) {
    TypedArray<String> lines;
    lines.append_array(_worn_armor_lines(character));
    lines.append_array(_ready_weapon_lines(character, variant));
    lines.append_array(_used_shield_lines(character));
    return lines;
}

// Z. 569-574. `PRINT"DU TRÄGST DEINE"` ist eine eigene Zeile, danach steht
// `PRINTSPC(24)"KLEIDUNG";` OHNE Umbruch -- die Zeile wird erst durch das
// folgende `PRINT"."` (ohne Ruestung) bzw. `PRINT" UND"` abgeschlossen.
//
// Die Dungeonfassung der REFERENZAUFLAGE prueft in twnm/twnp Z. 14924 nur
// `IFJ=4`, waehrend twna Z. 570 `IFJ=4ORJ=1` prueft. Mit einem Waffenrock
// (J=1) laeuft sie deshalb ohne abschliessendes `PRINT` weiter, das
// folgende `SPC(24)` schiebt den Namen ueber den Zeilenrand und schreibt
// ihn quer in den Kartenbereich.
//
// **Die G64 schreibt dort ebenfalls `IFJ=4ORJ=1`.** Hier steht also KEINE
// bewusste Abweichung -- der Port folgt der spaeteren Auflage, gedeckt von
// der Projektregel in AGENTS.md. Bis zum 2026-08-28 war das als
// Portfreiheit kommentiert (Abweichung Nr. 217); wer die Zeile anfasst,
// repariert damit nichts, sondern bricht die G64-Treue.
// Siehe docs/port_vs_original_deviations.md Nr. 46 und Nr. 217.
TypedArray<String> InventoryOverviewService::_worn_armor_lines(Ref<CharacterData> character) {
    Int armor_id = character->equipped_armor_id;
    if (armor_id == EquipmentCatalog::DEFAULT_ARMOR_INDEX) {
        return array_of<String>({"DU TRÄGST DEINE"_s, "KLEIDUNG."_s});
    }
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(armor_id);
    String armor_name = armor != nullptr ? armor->item_name : ""_s;
    String suffix = ""_s;
    if (_ARMOR_SUFFIX_FEMININE().has(armor_id)) {
        suffix = "E"_s;
    } else if (_ARMOR_SUFFIX_MASCULINE().has(armor_id)) {
        suffix = "EN"_s;
    }
    return array_of<String>({"DU TRÄGST DEINE"_s, "KLEIDUNG UND"_s, "DARÜBER EIN%s"_s % suffix, "%s."_s % armor_name});
}

// Z. 574-577 / 14928-14940. Derselbe Aufbau: die Endung haengt sich an
// "DU JETZT DEIN", der Waffenname steht auf einer eigenen Zeile, "BEREIT."
// auf der naechsten. Die Kopfzeile unterscheidet sich zwischen den beiden
// Fassungen, siehe _READY_WEAPON_HEADLINE.
TypedArray<String> InventoryOverviewService::_ready_weapon_lines(Ref<CharacterData> character, String variant) {
    Int weapon_id = character->equipped_weapon_id;
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(weapon_id);
    String weapon_name = weapon != nullptr ? weapon->item_name : ""_s;
    String suffix = "E"_s;
    if (_WEAPON_SUFFIX_NEUTER().has(weapon_id)) {
        suffix = ""_s;
    } else if (_WEAPON_SUFFIX_MASCULINE().has(weapon_id)) {
        suffix = "EN"_s;
    }
    String headline = _READY_WEAPON_HEADLINE().get(variant, _READY_WEAPON_HEADLINE()[VARIANT_WORLD()].to<String>()).to<String>();
    return array_of<String>({headline, "DU JETZT DEIN%s"_s % suffix, weapon_name, "BEREIT."_s});
}

// Z. 577-580 / 14950-14956. Die Endung `EN` steht in Z. 580 und gilt fuer
// ALLE drei Faelle -- KORRIGIERT 2026-08-12: der Port schrieb ohne Schild
// "KEIN SCHILD.", das Original druckt "KEIN" (Z. 577) plus "EN SCHILD."
// (Z. 580), also "KEINEN SCHILD." Live im Original gegengelesen.
TypedArray<String> InventoryOverviewService::_used_shield_lines(Ref<CharacterData> character) {
    Int shield_id = character->equipped_shield_id;
    if (shield_id == EquipmentCatalog::NO_SHIELD_INDEX) {
        return array_of<String>({"DU BENUTZT ABER"_s, "KEINEN SCHILD."_s});
    }
    if (shield_id == _SHIELD_SMALL_INDEX) {
        return array_of<String>({"DU BENUTZT DEN"_s, "KLEINEN SCHILD."_s});
    }
    return array_of<String>({"DU BENUTZT DEN"_s, "GROSSEN SCHILD."_s});
}

// Ein zweistelliges Mengenfeld, genau wie das Original es baut:
// `RIGHT$("0"+MID$(STR$(wert),2), 2)` -- mit Nullen von links auffuellen
// UND von rechts abschneiden. Eine Menge von 100 erschiene damit als
// "00"; das Original deckelt die Zutatenmengen aber ohnehin bei 99.
// Dieselbe Regel wie DddPlayerStatusPanel._digits(), hier bewusst noch
// einmal ausgeschrieben statt aus der UI-Klasse gezogen (Spielregeln und
// UI nicht vermischen, siehe AGENTS.md).
String InventoryOverviewService::_digits(Int value, Int width) {
    String padded = str(maxi(value, 0)).lpad(width, "0"_s);
    return padded.substr(padded.length() - width, width);
}

static const ClassBinder<InventoryOverviewService> binder_InventoryOverviewService(
    "InventoryOverviewService", "res://scripts/items/inventory_overview_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
