// Uebersetzt aus scripts/combat/enemy_group_composition_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class EnemyGroupComposition;

// Original-Populationsroutine `GOSUB504` (ddd.twna.prg Z. 504-514): wie gross
// eine Gegnergruppe ist und aus welchen Gegnerarten sie besteht. Reine Logik --
// kein Node, kein UI, keine Platzierung (die machen CombatMapLoader-Zonen und
// CombatState), keine Kampfwerte (die kommen aus CombatEnemyStats).
//
// Vollstaendige Quellenbelege je Regel: docs/mixed_enemy_groups_analysis.md.
//
// Warum dieser Dienst und nicht WorldEncounterRoller: Die Typmischung braucht
// das **Kampffeld** (Z. 504 `L`, Z. 512 `PEEK(832)`), das erst existiert,
// nachdem CombatMapLoader die Vorlage gebaut hat. Im Original liegt `GOSUB504`
// genau deshalb hinter der Terrainerzeugung (`SYS5782`). Die Gruppengroesse
// haengt dagegen nur von der Spielerstufe ab und wird bereits auf der
// Weltkarte gewuerfelt (WorldEncounterData.enemy_count) -- deshalb steht
// roll_group_size() hier zwar mit, wird aber von dort aufgerufen.
class EnemyGroupCompositionService : public RefCounted {
    DDD_CLASS(EnemyGroupCompositionService, RefCounted)
public:
    // Z. 504 `MZ=INT(SQR(SU)*1.74*RND(TI))`.
    static constexpr double GROUP_SIZE_FACTOR = 1.74;
    // Z. 504 `FORI=0TO10:G(I)=0`: das Giftfaktorfeld hat 11 Plaetze und ist damit
    // die harte Obergrenze. Faktisch erreicht die Formel nur 8 (SQR(21)*1.74 =
    // 7.97, plus 1 fuer die 0-basierte Zaehlung).
    static constexpr Int MAX_GROUP_SLOTS = 11;
    // Z. 504 `IFL=11ANDK=22`: Bruecke + TROLL bleibt unvermischt.
    static constexpr Int BRIDGE_UNIFORM_PRIMARY_INDEX = 22;
    // Z. 505 `IFK<>2GOTO508`: Leittyp 2 (PIRATENSCHIFF) hat einen eigenen Zweig.
    static constexpr Int WATER_PRIMARY_INDEX = 2;
    // Z. 506 `M(I)=34` / `M(I)=36`: Grundbesetzung RAEUBER, Beimischung ZAUBERER.
    static constexpr Int WATER_MEMBER_INDEX = 34;
    static constexpr Int WATER_WIZARD_INDEX = 36;
    // Z. 506 `IFSU>8ANDRND(TI)<.25`: je Mitglied, nicht je Gruppe. Die
    // Mindeststufe der Tabelle (Index 36: 10) wird hier bewusst NICHT geprueft --
    // das Original tut es auch nicht (Analyse Abschnitt 3.2, Nebenbefund).
    static constexpr Int WATER_WIZARD_MINIMUM_LEVEL = 9;
    static constexpr double WATER_WIZARD_CHANCE = 0.25;
    // Z. 506: `M$(34)="PIRAT"` gilt nur fuer die Dauer dieses Kampfes; Z. 150
    // (Flucht) und Z. 157 (Sieg) setzen den Namen auf "RÄUBER" zurueck. Im Port
    // wird der Name deshalb nicht in den Katalogdaten geaendert, sondern nur beim
    // Kampfaufbau ueberschrieben.
    static const Dictionary& WATER_DISPLAY_NAME_OVERRIDES();
    // Z. 511 `IFZ=2GOTO510`: Index 2 kommt als Gruppenmitglied nie vor.
    static constexpr Int EXCLUDED_FILLER_INDEX = 2;
    // Tiles 0-2 sind Wasser, ab 3 Land (WorldTileTypes.Id) -- dieselbe Grenze wie
    // in den Original-Platzierungspruefungen Z. 517/518 und in Z. 512
    // (`IFPEEK(832)>2`).
    static constexpr Int WATER_TILE_MAXIMUM = 2;
    // Portsicherung: die Ablehnungsstichprobe Z. 510-513 hat im Original kein
    // Abbruchkriterium (siehe Analyse Abschnitt 4). Sie terminiert dort, weil der
    // Leittyp selbst alle Bedingungen erfuellt -- ausser wenn er ueberstuft ist
    // (Z. 508 prueft `K` nicht gegen die Mindeststufe). Statt einer potenziell
    // endlosen Schleife wird nach diesem Budget der Leittyp eingesetzt und in
    // EnemyGroupComposition.fallback_member_count gezaehlt.
    static constexpr Int FILLER_DRAW_LIMIT = 512;
    inline static const String MODE_BRIDGE_UNIFORM = "bridge_uniform"_s;
    inline static const String MODE_WATER = "water"_s;
    inline static const String MODE_GENERAL = "general"_s;
    // Leittyp ohne Eintrag in der 38er-Kampfwerttabelle (z. B. Dungeon-Monster mit
    // eigenem Indexraum oder Debug-Platzhalter). Es wird nicht gemischt -- ohne
    // Kategorie/Bewegungsart des Leittyps sind die Aufnahmebedingungen aus
    // Z. 510/513 nicht auswertbar.
    inline static const String MODE_UNIFORM_UNKNOWN_PRIMARY = "uniform_unknown_primary"_s;

    static Int roll_group_size(Int player_level, Ref<RandomNumberGenerator> rng);
    static Int group_size_to_original_mz(Int group_size);
    static Ref<EnemyGroupComposition> compose(
        Int primary_index, Int group_size, Int player_level, Int world_terrain_id, Int top_left_tile_id, Ref<RandomNumberGenerator> rng);
    static String display_name_for(Ref<EnemyGroupComposition> composition, Int member_index, String table_name);
    static Int _required_filler_movement(Dictionary primary_stats, Int top_left_tile_id);
    static Int _draw_filler(
        Int primary_index, Int required_category, Int required_movement, Int player_level, Array table, Ref<RandomNumberGenerator> rng,
        Ref<EnemyGroupComposition> result);
    static Ref<EnemyGroupComposition> _fill_uniform(Ref<EnemyGroupComposition> result, String mode, Int member_index, Int count);
    static Dictionary _table_entry(Array table, Int index);
};

}  // namespace ddd
