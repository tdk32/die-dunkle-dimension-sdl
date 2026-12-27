// Uebersetzt aus scripts/items/equipment_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reines Ergebnisobjekt einer EquipmentService-Operation. Enthaelt nur
// Diagnosedaten, keine Anzeigelogik.
//
// `messages` ist am 2026-08-21 entfallen (Abweichung Nr. 133). Das Feld
// wurde neunmal beschrieben und **kein einziges Mal gelesen**; die
// Anzeigezeilen liefert `EquipmentChangeLines`. Wer hier wieder Text
// ablegt, legt eine zweite Quelle fuer dieselben Originalzeilen an.
class EquipmentResult : public RefCounted {
    DDD_CLASS(EquipmentResult, RefCounted)
public:
    bool success = false;
    Int item_id = -1;
    String slot;
    Int previous_item_id = -1;
    String blocked_reason;
};

}  // namespace ddd
