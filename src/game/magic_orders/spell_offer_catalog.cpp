#include "game/magic_orders/spell_offer_catalog.h"

#include "game/magic/spell_catalog.h"
#include "game/magic_orders/spell_offer_data.h"

namespace ddd {

Variant SpellOfferCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("SpellOfferCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("SpellOfferCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<SpellOfferData>> SpellOfferCatalog::get_all_offers(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<SpellOfferData>> offers;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return offers;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("offers"_s, Array()))) {
        offers.append(SpellOfferData::from_dict(entry.to<Dictionary>()));
    }
    return offers;
}

Ref<SpellOfferData> SpellOfferCatalog::get_offer(String offer_id, String path) {
    for (Ref<SpellOfferData> offer : get_all_offers(path)) {
        if (offer->offer_id == offer_id) {
            return offer;
        }
    }
    return nullptr;
}

TypedArray<Ref<SpellOfferData>> SpellOfferCatalog::get_offers_for_teacher(String teacher_id, String path) {
    TypedArray<Ref<SpellOfferData>> offers;
    for (Ref<SpellOfferData> offer : get_all_offers(path)) {
        if (offer->teacher_id == teacher_id) {
            offers.append(offer);
        }
    }
    return offers;
}

Ref<SpellOfferData> SpellOfferCatalog::get_offer_for_teacher_and_spell(String teacher_id, Int spell_id, String path) {
    for (Ref<SpellOfferData> offer : get_offers_for_teacher(teacher_id, path)) {
        if (offer->spell_id == spell_id) {
            return offer;
        }
    }
    return nullptr;
}

// Findet das Angebot, das zum Ansprache-Keyword eines Lehrers passt (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 9 Schritt 3).
// Jeder Lehrer bietet original genau einen Zauber an -- trotzdem ueber das
// Keyword aufgeloest statt "erstes Angebot", falls ein Lehrer je mehrere
// Angebote bekaeme.
Ref<SpellOfferData> SpellOfferCatalog::get_offer_for_selection_keyword(String teacher_id, String keyword, String path) {
    if (keyword.is_empty()) {
        return nullptr;
    }
    for (Ref<SpellOfferData> offer : get_offers_for_teacher(teacher_id, path)) {
        if (offer->selection_key == keyword) {
            return offer;
        }
    }
    return nullptr;
}

TypedArray<String> SpellOfferCatalog::validate_data(String path) {
    TypedArray<String> errors;
    Dictionary seen_ids;
    Dictionary seen_spell_ids;
    for (Ref<SpellOfferData> offer : get_all_offers(path)) {
        if (offer->offer_id.is_empty()) {
            errors.append("Zauberangebot ohne ID."_s);
        }
        if (seen_ids.has(offer->offer_id)) {
            errors.append("Doppelte Angebots-ID: %s"_s % offer->offer_id);
        }
        seen_ids.set(offer->offer_id, true);
        if (offer->spell_id < 1) {
            errors.append("%s: ungueltige spell_id."_s % offer->offer_id);
        }
        if (seen_spell_ids.has(offer->spell_id)) {
            errors.append("Zauber-ID mehrfach angeboten: %d"_s % offer->spell_id);
        }
        seen_spell_ids.set(offer->spell_id, true);
        if (SpellCatalog::get_spell(offer->spell_id) == nullptr) {
            errors.append("%s: unbekannte spell_id %d in SpellCatalog."_s % array({offer->offer_id, offer->spell_id}));
        }
        if (offer->gold_cost <= 0) {
            errors.append("%s: ungueltiger gold_cost."_s % offer->offer_id);
        }
    }
    return errors;
}

static const ClassBinder<SpellOfferCatalog> binder_SpellOfferCatalog(
    "SpellOfferCatalog", "res://scripts/magic_orders/spell_offer_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
