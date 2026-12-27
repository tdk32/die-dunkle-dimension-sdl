// Uebersetzt aus scripts/locations/skull_keep_combat_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SkullKeepCombatBeat;
class SkullKeepGuardian;

// Reine Kampflogik des Waechterkampfs der Schaedelfeste
// (ddd.twnq.prg Z. 400-664, siehe docs/skull_keep_analysis.md Abschnitt 3).
// Keine UI, keine Szenenkenntnis -- der Controller ruft nur auf und stellt
// die zurueckgegebenen Zeilen dar.
//
// Alle Zufallswuerfe laufen ueber einen injizierbaren
// RandomNumberGenerator, damit die Originalformeln testbar sind.
// `FNR(X)` des Originals ist `INT(X*RND(TI))+1`, also 1..X.
class SkullKeepCombatService : public RefCounted {
    DDD_CLASS(SkullKeepCombatService, RefCounted)
public:
    // Z. 102: `IFQ0=11ANDFNR(21)=7GOTO400` -- ein Wurf je Zug auf Gangkacheln.
    // Die Referenzauflage wuerfelt dort `FNR(16)`, die G64 `FNR(21)`: die
    // Waechter greifen seltener an (6,25 % statt 4,76 % je Zug). Uebernommen
    // am 2026-08-23, Abweichung Nr. 173 -- das Handbuch nennt keine
    // Begegnungsraten, die erste Ausnahme der Projektregel greift nicht.
    static constexpr Int AMBUSH_DENOMINATOR = 21;
    static constexpr Int AMBUSH_HIT_VALUE = 7;
    // Z. 422: Startversatz `FNR(9)-5`, also -4..+4.
    static constexpr Int SPAWN_SPREAD = 9;
    static constexpr Int SPAWN_OFFSET = -5;
    // Z. 422: Waechter erscheinen ausschliesslich auf Gangkacheln.
    static constexpr Int CORRIDOR_TILE = 11;
    // Z. 600: `IFPEEK(49246)<18GOTO570`.
    static constexpr Int MINIMUM_WEAPON_INDEX = 18;
    // Z. 420: `MN=FNR(8)+2`.
    static constexpr Int GROUP_SIZE_SPREAD = 8;
    static constexpr Int GROUP_SIZE_OFFSET = 2;
    // Z. 422 wuerfelt neu, bis das Feld passt. Im Original ist das eine
    // Endlosschleife; hier begrenzt, damit ein pathologisches Kartenraster
    // nicht haengt.
    static constexpr Int MAX_SPAWN_ATTEMPTS = 200;
    // Z. 412-416.
    static const TypedArray<String>& PHANTOM_ANNOUNCEMENT();
    static const TypedArray<String>& GOLEM_ANNOUNCEMENT();
    // Z. 400 / 404.
    static const TypedArray<String>& AMBUSH_LINES();
    inline static const String CONFLICT_LINE = "--- KONFLIKT ---"_s;
    // Z. 570-571.
    static const TypedArray<String>& WEAPON_TOO_WEAK_LINES();
    // Z. 521-522.
    static const TypedArray<String>& MAGIC_ABSORBED_LINES();
    // Z. 612 / 627 / 623.
    inline static const String MISSED_DIRECTION_LINE = "DANEBEN!"_s;
    inline static const String PARRIED_LINE = "PARIERT!"_s;
    inline static const String MISSED_LINE = "VERFEHLT!"_s;
    // Z. 632-633.
    inline static const String LUCKY_HIT_LINE = "GLÜCKSTREFFER!"_s;
    inline static const String GOOD_HIT_LINE = "GUTER TREFFER!"_s;
    // Z. 646-655.
    inline static const String KILLED_LINE = "GETÖTET!"_s;
    static const TypedArray<Dictionary>& CONDITION_LINES();
    inline static const String NEARLY_DEAD_LINE = "FAST SCHON TOT"_s;
    // Z. 1010: sobald kein Waechter mehr lebt.
    inline static const String VICTORY_LINE = "---- SIEG! ----"_s;
    // Z. 13100-13110: `L=8+MA*2`. Der Schreibfehler "ERHÄLST" steht so im
    // Original (ddd.twnq.prg Z. 13100) und bleibt erhalten.
    inline static const String EXPERIENCE_LINE = "DU ERHÄLST"_s;
    // --- Gegenzug (Z. 1000-1236) ------------------------------------------------

    // Z. 1100: `IFABS(X(N))<2ANDABS(Y(N))<2GOTO1200` -- wer daneben steht,
    // greift an, statt zu laufen.
    static constexpr Int ATTACK_RANGE = 2;
    // Z. 1130: `IFABS(Y(N))>4ORABS(X(N))>4` -- wer weiter weg ist, verliert den
    // Spieler und verschwindet. Das ist die einzige Art, wie ein Waechter den
    // Kampf verlaesst, ohne getoetet zu werden.
    static constexpr Int SIGHT_DISTANCE = 4;
    // Z. 1202: `IFFNR(20)<13+4*MA` -- 12/20 fuer Phantome, 16/20 fuer Golems.
    static constexpr Int ATTACK_THRESHOLD = 13;
    static constexpr Int ATTACK_THRESHOLD_PER_KIND = 4;
    // Z. 1224: `Z=22+MA*5:Z=Z-FNR(Z/3.5)`.
    static constexpr Int MONSTER_DAMAGE_BASE = 22;
    static constexpr Int MONSTER_DAMAGE_PER_KIND = 5;
    static constexpr double MONSTER_DAMAGE_DIVISOR = 3.5;
    // Z. 1226: `Z=Z-RS+(RS=6)`. Anders als beim Erzdaemon (Z. 318) steht der
    // Ausdruck hier auf dem SCHADEN -- Ruestung senkt ihn also, wie man es
    // erwartet, und MAG. RUESTUNG gibt einen Punkt extra.
    static constexpr Int MAGIC_ARMOR_INDEX = 6;
    // Z. 1226/1228/1230.
    inline static const String MONSTER_HIT_LINE = "%s HAT DICH"_s;
    inline static const String LIGHT_HIT_LINE = "LEICHT"_s;
    inline static const String HEAVY_HIT_LINE = "SCHWER"_s;
    inline static const String HIT_TAIL_LINE = "GETROFFEN!"_s;
    static constexpr Int HEAVY_HIT_THRESHOLD = 13;
    // Z. 1214.
    inline static const String PLAYER_PARRIES_LINE = "DU PARIERST!"_s;
    // Z. 1300-1310: vier Ausweichrichtungen, danach gibt der Waechter auf.
    static constexpr Int EVASION_DIRECTIONS = 4;
    // Z. 13022/13024 mit `K=MA+1`: "EIN PHANTOM HAT / DICH GETÖTET."
    static const TypedArray<String>& DEATH_SOURCE_NAMES();
    // Die Klaenge des Gegenzugs.
    inline static const String SOUND_MONSTER_STEPS = "skull_keep_monster_steps"_s;
    inline static const String SOUND_MONSTER_ATTACKS = "skull_keep_monster_attacks"_s;
    inline static const String SOUND_PLAYER_PARRIES = "skull_keep_player_parries"_s;
    inline static const String SOUND_MONSTER_HITS = "skull_keep_monster_hits"_s;
    // Die Klaenge des Waechterkampfs (data/audio/sound_effect_events.json).
    //
    // Der Hieb haengt an der RICHTUNGSWAHL, nicht am getroffenen Waechter: Z. 610
    // ruft `GOSUB580` noch vor der Pruefung, ob dort ueberhaupt einer steht --
    // deshalb klingt er auch bei "DANEBEN!". Den Rest entscheidet der Ausgang.
    inline static const String SOUND_PLAYER_ATTACKS = "skull_keep_player_attacks"_s;
    inline static const String SOUND_MONSTER_PARRIES = "skull_keep_monster_parries"_s;
    inline static const String SOUND_PLAYER_HITS = "skull_keep_player_hits"_s;
    inline static const String SOUND_GOLEM_CRUMBLES = "skull_keep_golem_crumbles"_s;

    static Int _roll(Ref<RandomNumberGenerator> rng, Int sides);
    static bool should_ambush(Int tile_id, Ref<RandomNumberGenerator> rng);
    static TypedArray<Ref<SkullKeepGuardian>> spawn_group(Ref<RandomNumberGenerator> rng, Callable is_corridor);
    static Array announcement_lines(Int kind);
    static bool can_attack(Ref<CharacterData> character);
    static Dictionary resolve_attack(
        Ref<SkullKeepGuardian> guardian, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng,
        TypedArray<Ref<SkullKeepGuardian>> group = TypedArray<Ref<SkullKeepGuardian>>());
    static Dictionary _attack_result(String outcome, TypedArray<Ref<SkullKeepCombatBeat>> beats, Int damage);
    static String condition_line(Ref<SkullKeepGuardian> guardian);
    static void shift_guardians(TypedArray<Ref<SkullKeepGuardian>> guardians, Vector2i direction);
    static Ref<SkullKeepGuardian> guardian_at(TypedArray<Ref<SkullKeepGuardian>> guardians, Vector2i offset);
    static Int experience_for(Int kind);
    static bool is_visible(Ref<SkullKeepGuardian> guardian);
    static Dictionary resolve_guardian_turn(
        TypedArray<Ref<SkullKeepGuardian>> guardians, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Callable is_free);
    static Dictionary _turn_result(TypedArray<Ref<SkullKeepCombatBeat>> beats, Int damage, Int killer_kind, bool victory);
    static bool _move_guardian(Ref<SkullKeepGuardian> guardian, Ref<RandomNumberGenerator> rng, Callable is_free);
    static bool _evade(Ref<SkullKeepGuardian> guardian, Ref<RandomNumberGenerator> rng, Callable is_free);
    static Dictionary _resolve_guardian_attack(
        Ref<SkullKeepGuardian> guardian, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng,
        TypedArray<Ref<SkullKeepGuardian>> group = TypedArray<Ref<SkullKeepGuardian>>());
    static Int monster_damage(Int kind, Int armor_index, Ref<RandomNumberGenerator> rng);
    static String death_source_name(Int kind);
    static Int living_count(TypedArray<Ref<SkullKeepGuardian>> guardians);
};

}  // namespace ddd
