// Uebersetzt aus scripts/core/typed_ahead_keys.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Der Tastaturpuffer des KERNAL (`$0277`, Laenge `$C6`), Nr. 537.
//
// Waehrend das Original rechnet, wartet oder malt, sammelt der Interrupt
// weiter Tasten; das naechste `GETU$` liest sie der Reihe nach. Verloren
// gehen sie nur, wo der Treiber selbst `POKE198,0` setzt (Ueberfall, Kampf,
// Texteingaben) -- dort ruft der Aufrufer `clear()`.
//
// Wiederholungen einer gehaltenen Taste kommen nicht hinein, siehe
// HeldStepPacer: kein Nachlauf nach dem Loslassen.
class TypedAheadKeys : public RefCounted {
    DDD_CLASS(TypedAheadKeys, RefCounted)
public:
    // `$0289`, Groesse des Puffers.
    static constexpr Int CAPACITY = 10;

    TypedArray<Ref<InputEventKey>> _keys;

    void push(Ref<InputEvent> event);
    Ref<InputEventKey> take();
    Int size();
    bool is_empty();
    void clear();
};

}  // namespace ddd
