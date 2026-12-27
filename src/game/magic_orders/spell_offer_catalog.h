// Uebersetzt aus scripts/magic_orders/spell_offer_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SpellOfferData;

// Quelle der Zauberangebots-Stammdaten (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 3/5). Reine
// Ladeklasse -- veraendert nie CharacterData und enthaelt keine UI-Logik.
class SpellOfferCatalog : public RefCounted {
    DDD_CLASS(SpellOfferCatalog, RefCounted)
public:
    inline static const String OFFERS_PATH = "res://data/magic_orders/spell_offers.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<SpellOfferData>> get_all_offers(String path = OFFERS_PATH);
    static Ref<SpellOfferData> get_offer(String offer_id, String path = OFFERS_PATH);
    static TypedArray<Ref<SpellOfferData>> get_offers_for_teacher(String teacher_id, String path = OFFERS_PATH);
    static Ref<SpellOfferData> get_offer_for_teacher_and_spell(String teacher_id, Int spell_id, String path = OFFERS_PATH);
    static Ref<SpellOfferData> get_offer_for_selection_keyword(String teacher_id, String keyword, String path = OFFERS_PATH);
    static TypedArray<String> validate_data(String path = OFFERS_PATH);
};

}  // namespace ddd
