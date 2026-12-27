#include "game/loot/gold_service.h"

#include "game/character/character_data.h"
#include "game/loot/gold_result.h"

namespace ddd {

Dictionary GoldService::_load_config(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("GoldService: Datendatei nicht gefunden: %s"_s % path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("GoldService: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("GoldService: Ungueltiges JSON-Format in %s"_s % path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

Int GoldService::get_gold_cap(String path) {
    return to_int(_load_config(path).get("gold_cap"_s, 0));
}

// Originalformel (docs/combat_loot_analysis.md Abschnitt 3/2.6):
// `G = roll_base + INT(X * RND(TI) + 1)`,
// `X = random_span_constant + level * (1 + group_size / group_size_divisor)`.
// Liefert 0, wenn `gold_rule.eligible` nicht gesetzt ist (Tier-Kategorie,
// Abschnitt 2.7) -- kein Wurf, exakt wie im Original (`G` bleibt 0).
Int GoldService::roll_gold(Dictionary gold_rule, Int level, Int group_size, Ref<RandomNumberGenerator> rng, String path) {
    if (!truthy(gold_rule.get("eligible"_s, false))) {
        return 0;
    }
    Dictionary config = _load_config(path);
    double random_span_constant = to_float(config.get("random_span_constant"_s, 0));
    double group_size_divisor = to_float(config.get("group_size_divisor"_s, 1));
    Int roll_base = to_int(config.get("roll_base"_s, 0));
    double x = random_span_constant + double(level) * (1.0 + double(group_size) / group_size_divisor);
    Int fnr = Int(x * rng->randf() + 1.0);
    return roll_base + fnr;
}

// Gutschrift auf CharacterData.gold (Z. 257-258: `GP=GP+G`, gesaettigt auf
// `gold_cap`, kein Ueberlauf). `messages` zeigt den vollen gewuerfelten
// Betrag (`amount`), auch wenn `gold_added` durch die Obergrenze kleiner
// ausfaellt (siehe GoldResult-Klassendoku) -- originalgetreu druckt Z. 256
// `G` VOR der Deckelung in Z. 257.
Ref<GoldResult> GoldService::add_gold(Ref<CharacterData> character, Int amount, String path) {
    Ref<GoldResult> result = make<GoldResult>();
    if (character == nullptr) {
        result->errors.append("Kein Charakter -- Goldgutschrift nicht moeglich."_s);
        return result;
    }
    result->gold_before = character->gold;
    if (amount <= 0) {
        result->gold_after = character->gold;
        return result;
    }
    Int cap = get_gold_cap(path);
    Int raw_after = character->gold + amount;
    result->capped = cap > 0 && raw_after > cap;
    character->gold = cap > 0 ? mini(raw_after, cap) : raw_after;
    result->gold_after = character->gold;
    result->gold_added = result->gold_after - result->gold_before;
    result->applied = true;
    result->messages = array_of<String>({"DU ERBEUTEST"_s, "%d GOLDSTÜCKE!"_s % amount});
    return result;
}

// Original kennt keinen "Goldabzug ohne Gegenwert" -- nur Haendlerkaeufe
// (docs/merchant_system_analysis.md Abschnitt 7: `GP=GP-Z` nach
// vorheriger `IFZ>GPGOTO...`-Pruefung). Keine Deckelung noetig (die
// Obergrenze betrifft nur Gutschriften, siehe add_gold()) -- nur Pruefung
// auf ausreichendes Gold, keine negativen Werte.
Ref<GoldResult> GoldService::remove_gold(Ref<CharacterData> character, Int amount) {
    Ref<GoldResult> result = make<GoldResult>();
    if (character == nullptr) {
        result->errors.append("Kein Charakter -- Goldabzug nicht moeglich."_s);
        return result;
    }
    result->gold_before = character->gold;
    result->gold_after = character->gold;
    if (amount <= 0) {
        return result;
    }
    if (character->gold < amount) {
        result->insufficient_gold = true;
        result->messages = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
        return result;
    }
    character->gold -= amount;
    result->gold_after = character->gold;
    result->gold_removed = amount;
    result->applied = true;
    return result;
}

// Reine Pruefung ohne Zustandsaenderung -- fuer Aufrufer, die vor einer
// Transaktion (z.B. MerchantTransactionService) wissen muessen, ob ein
// nachfolgender remove_gold()-Aufruf gelingen wuerde.
bool GoldService::can_afford(Ref<CharacterData> character, Int amount) {
    return character != nullptr && amount >= 0 && character->gold >= amount;
}

static const ClassBinder<GoldService> binder_GoldService("GoldService", "res://scripts/loot/gold_service.gd", [](ClassInfo&) {

});

}  // namespace ddd
