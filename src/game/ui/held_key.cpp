#include "game/ui/held_key.h"

namespace ddd {

// Die neue Taste, oder die bisherige, wenn `event` kein Tastendruck ist.
Ref<InputEventKey> HeldKey::newest(Ref<InputEvent> event, Ref<InputEventKey> held) {
    Ref<InputEventKey> key = cast<InputEventKey>(event);
    return key != nullptr && key->pressed && !key->echo ? key : held;
}

static const ClassBinder<HeldKey> binder_HeldKey("HeldKey", "res://scripts/ui/held_key.gd", [](ClassInfo&) {

});

}  // namespace ddd
