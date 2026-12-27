// Uebersetzt aus scripts/world/world_monster_service.gd
#pragma once

#include "engine/engine.h"
#include "game/world/world_monster_slot.h"

namespace ddd {

class CharacterData;
class MapData;
class WorldMonsterSlot;
class WorldMonsterState;

// Wandernde Weltkarten-Gegner: Erscheinen, Verfolgung, Verschwinden.
//
// Vollstaendig belegt in `docs/world_map_monster_pursuit_analysis.md`
// (Assembler-Listing `ddd.asmb.asm` + BASIC-Treiber, live in VICE
// verifiziert). Reine Logikklasse: kein Node, kein Zeichnen, kein
// GameState-Zugriff -- `WorldMapView` ruft `advance()` einmal pro Zug auf.
//
// ABGRENZUNG: Das hier ist NICHT die terraingebundene Sofortbegegnung aus
// `WorldEncounterRoller` (docs/world_encounter_analysis.md). Beide Systeme
// laufen im Original unabhaengig nebeneinander -- dieses erzeugt sichtbare
// Gegner auf der Karte, jenes wuerfelt einen Kampf ohne Vorwarnung.
class WorldMonsterService : public RefCounted {
    DDD_CLASS(WorldMonsterService, RefCounted)
public:
    // Struktur kommt aus WorldMonsterSlot (Einbahnverweis, siehe dortiger
    // Kommentar zum Ladezyklus): 10 Plaetze, Kachel-ID = Index + 32.
    static constexpr Int SLOT_COUNT = WorldMonsterSlot::SLOT_COUNT;
    static constexpr Int TILE_ID_OFFSET = WorldMonsterSlot::TILE_ID_OFFSET;
    // Die drei gestaffelten Reichweiten (Analyse Abschnitt 5) -- bewusst DREI
    // verschiedene Werte, nicht ein gemeinsamer "Rahmen":
    static constexpr Int DRAW_RANGE = 5;         // l13DA: nur innerhalb +-5 gezeichnet (Sichtfenster)
    static constexpr Int PURSUIT_RANGE = 6;      // l1429: nur innerhalb +-6 bewegt sich der Gegner
    static constexpr Int DESPAWN_DISTANCE = 16;  // l14C3/u176E: exakt bei 16 wird der Slot geloescht
    // Spawn-Zeitfilter (l16A1): `lda $DC04 : and #<maske> : bne raus`.
    //
    // Das Maskenbyte ist KEINE Konstante -- es wird zur Laufzeit in den
    // Maschinencode gepatcht. `ddd.twna.prg` Z. 0-2, beim Betreten der
    // Weltkarte:
    //
    //   0 GOSUB471:K=.:J=INT((SU-1)/3.3):IFJTHENFORI=1TOJ:K=K+2^(8-I):NEXT
    //   1 POKE5797,KAND240:IFSU>17THENPOKE5797,224:IFSU=21THENPOKE5797,192
    //   2 IFSU=1THENPOKE5797,128
    //
    // `5797` = `$16A5` ist das Operandenbyte des `and #$xx`, und `SU` ist
    // `PEEK(49241)` = die **Charakterstufe** (Z. 468). Der Spawnversuch laeuft,
    // wenn `($DC04 AND maske) = 0` -- die Trefferquote ist also
    // `1 / 2^(gesetzte Maskenbits)`:
    //
    //   Stufe  1     $80   jeder 2. Zug
    //   Stufe  2-4   $00   JEDER Zug
    //   Stufe  5-7   $80   jeder 2. Zug
    //   Stufe  8-10  $C0   jeder 4. Zug
    //   Stufe 11-14  $E0   jeder 8. Zug
    //   Stufe 15-17  $F0   jeder 16. Zug
    //   Stufe 18-20  $E0   jeder 8. Zug
    //   Stufe 21     $C0   jeder 4. Zug
    //   Stufe 22+    $E0   jeder 8. Zug
    //
    // Niedrige Stufen treffen also staendig auf Gegner (die das Stufengate
    // ohnehin auf schwache Typen beschraenkt), hohe Stufen selten.
    //
    // Live in VICE gemessen (siehe docs/world_map_monster_pursuit_analysis.md
    // Abschnitt 3.1): Maske `$80` -> 112 von 237 Zuegen (47,3 %), Maske `$00`
    // -> 13 von 13 (100 %). Der Port hatte vorher fest 1/16 -- das gilt im
    // Original nur fuer die Stufen 15-17.
    //
    // ABWEICHUNG (dokumentiert): das Original friert die Maske beim Betreten
    // der Weltkarte ein und rechnet sie erst beim naechsten Betreten neu. Dieser
    // Port leitet sie in jedem Zug aus der aktuellen Stufe ab; der Unterschied
    // zeigt sich nur, wenn man aufsteigt, ohne zwischendurch einen Ort zu
    // betreten.
    static constexpr Int SPAWN_MASK_HIGH_LEVEL = 224;  // Z. 1: `IFSU>17`
    static constexpr Int SPAWN_MASK_LEVEL_21 = 192;    // Z. 1: `IFSU=21`
    static constexpr Int SPAWN_MASK_LEVEL_1 = 128;     // Z. 2: `IFSU=1`
    // Gegnerauswahl: `($D012 & $3F)` = 0..63, Werte >= 38 verwerfen den Spawn
    // ersatzlos (`cmp #$26 : bpl`). Die Verwerfungsrate ist Teil der
    // Original-Spawnrate und wird deshalb nachgebildet, nicht wegoptimiert.
    static constexpr Int ENEMY_ROLL_RANGE = 64;
    static constexpr Int ENEMY_COUNT = 38;
    // Startposition: eine Achse wird auf +-5 gezwungen (Rand des Sichtfensters).
    static constexpr Int SPAWN_EDGE = 5;
    // Bewegungsarten (Originaltabelle 50938).
    static constexpr Int MOVEMENT_LAND = 0;
    static constexpr Int MOVEMENT_WATER = 1;
    static constexpr Int MOVEMENT_AIR = 2;
    // Kachelgrenzen der Terrainregeln (Analyse Abschnitt 6).
    static constexpr Int WATER_TILE_LIMIT = 3;     // Kacheln 0-2 = Wasser
    static constexpr Int LAND_SPAWN_LIMIT = 9;     // Spawn an Land nur auf 3..8
    static constexpr Int SPAWN_TILE_LIMIT = 20;    // ab 20 beginnen Orte/Marker -- dort kein Spawn
    static constexpr Int PLAYER_TILE = 27;         // `$11BD ADC #$1A`: Figuren stehen als 27-31 im Puffer
    static constexpr Int VIEW_SIZE = 11;           // Kantenlaenge des Kartenpuffers
    static constexpr Int WATER_COUNTER_CELL = -4;  // `$033C`, vier Zellen vor dem Puffer
    static constexpr Int WATER_COUNTER_MAX = 12;
    static constexpr Int TILE_MOUNTAIN = 9;
    static constexpr Int TILE_LAVA = 10;

    class TurnResult : public RefCounted {
        DDD_CLASS(WorldMonsterService::TurnResult, RefCounted)
    public:
        Ref<WorldMonsterSlot> spawned_slot;
        Int despawned_count = 0;
        Int moved_count = 0;
        Ref<WorldMonsterSlot> contact_slot;
        Int spawn_attempt_movement_type = -1;

        bool has_contact();
    };

    static Int spawn_mask_for_level(Int level);
    static Int spawn_chance_denominator_for_level(Int level);
    static void begin_world_map_session(Ref<WorldMonsterState> state, Ref<CharacterData> character);
    static Ref<WorldMonsterService::TurnResult> advance(
        Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, Ref<CharacterData> character,
        Ref<RandomNumberGenerator> rng, TypedArray<Vector2i> vehicle_cells = TypedArray<Vector2i>());
    static Int shift_offsets_after_player_step(Ref<WorldMonsterState> state, Vector2i direction);
    static Int clear_contact_slots(Ref<WorldMonsterState> state);
    static Int _despawn_out_of_range(Ref<WorldMonsterState> state);
    static Int _pursue(
        Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, TypedArray<Vector2i> vehicle_cells,
        Ref<RandomNumberGenerator> rng);
    static bool _can_enter(
        Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, Ref<WorldMonsterSlot> slot, Vector2i target_offset,
        TypedArray<Vector2i> vehicle_cells, Ref<RandomNumberGenerator> rng);
    static Int _buffer_tile(
        Ref<MapData> map_data, Vector2i player_position, Vector2i offset, TypedArray<Vector2i> vehicle_cells,
        Ref<RandomNumberGenerator> rng);
    static Int _ring_tile(Ref<MapData> map_data, Vector2i position);
    static bool can_move_onto(Int movement_type, Int tile_id);
    static bool can_spawn_onto(Int movement_type, Int tile_id);
    static Ref<WorldMonsterSlot> _try_spawn(
        Ref<WorldMonsterState> state, Ref<MapData> map_data, Vector2i player_position, Ref<CharacterData> character,
        Ref<RandomNumberGenerator> rng, Ref<WorldMonsterService::TurnResult> result, TypedArray<Vector2i> vehicle_cells);
    static Vector2i _roll_spawn_offset(Ref<RandomNumberGenerator> rng);
    static Int _tile_at(Ref<MapData> map_data, Vector2i position);
    static TypedArray<Ref<WorldMonsterSlot>> visible_slots(Ref<WorldMonsterState> state);
};

}  // namespace ddd
