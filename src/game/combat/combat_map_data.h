// Uebersetzt aus scripts/combat/combat_map_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer ein statisches 11x11-Kampffeld (siehe
// docs/combat_screen_analysis.md Abschnitt 3: das Kampffeld ist derselbe
// 11x11-Puffer wie die Aussenwelt). Enthaelt keine Bewegungslogik -- nur
// Terrain, Spawnkandidaten und Belegung fuer die statische Darstellung
// (Aufgabenstufe 3).
class CombatMapData : public RefCounted {
    DDD_CLASS(CombatMapData, RefCounted)
public:
    static constexpr Int WIDTH = 11;
    static constexpr Int HEIGHT = 11;
    static constexpr Int DEFAULT_TILE_SIZE = 16;

    Int width = WIDTH;
    Int height = HEIGHT;
    Int tile_size = DEFAULT_TILE_SIZE;
    // [y][x] = WorldTileTypes.Id-kompatible Terrain-Tile-ID, ODER (nur fuer
    // die generischen Terrain-Vorlagen Buschland/Wald/Sumpf/Sand/Huegel, siehe
    // CombatMapLoader) eine kampf-eigene Dekor-Kachel-ID ohne WorldTileTypes-
    // Entsprechung (24/25/70, siehe assets/combat/tiles/combat_tiles.json).
    TypedArray<PackedInt32Array> tiles;
    // Terrain-ID der Aussenweltposition, die die Begegnung ausgeloest hat
    // (WorldEncounterData.terrain_id) -- nicht zwingend identisch mit den
    // tatsaechlich im Kampffeld gezeigten Tiles (siehe map_variant_id).
    Int terrain_id = -1;
    // "bridge" | "water" | "forest" | "bush" | "swamp" | "desert" | "hills" |
    // "default" (siehe CombatMapLoader).
    String map_variant_id;
    // Immer "procedural_fill" (siehe CombatMapLoader -- JEDES Kampffeld wird
    // vollstaendig prozedural erzeugt, kein Bezug zum Weltkarten-Ausschnitt;
    // "generated" ist fuer eine spaetere echte Zufallskartenerzeugung
    // reserviert, aktuell nicht verwendet).
    String source_type;
    TypedArray<Vector2i> player_spawn_candidates;
    TypedArray<Vector2i> enemy_spawn_candidates;
    // Zellen, die keine weitere Figur aufnehmen duerfen (aktuell: platzierte
    // Wasser-Hindernisse in der Wasser-Vorlage, siehe CombatMapLoader).
    TypedArray<Vector2i> blocked_cells;
    // Nicht belegt (docs/combat_screen_analysis.md Abschnitt 12: kein
    // Fernkampf-Flugbahnsystem im Original gefunden) -- bleibt immer leer.
    TypedArray<Vector2i> projectile_blocking_cells;
    Dictionary metadata;

    bool is_inside(Vector2i position);
    Int get_tile(Vector2i position);
    bool is_walkable(Vector2i position);
    bool blocks_projectile(Vector2i position);
    TypedArray<Vector2i> get_player_spawn_candidates();
    TypedArray<Vector2i> get_enemy_spawn_candidates();
};

}  // namespace ddd
