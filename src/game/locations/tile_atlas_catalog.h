// Uebersetzt aus scripts/locations/tile_atlas_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Gemeinsamer Vertrag fuer alle Tile-Atlas-Kataloge (Staedte, Magierorden,
// kuenftige Sonderbereiche): liefert die Atlas-Koordinate eines Original-
// Tiles innerhalb einer geladenen Karte. Existiert ausschliesslich, damit
// CityMapRenderer.draw() nicht an einen einzelnen Katalogtyp gebunden ist
// (siehe docs/magic_orders_and_spell_learning_analysis.md Abschnitt 2,
// Stufe-3-Architekturentscheidung: bestehende generische Komponenten
// erweitern statt eine zweite Kartenarchitektur zu bauen). Enthaelt selbst
// keine Ladefunktion -- jede Unterklasse (CityTileCatalog,
// MagicOrderTileCatalog, ...) bringt ihre eigenen Pfade/ihr eigenes
// JSON-Format mit.
//
// **Die Grundfarben der laufzeitumgefaerbten Kacheln (Abweichung Nr. 256).**
// Godots `TileData.modulate` multipliziert. Eine Kachel, deren Farbe der
// Ortstreiber waehrend des Spiels umschreibt (`POKE $C800+n` ausserhalb der
// Startzeilen), kann die Zielfarbe nur treffen, wenn sie WEISS im Atlas
// liegt -- Gelb aus Rot gibt es multiplikativ nicht. Die Extraktoren
// zeichnen sie deshalb weiss und kennzeichnen sie im Katalog
// (`runtime_recoloured`); ihre Grundfarbe steht unveraendert als
// `color_index` daneben. `apply_base_colors()` setzt sie beim Laden --
// ohne diesen Schritt stuende ein weisser Fleck auf der Karte.
class TileAtlasCatalog : public RefCounted {
    DDD_CLASS(TileAtlasCatalog, RefCounted)
public:
    // Wasser, Lava und Zaubermauer laufen in Tempel, Turm, Schaedelfeste und Burg
    // Fulgar wie in den Staedten (Nr. 378): eine Basiszeile und die Bilder darunter.
    static constexpr Int ANIMATED_ROWS_PER_BLOCK = 16;

    // location_id -> { tile_id: color_index }
    Dictionary _base_color_index_by_location;

    virtual Vector2i get_atlas_coords(String _id, Int _tile_id);
    void collect_base_colors(String location_id, Dictionary tiles);
    Dictionary get_base_color_indices(String location_id);
    Int apply_base_colors(Ref<TileSet> tile_set, String location_id, Int source_id = 0);
};

}  // namespace ddd
