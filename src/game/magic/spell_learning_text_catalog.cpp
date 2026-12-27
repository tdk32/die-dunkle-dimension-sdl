#include "game/magic/spell_learning_text_catalog.h"

namespace ddd {

Dictionary SpellLearningTextCatalog::_load(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("SpellLearningTextCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("SpellLearningTextCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("SpellLearningTextCatalog: Ungueltiges JSON-Format in %s"_s % path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Ein gemeinsamer Block eines Ordens, z.B. die Preisfrage.
Dictionary SpellLearningTextCatalog::order_block(String magic_order_id, String block, String path) {
    Dictionary orders = _load(path).get("orders"_s, Dictionary()).to<Dictionary>();
    Dictionary order = orders.get(magic_order_id, Dictionary()).to<Dictionary>();
    Variant entry = order.get(block, Variant());
    if (typeof_(entry) != TYPE_DICTIONARY) {
        push_error("SpellLearningTextCatalog: Block %s fehlt fuer %s"_s % array({block, magic_order_id}));
        return Dictionary();
    }
    return entry.to<Dictionary>();
}

// Der Zaubereintrag mit Themenblock, Rezept, Astralhinweis und Name.
Dictionary SpellLearningTextCatalog::spell(Int spell_id, String path) {
    Dictionary spells = _load(path).get("spells"_s, Dictionary()).to<Dictionary>();
    Variant entry = spells.get(str(spell_id), Variant());
    if (typeof_(entry) != TYPE_DICTIONARY) {
        push_error("SpellLearningTextCatalog: Unbekannte Zauber-ID: %d"_s % spell_id);
        return Dictionary();
    }
    return entry.to<Dictionary>();
}

// Z. 1021 `PRINTZ$(H-2)"-"`: der Ordensname des Zaubers. Er ist eine EIGENE
// Tabelle (DATA 50000-50002 der Ordenstreiber) und weicht von den
// abgekuerzten Kampfmenue-Namen ab: "MAGISCH. LICHT" gegen "MAG. LICHT",
// "GEWANDHEIT" gegen "GEWANDTHEIT".
String SpellLearningTextCatalog::spell_name(Int spell_id, String path) {
    return to_string(spell(spell_id, path).get("spell_name"_s, ""_s));
}

// Die Zeilen eines Blocks, Platzhalter ersetzt.
TypedArray<String> SpellLearningTextCatalog::lines_of(Dictionary entry, Int gold, Int astral) {
    TypedArray<String> out;
    for (Variant raw : each<Variant>(entry.get("lines"_s, Array()))) {
        String line = to_string(raw);
        if (gold >= 0) {
            line = line.replace(GOLD_PLACEHOLDER, str(gold));
        }
        if (astral >= 0) {
            line = line.replace(ASTRAL_PLACEHOLDER, str(astral));
        }
        out.append(line);
    }
    return out;
}

// Die Zeilenindizes, hinter denen ein `GOSUB960` steht.
TypedArray<Int> SpellLearningTextCatalog::page_breaks_of(Dictionary entry) {
    TypedArray<Int> out;
    for (Variant raw : each<Variant>(entry.get("page_break_after"_s, Array()))) {
        out.append(to_int(raw));
    }
    return out;
}

static const ClassBinder<SpellLearningTextCatalog> binder_SpellLearningTextCatalog(
    "SpellLearningTextCatalog", "res://scripts/magic/spell_learning_text_catalog.gd", [](ClassInfo& c) {
        c.method("spell", &SpellLearningTextCatalog::spell, [] { return array({SpellLearningTextCatalog::TEXTS_PATH}); });
        c.method("spell_name", &SpellLearningTextCatalog::spell_name, [] { return array({SpellLearningTextCatalog::TEXTS_PATH}); });
    });

}  // namespace ddd
