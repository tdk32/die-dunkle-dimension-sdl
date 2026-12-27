// Uebersetzt aus scripts/vision/viewport_visibility_service.gd
#pragma once

#include "engine/engine.h"
#include "game/vision/viewport_shadow_table.h"

namespace ddd {

class CityMapData;
class ViewportVisibility;

// Bildet die Sichtregel des Originals nach: die Maschinenroutine `$1182`
// (`SYS4482`), die jeder Ortstreiber und die Weltkarte zwischen dem Aufbau
// des 11x11-Sichtfensters und dem Zeichnen aufrufen. Siehe
// docs/line_of_sight_analysis.md.
//
// Die Regel ist **keine** Strahlenverfolgung, sondern eine feste Tabelle mit
// 112 (Quelle -> Ziel)-Paaren (siehe ViewportShadowTable): ist das Quellfeld
// sichtbehindernd, wird das Zielfeld auf Tile 20 (schwarz) gesetzt. Die
// Paare laufen in vier konzentrischen Ringen von innen nach aussen, und weil
// Tile 20 selbst zu den sichtbehindernden Werten zaehlt, kaskadiert der
// Schatten in einem einzigen Durchlauf nach aussen.
//
// Alle Methoden sind statisch und veraendern keinen Zustand, analog zu
// CombatMovementRules/CombatLineOfSightService. Mit
// CombatLineOfSightService hat diese Klasse fachlich nichts gemeinsam: dort
// geht es um die Flugbahn eines einzelnen Geschosses im Kampf (der Kampf-
// bildschirm ruft `$1182` nachweislich **nie** auf), hier um die
// Verschattung des gesamten Sichtfensters.
class ViewportVisibilityService : public RefCounted {
    DDD_CLASS(ViewportVisibilityService, RefCounted)
public:
    static constexpr Int VIEWPORT_SIZE = ViewportShadowTable::VIEWPORT_SIZE;
    static constexpr Vector2i CENTER = Vector2i(5, 5);
    static constexpr Int CELL_COUNT = VIEWPORT_SIZE * VIEWPORT_SIZE;
    static constexpr Int SHADOW_TILE_VALUE = ViewportShadowTable::SHADOW_TILE_VALUE;
    // Platzhalter fuer Felder ausserhalb der Karte. Sie werden ohnehin nie
    // gezeichnet; sie zaehlen aber als sichtbehindernd, weil das Original an
    // dieser Stelle faktisch dasselbe Ergebnis liefert -- im live gemessenen
    // Mubrak-Puffer (Analyse Abschnitt 6) stand ausserhalb der Karte
    // durchgehend Tile 20.
    static constexpr Int OUT_OF_BOUNDS_TILE_VALUE = SHADOW_TILE_VALUE;

    // Die Tabelle einmal je Sitzung laden statt bei jedem Bildaufbau. Anders als
    // bei WorldTileTypes ist das hier unbedenklich: zwischengespeichert werden
    // nur zwei PackedInt32Array/Array[int] mit Ganzzahlen, keine RefCounted-
    // Objekte mit Feldern (das dort beobachtete Problem betraf genau solche).
    static PackedInt32Array& _pairs();
    static TypedArray<Int>& _blocking_values();
    static bool& _loaded();

    static void _ensure_loaded();
    static void reset_cache();
    static TypedArray<Int> get_blocking_tile_values();
    static PackedInt32Array shadow_cells(PackedInt32Array cells);
    static PackedByteArray build_visible_flags(PackedInt32Array shadowed);
    static Ref<ViewportVisibility> compute(Vector2i center_position, Callable tile_reader, Callable is_inside);
    static Ref<ViewportVisibility> compute_for_city(Ref<CityMapData> map_data, Vector2i player_position);
};

}  // namespace ddd
