// Uebersetzt aus scripts/locations/skull_keep_combat_beat.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SkullKeepGuardian;

// Ein Bild des Waechterkampfs (`twnq` Z. 580-664 und 1000-1236): Zeichen auf
// einem Feld, Klang und Text, die im Original zusammen erscheinen, und wie
// lange es steht (Abweichung Nr. 508).
class SkullKeepCombatBeat : public RefCounted {
    DDD_CLASS(SkullKeepCombatBeat, RefCounted)
public:
    // Z. 580/1200 `POKE...,87`: das Zeichen des Hiebs. Z. 626/630/1212/1220
    // `POKE...,22`: Parade und Treffer. Z. 662 `POKEH,98`: der Golem zerfaellt.
    static constexpr Int TILE_NONE = -1;
    static constexpr Int TILE_STRIKE = 87;
    static constexpr Int TILE_IMPACT = 22;
    static constexpr Int TILE_CRUMBLE = 98;
    static constexpr Int COLOR_KEEP = -1;
    static constexpr Int COLOR_PLAYER_STRIKE = 1;
    static constexpr Int COLOR_MONSTER_STRIKE = 7;
    static constexpr Int COLOR_PARRY = 4;
    static constexpr Int COLOR_HIT = 10;
    // Am 2026-12-26 zyklengenau im laufenden `twnq` gemessen, je ueber 20-500
    // Zuege. Ohne die 0,74 s, die `GOSUB10000` nach einem Treffer am Statusfeld
    // schreibt.
    static constexpr double PLAYER_STRIKE_SECONDS = 0.232;
    static constexpr double MISS_PAUSE_SECONDS = 0.053;
    static constexpr double RESULT_PAUSE_SECONDS = 0.084;
    static constexpr double MONSTER_PARRIES_SECONDS = 0.116;
    static constexpr double PLAYER_HITS_SECONDS = 0.158;
    static constexpr double CONDITION_SECONDS = 0.084;
    static constexpr double CRUMBLE_SECONDS = 0.38;
    static constexpr double MONSTER_STRIKE_SECONDS = 0.201;
    static constexpr double PLAYER_PARRIES_SECONDS = 0.127;
    static constexpr double MONSTER_HITS_SECONDS = 0.127;
    static constexpr double MONSTER_HIT_TEXT_SECONDS = 0.137;
    static constexpr double AFTER_MONSTER_SECONDS = 0.063;
    static constexpr double STEP_SECONDS = 0.253;

    Int tile = TILE_NONE;
    Int color_index = COLOR_KEEP;
    // Versatz des Zeichens zur Figur.
    Vector2i offset = Vector2i::ZERO;
    String sound;
    TypedArray<String> lines;
    double seconds = 0.0;
    // Wo waehrend dieses Bildes die sichtbaren Waechter stehen.
    TypedArray<Vector2i> visible_offsets;
    // Vitalitaet nach diesem Bild; `-1`: unveraendert.
    Int vitality = -1;
    bool is_step = false;

    static Ref<SkullKeepCombatBeat> pause(TypedArray<Ref<SkullKeepGuardian>> guardians, double duration);
    static Ref<SkullKeepCombatBeat> marker(
        TypedArray<Ref<SkullKeepGuardian>> guardians, Vector2i at, Int tile_id, Int color, String sound_id, double duration);
    Ref<SkullKeepCombatBeat> say(TypedArray<String> text);
    static TypedArray<String> all_lines(TypedArray<Ref<SkullKeepCombatBeat>> beats);
    static TypedArray<String> all_sounds(TypedArray<Ref<SkullKeepCombatBeat>> beats);
};

}  // namespace ddd
