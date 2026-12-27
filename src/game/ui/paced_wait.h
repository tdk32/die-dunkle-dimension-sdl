// Uebersetzt aus scripts/ui/paced_wait.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class PacedWait : public RefCounted {
    DDD_CLASS(PacedWait, RefCounted)
public:
    // Pausen, deren Summe stimmt (Abweichung Nr. 515).
    //
    // Ein `SceneTreeTimer` endet erst mit dem naechsten Bild, jede Pause ist also
    // im Mittel ein halbes Bild zu lang. Bei den 226 Schritten im Sturz der
    // Schaedelfeste waren das zusammen 0,7 s. Hier zaehlt der Ueberhang gegen die
    // naechste Pause; ist sie dadurch schon vorbei, entfaellt das Warten.
    static constexpr double MAX_OVERRUN = 0.05;

    double _overrun = 0.0;

    Task<void> wait(Ref<SceneTree> tree, double seconds);
    void reset();
};

}  // namespace ddd
