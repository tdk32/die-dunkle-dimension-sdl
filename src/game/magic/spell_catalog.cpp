#include "game/magic/spell_catalog.h"

#include "game/character/character_data.h"
#include "game/magic/spell_data.h"

namespace ddd {

const TypedArray<Int>& SpellCatalog::ENEMY_SPELL_SPECIAL_ABILITY_IDS() {
    static const TypedArray<Int> value = array_of<Int>({6, 7, 8, 13});
    return value;
}

Dictionary SpellCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("SpellCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("SpellCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("SpellCatalog: Ungueltiges JSON-Format in %s"_s % path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

TypedArray<Ref<SpellData>> SpellCatalog::get_all_spells(String path) {
    Dictionary data = _load_json(path);
    TypedArray<Ref<SpellData>> spells;
    for (Variant entry : each<Variant>(data.get("spells"_s, Array()))) {
        spells.append(SpellData::from_dict(entry.to<Dictionary>()));
    }
    return spells;
}

Ref<SpellData> SpellCatalog::get_spell(Int id, String path) {
    for (Ref<SpellData> spell : get_all_spells(path)) {
        if (spell->id == id) {
            return spell;
        }
    }
    push_error("SpellCatalog: Unbekannte Zauber-ID: %d"_s % id);
    return nullptr;
}

// Kampf-castbare Spielerzauber, die `character` kennt (Analyse Abschnitt 2
// Punkt 8: `known_spell_ids`, kein Zauber automatisch bekannt).
TypedArray<Ref<SpellData>> SpellCatalog::get_player_combat_spells(Ref<CharacterData> character) {
    TypedArray<Ref<SpellData>> spells;
    if (character == nullptr) {
        return spells;
    }
    for (Ref<SpellData> spell : get_all_spells()) {
        if (spell->caster_type != "player"_s) {
            continue;
        }
        if (!spell->is_implemented()) {
            continue;
        }
        if (spell->context == "combat_only"_s || spell->context == "both"_s) {
            if (character->known_spell_ids.has(spell->id)) {
                spells.append(spell);
            }
        }
    }
    return spells;
}

// Liefert den Gegnerzauber, falls `special_ability_id` dazu berechtigt,
// sonst `null` (Analyse Abschnitt 9: nur genau ein Gegnerzauber existiert).
Ref<SpellData> SpellCatalog::get_enemy_spell(Int special_ability_id) {
    if (!ENEMY_SPELL_SPECIAL_ABILITY_IDS().has(special_ability_id)) {
        return nullptr;
    }
    return get_spell(ENEMY_STUN_SPELL_ID);
}

bool SpellCatalog::is_combat_spell(Int id) {
    Ref<SpellData> spell = get_spell(id);
    return spell != nullptr && one_of(spell->context, {"combat_only"_s, "both"_s}) && spell->is_implemented();
}

// Diagnosepruefung (Aufgabenstufe 2.3): eindeutige IDs, bekannte
// Zieltyp-/Kontext-/Kategoriewerte. Reine Selbsttestfunktion, kein
// Bestandteil des regulaeren Spielablaufs.
TypedArray<String> SpellCatalog::validate_spell_data(String path) {
    TypedArray<String> errors;
    Dictionary seen_ids;
    for (Ref<SpellData> spell : get_all_spells(path)) {
        if (seen_ids.has(spell->id)) {
            errors.append("Doppelte Zauber-ID: %d"_s % spell->id);
        }
        seen_ids.set(spell->id, true);
        if (spell->display_name.is_empty()) {
            errors.append("Zauber %d ohne display_name"_s % spell->id);
        }
        if (spell->caster_type != "player"_s && spell->caster_type != "enemy"_s) {
            errors.append("Zauber %d hat unbekannten caster_type: %s"_s % array({spell->id, spell->caster_type}));
        }
        if (!one_of(spell->context, {"combat_only"_s, "both"_s, "non_combat_only"_s})) {
            errors.append("Zauber %d hat unbekannten context: %s"_s % array({spell->id, spell->context}));
        }
    }
    return errors;
}

static const ClassBinder<SpellCatalog> binder_SpellCatalog("SpellCatalog", "res://scripts/magic/spell_catalog.gd", [](ClassInfo&) {

});

}  // namespace ddd
