// Uebersetzt aus scripts/locations/location_farewell_pause.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laesst "DU VERLÄSST ..." kurz stehen, bevor die Weltkarte kommt
// (Abweichung Nr. 403). Das Original wartet je Ort verschieden lang
// (Z. 6010, `FORI=0TO600` bis `1TO3E3`, rund 0,6 bis 3 s); der
// Auftraggeber hat am 2026-12-25 einheitlich 0,5 s festgelegt.
class LocationFarewellPause : public RefCounted {
    DDD_CLASS(LocationFarewellPause, RefCounted)
public:
    static constexpr double SECONDS = 0.5;

    static Task<void> change_scene_after_pause(Ref<Node> scene, String scene_path);
};

}  // namespace ddd
