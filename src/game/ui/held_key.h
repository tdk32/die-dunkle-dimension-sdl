// Uebersetzt aus scripts/ui/held_key.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Der C64 sammelt Tasten, waehrend eine Schleife laeuft; die naechste
// `GETU$`-Abfrage liest sie. Der Port merkt sich davon die letzte.
class HeldKey : public RefCounted {
    DDD_CLASS(HeldKey, RefCounted)
public:
    static Ref<InputEventKey> newest(Ref<InputEvent> event, Ref<InputEventKey> held);
};

}  // namespace ddd
