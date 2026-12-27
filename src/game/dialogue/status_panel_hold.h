// Uebersetzt aus scripts/dialogue/status_panel_hold.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameStateData;
class LocationDialogueStep;

// Wann der Statuskasten in einem Gespraech die neuen Werte zeigt (Abweichung
// Nr. 542).
//
// Das Original zeichnet ihn nur mit `GOSUB10000`. Beim Bezahlen (`GOSUB9004`)
// steht der neue Wert noch nicht im Speicher, dort aendert sich nur das Gold;
// der gesteigerte oder geheilte Wert erscheint erst hinter Klang und Blitz.
// Der Port rechnet beides sofort und haelt den Kasten bis zu diesem Schritt an.
class StatusPanelHold : public RefCounted {
    DDD_CLASS(StatusPanelHold, RefCounted)
public:
    // `EFFECT`-Schritte: hier steht im Original das `GOSUB10000`.
    inline static const String SHOW_VALUES = "status_values"_s;
    inline static const String SHOW_GOLD = "status_gold"_s;

    static Ref<LocationDialogueStep> show_values_step();
    static Ref<LocationDialogueStep> show_gold_step();
    static void begin(Ref<GameStateData> game_state, TypedArray<Ref<LocationDialogueStep>> steps);
    static bool release(Ref<GameStateData> game_state, String effect_id);
};

}  // namespace ddd
