// Uebersetzt aus scripts/magic/concentration_pause.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngameScreen;

// Die Pause zwischen `DU KONZENTRIERST DICH...` und der Wirkung des Zaubers
// (Abweichung Nr. 558, Auftraggeberentscheidung 2026-12-26). Das Original
// rechnet dort 1 bis 1,7 s; der Port haelt eine halbe Sekunde inne.
//
// Den Text haelt `IngameScreen.append_new_lines()` selbst an. Klang, Bahn,
// Rundenkopf und Tasten warten in den Controllern mit.
class ConcentrationPause : public RefCounted {
    DDD_CLASS(ConcentrationPause, RefCounted)
public:
    static double seconds_in(TypedArray<String> messages, Ref<IngameScreen> screen);
    static Task<bool> wait(Ref<Node> owner, double seconds);
};

}  // namespace ddd
