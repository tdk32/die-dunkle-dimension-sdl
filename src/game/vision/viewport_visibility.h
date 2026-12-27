// Uebersetzt aus scripts/vision/viewport_visibility.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Sichtbarkeitsberechnung: welche **Kartenpositionen** der
// Spieler an seinem aktuellen Standort sehen kann. Reine Datenklasse ohne
// Logik (Projektmuster, siehe LineOfSightResult/CityTurnResult).
//
// In Kartenkoordinaten statt in Viewport-Indizes. Felder links von Spalte 0
// und rechts der letzten Spalte behalten ihre rechnerische Position; was dort
// zu sehen ist, sagt `CityMapData.wrap_position()` (Abweichung Nr. 359).
class ViewportVisibility : public RefCounted {
    DDD_CLASS(ViewportVisibility, RefCounted)
public:
    // Kartenpositionen (Vector2i) -> true. Nur sichtbare Felder sind enthalten.
    Dictionary visible_positions;
    // Standort, um den gerechnet wurde -- immer sichtbar.
    Vector2i center_position = Vector2i::ZERO;
    // Das verschattete 11x11-Feld in Originaldarstellung (zeilenweise, Wert 20
    // fuer geschwaerzte Felder). Dient dem Nachweis gegen den Originalpuffer
    // $0340 und der Weltkarte, die ohnehin auf Viewport-Indizes arbeitet.
    PackedInt32Array shadowed_cells;

    bool is_visible(Vector2i map_position);
    Int visible_count();
};

}  // namespace ddd
