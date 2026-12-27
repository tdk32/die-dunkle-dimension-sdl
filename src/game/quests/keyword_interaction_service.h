// Uebersetzt aus scripts/quests/keyword_interaction_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KeywordCatalog;
class KeywordInteractionResult;

class KeywordInteractionService : public RefCounted {
    DDD_CLASS(KeywordInteractionService, RefCounted)
public:
    // Z. 497/498 -- die Sammelabsage auf jedes Wort ohne eigene Verteilerzeile:
    //
    //     497 PRINT" {13}":GOSUB800:PRINT"DAZU KANN{13}":SYS5681:PRINT"ICH DIR NICHTS{13}":SYS5681
    //     498 PRINT"SAGEN.%{13}":GOTO400
    //
    // Das fuehrende `PRINT" {13}"` ist die "Wortergaenzung" dieses Zweigs: ein
    // Leerzeichen. Deshalb loescht `repeat_falls_through` das Echo mit.
    static const TypedArray<String>& UNMATCHED_LINES();
    static constexpr Int GOLD_MAXIMUM = 50000;
    // Platzhalter fuer einen erst zur Laufzeit berechneten Preis in
    // `cost_prompt_messages`. Z. 9000 druckt `PRINT"ABER"Z"GOLD-"`, und Z. 1220
    // setzt `Z` charismaabhaengig -- die Zeile kann deshalb nicht als fertiger
    // Text in der Regel stehen.
    inline static const String GOLD_PLACEHOLDER = "{gold}"_s;
    // Die Attributnamen, die `requires_attribute` ansprechen darf. Bewusst eine
    // Positivliste: ein Tippfehler soll als `unknown_attribute` auffallen und
    // nicht als stillschweigend bestandene Pruefung durchlaufen.
    static const TypedArray<String>& REQUIRABLE_ATTRIBUTES();

    Ref<KeywordCatalog> catalog;
    String last_error;

    KeywordInteractionService();
    void _init(Ref<KeywordCatalog> keyword_catalog = nullptr);
    Ref<RefCounted> interact(Ref<RefCounted> request);
    Int _resolve_cost_gold(Ref<RefCounted> request, Dictionary cost);
    TypedArray<String> _fill_gold_placeholder(TypedArray<String> lines, Int gold);
    bool _travel_mode_allows(Ref<RefCounted> request, Dictionary rule);
    String _check_required_attribute(Ref<RefCounted> request, Dictionary rule);
    String _grant_equipment(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary rule);
    String _grant_vehicle(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary rule);
    String _add_to_counter_flag(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary rule);
    String _validate_mutation_targets(
        Ref<RefCounted> request, TypedArray<String> set_flags, TypedArray<String> grant_items, TypedArray<String> consume_items);
    String _check_prerequisites(Ref<RefCounted> request, Dictionary rule);
    bool _check_followup(Ref<RefCounted> request, Dictionary rule, Ref<RefCounted> result);
    void _apply_reward(Ref<RefCounted> request, Ref<RefCounted> result, Dictionary reward);
    Dictionary _snapshot_flags(Ref<RefCounted> request, Dictionary rule);
    TypedArray<String> _string_array(Variant value);
    void _set_messages(Ref<KeywordInteractionResult> result, Dictionary source, String field);
    Dictionary _tail_colour_map(Variant value);
    Dictionary _float_map(Variant value);
    Dictionary _int_map(Variant value);
    TypedArray<Int> _int_array(Variant value);
};

}  // namespace ddd
