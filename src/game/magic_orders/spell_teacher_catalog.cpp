#include "game/magic_orders/spell_teacher_catalog.h"

#include "game/magic_orders/spell_offer_catalog.h"
#include "game/magic_orders/spell_teacher_data.h"

namespace ddd {

Variant SpellTeacherCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("SpellTeacherCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("SpellTeacherCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

TypedArray<Ref<SpellTeacherData>> SpellTeacherCatalog::get_all_teachers(String path) {
    Variant parsed = _load_json(path);
    TypedArray<Ref<SpellTeacherData>> teachers;
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        return teachers;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("teachers"_s, Array()))) {
        teachers.append(SpellTeacherData::from_dict(entry.to<Dictionary>()));
    }
    return teachers;
}

Ref<SpellTeacherData> SpellTeacherCatalog::get_teacher(String id, String path) {
    for (Ref<SpellTeacherData> teacher : get_all_teachers(path)) {
        if (teacher->id == id) {
            return teacher;
        }
    }
    return nullptr;
}

Ref<SpellTeacherData> SpellTeacherCatalog::get_teacher_for_npc(String magic_order_id, String npc_id, String path) {
    if (npc_id.is_empty()) {
        return nullptr;
    }
    for (Ref<SpellTeacherData> teacher : get_all_teachers(path)) {
        if (teacher->magic_order_id == magic_order_id && teacher->npc_id == npc_id) {
            return teacher;
        }
    }
    return nullptr;
}

TypedArray<String> SpellTeacherCatalog::validate_data(String path) {
    TypedArray<String> errors;
    Dictionary seen_ids;
    for (Ref<SpellTeacherData> teacher : get_all_teachers(path)) {
        if (teacher->id.is_empty()) {
            errors.append("Zauberlehrer ohne ID."_s);
        }
        if (seen_ids.has(teacher->id)) {
            errors.append("Doppelte Zauberlehrer-ID: %s"_s % teacher->id);
        }
        seen_ids.set(teacher->id, true);
        for (String offer_id : teacher->spell_offer_ids) {
            if (SpellOfferCatalog::get_offer(offer_id) == nullptr) {
                errors.append("%s: unbekanntes Zauberangebot %s"_s % array({teacher->id, offer_id}));
            }
        }
    }
    return errors;
}

static const ClassBinder<SpellTeacherCatalog> binder_SpellTeacherCatalog(
    "SpellTeacherCatalog", "res://scripts/magic_orders/spell_teacher_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
