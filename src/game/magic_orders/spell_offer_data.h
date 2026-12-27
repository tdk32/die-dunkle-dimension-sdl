// Uebersetzt aus scripts/magic_orders/spell_offer_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer ein einzelnes Zauberangebot eines Lehrers (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 3/5). Fester
// Goldpreis, keine Formel (Analyse Abschnitt 4: reine Literalwerte, keine
// Stufen-/Attribut-/Organisationsformel). Enthaelt keine Kauf-/Lernlogik.
class SpellOfferData : public RefCounted {
    DDD_CLASS(SpellOfferData, RefCounted)
public:
    String offer_id;
    String teacher_id;
    Int spell_id = -1;
    Int gold_cost = 0;
    // Verweist auf die einzige belegte Voraussetzung (Klugheit, Analyse
    // Abschnitt 5) -- kein generisches Regelwerk noetig, da nur ein
    // Voraussetzungstyp existiert.
    String prerequisite_rule_id;
    Int intelligence_requirement = 0;
    // 4-Buchstaben-Themen-Keyword, mit dem der Lehrer im Dialog angesprochen
    // wird (Analyse Abschnitt 8/9) -- identisch zu SpellTeacherData.keyword
    // fuer den zugehoerigen Lehrer, hier redundant fuer direkten Zugriff ohne
    // Lehrer-Lookup.
    String selection_key;
    String source_reference;
    String confidence = "unresolved"_s;

    static Ref<SpellOfferData> from_dict(Dictionary entry);
};

}  // namespace ddd
