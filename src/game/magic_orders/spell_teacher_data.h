// Uebersetzt aus scripts/magic_orders/spell_teacher_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer einen Zauberlehrer/-meister (siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 8). Enthaelt
// keine Kauf-/Lernlogik (siehe SpellLearningService) und keine UI.
class SpellTeacherData : public RefCounted {
    DDD_CLASS(SpellTeacherData, RefCounted)
public:
    String id;
    String display_name;
    String magic_order_id;
    String npc_id;
    // Leer beim Zaubermeister (lehrt selbst keinen Zauber, siehe
    // docs/magic_orders_and_spell_learning_analysis.md Abschnitt 8.1, GARTHIM).
    TypedArray<String> spell_offer_ids;
    // 4-Buchstaben-Ansprache-Schluesselwort (Analyse Abschnitt 8), leer beim
    // Zaubermeister.
    String keyword;
    TypedArray<String> dialogue_keys;
    String source_reference;
    String confidence = "unresolved"_s;

    static Ref<SpellTeacherData> from_dict(Dictionary entry);
    bool is_spell_master();
};

}  // namespace ddd
