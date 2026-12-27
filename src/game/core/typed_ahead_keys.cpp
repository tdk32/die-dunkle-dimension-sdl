#include "game/core/typed_ahead_keys.h"

namespace ddd {

// Eine volle Schlange nimmt nichts mehr an, wie im KERNAL.
void TypedAheadKeys::push(Ref<InputEvent> event) {
    Ref<InputEventKey> key = cast<InputEventKey>(event);
    if (key != nullptr && key->pressed && !key->echo && _keys.size() < CAPACITY) {
        _keys.append(key);
    }
}

Ref<InputEventKey> TypedAheadKeys::take() {
    return !_keys.is_empty() ? _keys.pop_front() : Ref<InputEventKey>(nullptr);
}

Int TypedAheadKeys::size() {
    return _keys.size();
}

bool TypedAheadKeys::is_empty() {
    return _keys.is_empty();
}

void TypedAheadKeys::clear() {
    _keys.clear();
}

static const ClassBinder<TypedAheadKeys> binder_TypedAheadKeys(
    "TypedAheadKeys", "res://scripts/core/typed_ahead_keys.gd", [](ClassInfo& c) {
        c.method("size", &TypedAheadKeys::size);
        c.method("is_empty", &TypedAheadKeys::is_empty);
    });

}  // namespace ddd
