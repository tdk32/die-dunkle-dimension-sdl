// Uebersetzt aus scripts/magic_orders/spell_teacher_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SpellTeacherData;

// Quelle der Zauberlehrer-Stammdaten (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 8). Reine
// Ladeklasse -- veraendert nie CharacterData und enthaelt keine UI-Logik
// (analog zu HealerCatalog/TrainerCatalog).
class SpellTeacherCatalog : public RefCounted {
    DDD_CLASS(SpellTeacherCatalog, RefCounted)
public:
    inline static const String TEACHERS_PATH = "res://data/magic_orders/spell_teachers.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<SpellTeacherData>> get_all_teachers(String path = TEACHERS_PATH);
    static Ref<SpellTeacherData> get_teacher(String id, String path = TEACHERS_PATH);
    static Ref<SpellTeacherData> get_teacher_for_npc(String magic_order_id, String npc_id, String path = TEACHERS_PATH);
    static TypedArray<String> validate_data(String path = TEACHERS_PATH);
};

}  // namespace ddd
