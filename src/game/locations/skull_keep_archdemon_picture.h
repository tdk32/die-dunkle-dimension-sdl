// Uebersetzt aus scripts/locations/skull_keep_archdemon_picture.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngameScreen;

// Der Auftritt des Erzdaemons, `twnq` Z. 301-318 (Abweichung Nr. 507): die
// Augen des Schaedels gluehen auf, zwei drehende Sterne fliegen aus ihnen auf
// den Spieler, dann Trefferzeichen und roter Blitz.
//
// Reine Darstellung. Schaden, Text und Eingabesperre liegen beim Controller,
// der auf `play()` wartet. Liegt im Kartenausschnitt ueber den Figuren.
class SkullKeepArchdemonPicture : public Node2D {
    DDD_CLASS(SkullKeepArchdemonPicture, Node2D)
public:
    inline static const String STAR_PATH = "res://assets/generated/skull_keep/archdemon_star_block_%d.png"_s;
    // Die Spritebloecke aus `K=15 ... K=78-K` (Z. 306/312).
    static const TypedArray<Int>& STAR_BLOCKS();
    // Zeiten ab Z. 300, am 2026-12-26 zyklengenau im laufenden `twnq` gemessen.
    static constexpr double EYES_LIGHT_RED_AT = 0.16;
    static constexpr double EYES_YELLOW_AT = 0.5;
    static constexpr double STARS_AT = 0.82;
    static constexpr double ATTACK_SOUND_AT = 0.855;
    static constexpr double FLIGHT_AT = 1.18;
    static constexpr double FLIGHT_STEP_SECONDS = 0.0906;
    static constexpr double MARKER_AT = 2.66;
    static constexpr double FLASH_AT = 2.68;
    static constexpr double HIT_SOUND_AT = 2.699;
    static constexpr double FLASH_ENDS_AT = 2.85;
    // `POKE51204`/`POKE51208`: 10, dann 7, dann zurueck auf 2 (Z. 301/302/306).
    static constexpr Int EYES_LIGHT_RED = 10;
    static constexpr Int EYES_YELLOW = 7;
    static constexpr Int EYES_REST = 2;
    // Z. 314 `POKE892,22:POKE51222,7`, Z. 316 `POKEV+33,10`.
    static constexpr Int MARKER_TILE = 22;
    static constexpr Int MARKER_COLOR = 7;
    static constexpr Int FLASH_COLOR = 10;
    // Z. 304 `POKEV,352-X*16:POKEV+2,400-X*16:POKEV+1,170-16*Y`, umgerechnet auf
    // den Kartenausschnitt (VIC-Nullpunkt 24|50, Ausschnitt ab 8|8): die Sterne
    // stehen auf den Kartenfeldern (15|2) und (18|2) -- den Augen.
    static const TypedArray<Vector2i>& EYE_CELLS();
    static constexpr Int CELL_PIXELS = 16;
    // `FORI=16TO0STEP-1` (Z. 310).
    static constexpr Int FLIGHT_STEPS = 16;

    // Faktor auf alle Zeiten; `0.0` laesst die Folge ohne jedes `await` laufen.
    double delay_scale = 1.0;
    TypedArray<Ref<Sprite2D>> _stars;
    double _clock = 0.0;

    void _init();
    void _process(double delta) override;
    Task<bool> play(
        Ref<IngameScreen> screen, Ref<TileMapLayer> actor_layer, Callable tile_data, Vector2i marker_coords, Vector2i player_cell,
        Vector2i viewport_origin);
    TypedArray<Ref<Sprite2D>> get_stars();
    Task<bool> _until(double seconds);
    void _color_eyes(Callable tile_data, Int color_index);
    void _place_stars(Int step, Vector2i player_cell, Vector2i viewport_origin);
    void _show_marker(Ref<TileMapLayer> layer, Ref<TileData> data, Vector2i cell, Vector2i coords);
    void _set_paper(Ref<IngameScreen> screen, Int color_index);
};

}  // namespace ddd
