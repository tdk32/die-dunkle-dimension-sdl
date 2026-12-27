// Uebersetzt aus scripts/magic/spell_learning_text_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Die Original-Textzeilen der beiden Magierorden (siehe
// data/magic_orders/spell_learning_texts.json, erzeugt von
// tools/extract_spell_learning_texts.py aus ddd.twnk.prg/ddd.twnl.prg).
//
// Jede Zeile steht so da, wie das Original sie druckt -- 16 Zeichen breit,
// am `SYS5681` umgebrochen. Bis 2026-08-21 standen dieselben Texte als
// lange Saetze im Code; das Meldungsfenster bricht aber ZEICHENbasiert um
// und zerlegte sie mitten im Wort (dieselbe Fehlerklasse wie
// docs/port_vs_original_deviations.md Nr. 103).
//
// `page_break_after` nennt die Zeilenindizes, hinter denen im Original ein
// `GOSUB960` steht: Wartepunkt mit Cursor ganz rechts, bis eine Taste
// kommt.
//
// Zwei Zahlen stehen im Original als BASIC-Variable mitten in der Zeile und
// hier als Platzhalter: `{gold}` (Preis, Z. 2020 `KS(H-2)`) und `{astral}`
// (Astralkosten, Z. 2050 `KP(H-2)`/`KA(H-2)`).
class SpellLearningTextCatalog : public RefCounted {
    DDD_CLASS(SpellLearningTextCatalog, RefCounted)
public:
    inline static const String TEXTS_PATH = "res://data/magic_orders/spell_learning_texts.json"_s;
    inline static const String GOLD_PLACEHOLDER = "{gold}"_s;
    inline static const String ASTRAL_PLACEHOLDER = "{astral}"_s;
    // Die sechs Bloecke, die fuer alle acht Lehrer eines Ordens gelten.
    inline static const String BLOCK_INTEREST_QUESTION = "interest_question"_s;
    inline static const String BLOCK_DECLINE = "decline"_s;
    inline static const String BLOCK_INTELLIGENCE_DENIED = "intelligence_denied"_s;
    inline static const String BLOCK_PRICE_QUESTION = "price_question"_s;
    inline static const String BLOCK_INSUFFICIENT_GOLD = "insufficient_gold"_s;
    inline static const String BLOCK_THANKS = "thanks"_s;

    static Dictionary _load(String path = TEXTS_PATH);
    static Dictionary order_block(String magic_order_id, String block, String path = TEXTS_PATH);
    static Dictionary spell(Int spell_id, String path = TEXTS_PATH);
    static String spell_name(Int spell_id, String path = TEXTS_PATH);
    static TypedArray<String> lines_of(Dictionary entry, Int gold = -1, Int astral = -1);
    static TypedArray<Int> page_breaks_of(Dictionary entry);
};

}  // namespace ddd
