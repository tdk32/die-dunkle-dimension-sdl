// Uebersetzt aus scripts/world/world_enemy_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer einen Aussenwelt-Gegnertyp (Tier oder Monster).
// Quelle: docs/turn_and_encounter_system_analysis.md, Abschnitt 2.4/2.5.
// Werte stammen wo immer moeglich aus DDD-Quellcode.bas; wo nur die
// Handbuch-Gegnertabelle vorliegt und der Code abweicht oder schweigt,
// siehe `confidence` und `source_reference`. Kampfwerte (Angriff, Vitalitaet
// etc.) sind bewusst NICHT Teil dieser Klasse -- `combat_data_reference`
// ist nur ein Verweis; die Kampfwerte hat CombatEnemyStats.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 125): "ein Platzhalterverweis fuer
// eine spaetere, hier NICHT IMPLEMENTIERTE Kampfmechanik-Stufe". Die
// Trennung gilt weiter, die Kampfmechanik gibt es laengst.
class WorldEnemyData : public RefCounted {
    DDD_CLASS(WorldEnemyData, RefCounted)
public:
    struct Category {
        static constexpr Int ANIMAL = 0;
        static constexpr Int MONSTER = 1;
    };
    // Bewegungsart des Gegners (Handbuch-Spalte "B": L/S/F), siehe Analyse 2.4.
    struct MovementType {
        static constexpr Int WALK = 0;
        static constexpr Int SWIM = 1;
        static constexpr Int FLY = 2;
    };
    struct Confidence {
        static constexpr Int CONFIRMED = 0;
        static constexpr Int PROBABLE = 1;
        static constexpr Int UNRESOLVED = 2;
    };

    // -1 bedeutet: keine Original-Tabellen-ID bekannt. Reiner Rueckfallwert --
    // seit 2026-08-14 (Nr. 62) traegt ihn KEIN Eintrag in
    // data/enemies/world_enemies.json mehr. Das frueher hier genannte Beispiel
    // ("z. B. bei den terraingebundenen Sonderbegegnungen ohne belegten
    // Tabellenindex") war genau der widerlegte Fall: die drei Sonderbegegnungen
    // haben die Indizes 28/22/26 (Z. 490/492/493 setzen `K` als Erstes).
    Int original_id = -1;
    String name;
    Int category = Category::MONSTER;
    Int movement_type = MovementType::WALK;
    // Mindeststufe des Spielers, ab der dieser Gegner ueberhaupt erscheinen
    // kann. 1 bedeutet "keine Einschraenkung bekannt/noetig".
    Int minimum_level = 1;
    // -1 bedeutet: keine Obergrenze belegt.
    Int maximum_level = -1;
    // WorldTileTypes.Id-Werte. Leeres Array bedeutet "keine Einschraenkung
    // bekannt" -- NICHT gleichbedeutend mit "ueberall erlaubt", siehe
    // WorldEncounterRoller fuer die tatsaechliche Auswertung.
    TypedArray<Int> allowed_terrain_ids;
    TypedArray<Int> forbidden_terrain_ids;
    // WorldTileTypes.TravelMode-Werte, sofern die Begegnung vom Fortbewegungs-
    // mittel des Spielers abhaengt. Leeres Array = keine bekannte Einschraenkung.
    TypedArray<Int> allowed_travel_modes;
    Int minimum_group_size = 1;
    Int maximum_group_size = 1;
    // Gewichtung/Wahrscheinlichkeit dieses Gegners innerhalb einer Begegnung
    // (0.0..1.0). Bedeutung je nach Gegner siehe Analyse 2.5 (z. B. Anteil pro
    // Gruppenmitglied beim ZAUBERER/Index 36 im Wasserzweig,
    // Ausloesewahrscheinlichkeit pro Zug bei den terraingebundenen
    // Sonderbegegnungen). Etikett korrigiert 2026-08-15 (Nr. 64): hier stand
    // "bei der Seeschlange" -- Index 36 ist der ZAUBERER, die echte
    // SEESCHLANGE ist Index 3 und kommt im Wasserzweig nicht vor.
    double encounter_weight = 1.0;
    // Reiner Verweis-Platzhalter fuer eine spaetere Kampfmechanik-Stufe. Enthaelt
    // bewusst keine Kampfwerte (siehe Klassendoku oben).
    String combat_data_reference;
    // Optionaler Verweis auf eine Grafikkachel-ID (z. B. WorldTileTypes-nahe
    // Monster-Grafik-Indizes aus reverse-engineering-dschwen/TILES.md), falls
    // belegt. Leerer String = nicht belegt.
    String graphic_reference;
    // Freitext-Beleghinweis (Quellenzeile/Datei) fuer Nachvollziehbarkeit.
    String source_reference;
    Int confidence = Confidence::UNRESOLVED;
    // Ob dies ein terraingebundener Sondertyp (Sumpf/Bruecke/Wald, Analyse
    // 2.1/2.5) ist. Zusaetzlich zur original_id identifiziert ihn
    // special_encounter_type in WorldEncounterData -- daran haengt der
    // abweichende Ansagetext ("UEBERFALLEN DICH!", Z. 491).
    //
    // Etikett korrigiert 2026-08-15 (Nr. 64): hier stand "Sondertyp OHNE
    // Original-Tabellenindex ... identifiziert NUR ueber
    // special_encounter_type STATT ueber original_id". Die drei haben seit
    // Nr. 62 die Indizes 28/22/26; der eigene Bezeichner bleibt noetig, weil er
    // den Meldungstext traegt, nicht weil ein Index fehlt.
    bool is_special_encounter_only = false;

    void _init(Int p_original_id = -1, String p_name = ""_s, Int p_category = Category::MONSTER, Int p_movement_type = MovementType::WALK);
    bool is_animal();
    bool is_monster();
    bool matches_level(Int player_level);
    bool allows_terrain(Int terrain_id);
    bool allows_travel_mode(Int travel_mode);
    static String category_to_string(Int p_category);
    static String movement_type_to_string(Int p_movement_type);
    static String confidence_to_string(Int p_confidence);
    static Int category_from_string(String value);
    static Int movement_type_from_string(String value);
    static Int confidence_from_string(String value);
    static Ref<WorldEnemyData> from_dict(Dictionary entry);
    static TypedArray<Int> _to_int_array(Array values);
};

}  // namespace ddd
