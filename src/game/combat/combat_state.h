// Uebersetzt aus scripts/combat/combat_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CombatAction;
class CombatActionResult;
class CombatActorState;
class CombatLootResult;
class CombatMapData;
class EnemyGroupComposition;
class GameStateData;
class LineOfSightResult;
class SpellData;
class SwampGasResult;
class WorldEncounterData;

class CombatState : public RefCounted {
    DDD_CLASS(CombatState, RefCounted)
public:
    // Haelt den vollstaendigen Kampfzustand fuer genau eine laufende Begegnung.
    // Reine Logik-/Datenklasse, kein Node, kein Szenenwechsel. Lebt in
    // GameStateData.active_combat, damit der Zustand einen Szenenwechsel
    // (Weltkarte -> CombatField) uebersteht -- siehe
    // GameStateData.begin_combat()/clear_active_combat().
    //
    // PendingEncounter (GameStateData.pending_encounter) und ActiveCombat
    // widersprechen sich nicht: CombatState.encounter_data referenziert
    // dieselbe WorldEncounterData-Instanz, es wird keine Kopie gehalten
    // (identisches Prinzip wie bei PendingEncounter selbst, siehe
    // GameStateData-Klassendoku "PendingEncounter darf CharacterData und
    // Weltposition nicht duplizieren").
    //
    // Phasenmodell (docs/combat_turn_system_analysis.md Abschnitt 1.1/11):
    // das Original kennt keine explizite Phasenvariable -- der Ablauf ist eine
    // einfache BASIC-Schleife (Spielerzug -> Siegpruefung -> Gegnerzug ->
    // naechster Spielerzug). Die hier verwendeten Phasen sind reine
    // Godot-Buchhaltung fuer UI/Debugoverlay und Testbarkeit, kein
    // Originalvorbild -- ebenso wie round_number (das Original zaehlt keine
    // Kampfrunden).

    struct Phase {
        static constexpr Int UNINITIALIZED = 0;
        static constexpr Int SETUP = 1;
        static constexpr Int PLAYER_TURN = 2;
        static constexpr Int ENEMY_TURN = 3;
        static constexpr Int ROUND_END = 4;
        static constexpr Int VICTORY = 5;
        static constexpr Int DEFEAT = 6;
        static constexpr Int ESCAPED = 7;
        static constexpr Int DEBUG_RETURN = 8;
        static const Dictionary& dictionary();
    };
    // Original-Kampfmeldungen (Treffer/Tod/Flucht/Gift) verwenden den echten
    // M$()-Monsternamen aus der 38-Eintraege-Tabelle, NICHT den Ansagetext beim
    // Begegnungsstart ("BRÜCKENTROLLE ÜBERFALLEN DICH!" o.ae., siehe
    // CombatFieldController._build_encounter_attack_lines()) -- beide
    // unterscheiden sich fuer die drei terraingebundenen Sonderbegegnungen.
    // Live-VICE-Pixelvergleich 2026-08-05 (Nutzerhinweis): ein besiegter
    // Bruecktroll zeigte "TROLL IST ... GETÖTET!", nicht "BRUECKENTROLLE".
    // Quellenbeleg identisch zu assets/combat/actors/combat_actors.json
    // project_encounter_mapping.original_name (dort bereits korrekt
    // dokumentiert, aber bisher nie fuer Kampftext gelesen -- nur fuer die
    // Grafikzuordnung). Uebernommen sind genau die drei Begegnungen, deren
    // Ansagetext vom M$()-Namen abweicht.
    //
    // Begruendung korrigiert 2026-08-15 (Nr. 64): hier stand "Nur die drei
    // CONFIRMED, eindeutigen Faelle uebernommen; Piratenschiff/Seeschlange
    // bleiben bewusst aussen vor (siehe combat_actors.json fuer deren
    // unresolved/mehrdeutige original_name-Werte)". Fuer "Piratenschiff" stimmt
    // das nicht: der Eintrag ist `confirmed` mit monster_index 34 und
    // original_name RAEUBER. Er fehlt hier aus einem anderen Grund -- der
    // Wasserkampfname gilt nur fuer die Dauer des Kampfes (Z. 506
    // `M$(34)="PIRAT"`, Z. 150/157 setzen zurueck) und wird deshalb an der
    // Betriebsart aufgehaengt, siehe
    // EnemyGroupCompositionService.WATER_DISPLAY_NAME_OVERRIDES. Nur
    // "Seeschlange" ist tatsaechlich unresolved -- und ist gar kein
    // Katalogeintrag der 38er-Tabelle in diesem Zweig.
    static const Dictionary& ENEMY_COMBAT_NAME_OVERRIDES();
    // Farbe des Angriffsmarkers je gefuehrter Waffe (Z. 111-113, siehe
    // docs/combat_message_flow_analysis.md Abschnitt 11). Das Zeichen bleibt
    // immer dasselbe (Tile 21), nur die Vordergrundfarbe wird umgepoked:
    // 15 = SCHLEUDER (Stein), 13 = BLASROHR (Giftpfeil), 1 = Waffenindex 16-18,
    // sonst 7. Die Farbvarianten liegen als eigene Atlaskacheln vor (siehe
    // CombatTilesetBuilder.get_atlas_x_for_marker_color()).
    static constexpr Int MARKER_COLOR_DEFAULT = 7;
    static const Dictionary& MARKER_COLOR_BY_WEAPON_INDEX();
    static constexpr Int MARKER_COLOR_HIGH_INDEX = 1;
    static constexpr Int MARKER_COLOR_HIGH_INDEX_MIN_WEAPON = 16;
    // --- Abweichung Nr. 286: die Farbbytes der Meldungsbloecke ---
    //
    // Das Original setzt sein Farbbyte auf derselben `PRINT`-Zeile wie den
    // Blockanfang, und es gilt bis zum naechsten Byte. Diese zwei Helfer merken
    // sich, AB WELCHER Zeile welche Farbe gilt; die Anzeige faerbt danach.
    //
    // Bis zum 2026-09-08 erriet `CombatFieldController._result_message_color()`
    // die Farbe aus dem TEXT ("enthaelt GETOETET! oder HAT PARIERT.?"). Das war
    // die Verallgemeinerung EINER Live-Messung (2026-08-05) -- und in beiden
    // damals beobachteten Faellen stand der Gegner am Ende des Blocks. Ueberlebte
    // er, kam der Block weiss heraus, obwohl `{96}` aus Z. 124 noch galt.
    static constexpr Int COLOR_LIGHT_RED = 10;
    static constexpr Int COLOR_YELLOW = 7;
    static constexpr Int COLOR_LIGHT_GREEN = 13;
    static constexpr Int COLOR_LIGHT_BLUE = 14;
    static constexpr Int COLOR_PURPLE = 4;
    // Original-Bonus-Sonderfall fuer TOTENBANN (Analyse Abschnitt 6.1/12,
    // Z. 331 "IFJ=22ANDFNR(3)=3GOTO333"): TROLL (Original-Index 22) wird
    // zusaetzlich mit 1/3-Wahrscheinlichkeit erfasst, obwohl er nicht zur
    // eigentlichen Untoten-Typliste gehoert.
    static constexpr Int TOTENBANN_BONUS_TYPE_INDEX = 22;
    static constexpr Int TOTENBANN_BONUS_CHANCE_DENOMINATOR = 3;
    static constexpr Int STONE_TROLL_TILE = 24;
    static const TypedArray<String>& AREA_EFFECT_TYPES();
    // Die Tierregel der G64-Auflage (Nutzerentscheidung 2026-08-20, Beleg in
    // docs/original_edition_comparison.md Abschnitt 3.2): fuer ein getoetetes
    // Tier (`PEEK(50900+M(I))=.`, Datenfeld `category=0`) gibt es **keine**
    // Punkte -- die GD-Linie zog statt dessen welche ab ("ABZUG!").
    //
    //   G64 twna 536 IFPEEK(50900+M(I))=.THENGOSUB607
    //   G64 twna 607 PRINT"{9D} {13}":SYS5681:L=0:
    //                PRINT"{91}KEINE PUNKTE, DA"SPC(24)"ES EIN TIER WAR.{13}"
    //
    // Zwei Zeilen, keine drei: der Meldungsbereich beginnt auf dem C64 in
    // Spalte 24 und ist 16 Zeichen breit (siehe IngameScreen), "KEINE PUNKTE,
    // DA" fuellt ihn genau aus und bricht selbst um, das folgende `SPC(24)`
    // setzt den Cursor wieder auf Spalte 24 der naechsten Zeile. Das `{91}`
    // davor schreibt die Ausgabe ueber die "<n> PUNKTE."-Zeile aus Z. 535 --
    // deshalb erscheint diese im Port gar nicht erst (siehe
    // [[reference_a_cursor_up_in_a_print_is_a_correction]]).
    static const TypedArray<String>& ANIMAL_NO_POINTS_LINES();
    // Distanzangriffsfaehige Gegner (Analyse Abschnitt 10, Z. 165): alle mit
    // `special_ability_id >= 2` ausser Typ 7. Typ 0/1 sind reine Nahkaempfer,
    // Typ 7 ist davon ausdruecklich ausgenommen. Ein unbekannter/fehlender Wert
    // (-1, u. a. bei Dungeon-Gegnern mit eigenem ID-Raum, siehe
    // docs/monster_catalog_id_space_analysis.md) faellt bewusst durch die
    // Pruefung und bleibt reiner Nahkaempfer -- keine Annahme auf Verdacht.
    static constexpr Int RANGED_ATTACK_MIN_ABILITY_ID = 2;
    static constexpr Int RANGED_ATTACK_EXCLUDED_ABILITY_ID = 7;
    // 15 % Ausloesewahrscheinlichkeit fuer den Gegner-Betaeubungszauber
    // (Analyse Abschnitt 9, Z. 218 "RND(TI)>.15").
    static constexpr double ENEMY_SPELL_TRIGGER_CHANCE = 0.15;
    // Gegner-Markerzeichen und -farbe (Z. 169-177, siehe
    // docs/combat_message_flow_analysis.md Abschnitt 11.7). Das Original waehlt
    // je Sonderfaehigkeit `Z2` ein anderes Zeichen (21/22/24/25) und pokt dessen
    // Vordergrundfarbe -- und dieselbe Farbe entscheidet in Z. 196 zugleich
    // ueber den Zusatzeffekt. Beides MUSS deshalb aus einer einzigen Auswertung
    // stammen: die Typen 12 und 14 wuerfeln ihre Farbe je Angriff neu, ein
    // zweiter Wurf wuerde Darstellung und Wirkung auseinanderlaufen lassen.
    static constexpr Int ENEMY_MARKER_TILE_DEFAULT = 21;
    static constexpr Int ENEMY_MARKER_TILE_SPECIAL = 22;
    // Z. 174/175: eigene Zeichen ohne Farb-POKE -- sie behalten ihre
    // Kachelfarbe (15) und loesen deshalb nie einen Zusatzeffekt aus.
    static const Dictionary& ENEMY_MARKER_TILE_BY_ABILITY();
    static constexpr Int ENEMY_MARKER_UNCOLORED_TILE_COLOR = 15;
    // Z. 176 (Z2=12) und Z. 177 (Z2=14). Die Werte sind die ausgerechneten
    // BASIC-Ausdruecke "3*J-(J=3)*3+1-(J=2)*3" bzw. "4*J-(J=2)*5" -- in
    // C64-BASIC ist ein wahrer Vergleich -1, nicht 1.
    static const Dictionary& ENEMY_MARKER_RANDOM_COLORS();
    // Original-Zusatzeffekt nach einem Gegnertreffer (siehe
    // docs/combat_message_flow_analysis.md Abschnitt 4, Z. 195-200): nur fuer
    // `special_ability_id` in {1,5,8,9,14} und nur, wenn der
    // Geschicklichkeitswurf des Spielers MISSLINGT (FNR(20) > GE). WELCHER
    // Effekt greift, liest das Original in Z. 196 unmittelbar aus der Farbe des
    // soeben verwendeten Markerzeichens ab -- genau so auch hier, statt einer
    // zweiten, parallel gepflegten Zuordnungstabelle. Typ 8 behaelt Farbe 14 und
    // loest deshalb belegbar KEINEN Effekt aus.
    static const TypedArray<Int>& ENEMY_HIT_SIDE_EFFECT_ABILITY_IDS();
    static constexpr Int ENEMY_HIT_POISON_MARKER_COLOR = 13;
    static constexpr Int ENEMY_HIT_STUN_MARKER_COLOR = 4;
    // Kein Platz fuer diese Bewegungsart. Das Original wuerfelt dann endlos
    // weiter; der Port laesst das Mitglied weg.
    static constexpr Vector2i NO_SPAWN_CELL = Vector2i(-1, -1);

    Ref<WorldEncounterData> encounter_data;
    Int terrain_id = -1;
    Ref<CombatMapData> map_data;
    Ref<CombatActorState> player_actor;
    TypedArray<Ref<CombatActorState>> enemy_actors;
    Int phase = Phase::UNINITIALIZED;
    // Ergebnis der Original-Gruppenzusammensetzung (Z. 504-514, siehe
    // EnemyGroupCompositionService). Rein diagnostisch -- die verbindlichen Werte
    // stehen in `enemy_actors`. null, solange kein Aussenwelt-Kampf aufgebaut ist
    // (Dungeon-Zufallskaempfe bringen ihre Gegner fertig aufgeloest mit).
    Ref<EnemyGroupComposition> last_group_composition;
    // Reine Godot-Buchhaltung (siehe Klassendoku), erhoeht sich nach jedem
    // abgeschlossenen Spieler+Gegner-Zyklus.
    Int round_number = 0;
    // Index des gerade handelnden Gegners waehrend ENEMY_TURN, sonst -1.
    Int active_enemy_index = -1;
    // true, sobald die letzte Spieleraktion den Zug verbraucht hat (siehe
    // docs/combat_turn_system_analysis.md Abschnitt 1.3).
    bool action_consumed = false;
    // WUNDERHEILUNG hat gewuerfelt und wartet auf die dreistellige Menge (siehe
    // complete_variable_heal()). Rein transient -- der Zustand lebt nur zwischen
    // zwei Tastendruecken und gehoert deshalb nicht in den Spielstand.
    bool _awaiting_variable_amount = false;
    Ref<CombatActionResult> last_action_result;
    // Abweichung Nr. 288: steht ein zurueckgestellter Gegnerzug aus? Gesetzt
    // von `apply_player_action(action, true)`, geleert von `run_enemy_turn()`.
    bool _enemy_turn_pending = false;
    bool combat_finished = false;
    bool victory = false;
    bool defeat = false;
    // Regulaere Spielerflucht (Aufgabenstufe 2, siehe
    // docs/combat_escape_analysis.md Abschnitt 7.1): eigenstaendiger dritter
    // Kampfausgang, NIEMALS gleichzeitig mit victory/defeat gesetzt.
    bool escaped = false;
    // Erfahrungs-Buchfuehrung (Aufgabenstufe 2, siehe
    // docs/progression_system_analysis.md Abschnitt 5): jeder Gegner liefert
    // nur einmal Erfahrung, unabhaengig von erneutem Rendern/Pruefen.
    TypedArray<String> defeated_enemy_ids;
    Int total_experience_awarded = 0;
    // Fluchtstrafe (Aufgabenstufe 2, siehe docs/combat_escape_analysis.md
    // Abschnitt 4.1), getrennt von total_experience_awarded gefuehrt, damit
    // Gewinn und Verlust nicht miteinander verrechnet ausgewiesen werden.
    Int total_experience_penalty = 0;
    // true, sobald der reguläre Kampfabschluss (Aufgabenstufe 3,
    // CombatCompletionService) fuer diesen Kampf verarbeitet wurde -- verhindert
    // erneute Verarbeitung bei mehrfacher Siegpruefung/Bestaetigung.
    bool progression_processed = false;
    // Beute-Doppelschutz (Aufgabenstufe 2/3, siehe docs/combat_loot_analysis.md
    // Abschnitt 3/11 und Aufgabenstellung 2.11). `loot_result` wird bereits bei
    // initialize_from_encounter() gefuellt (Original-Zeitpunkt des Goldwurfs,
    // Z. 70 -- VOR dem ersten Spielerzug, siehe LootRollService.
    // roll_combat_loot()-Klassendoku), unabhaengig vom spaeteren Kampfausgang.
    // `loot_generated`/`loot_generation_processed` sichern diesen einmaligen
    // Wurf ab (kein erneuter Wurf bei wiederholtem initialize_from_encounter()-
    // Aufruf auf demselben Objekt); `loot_collection_processed`/`gold_awarded`
    // sichern die spaetere Uebernahme in CombatCompletionService ab (Stufe 3) --
    // getrennt von `progression_processed`, da Beute und Erfahrung im Original
    // unabhaengige Systeme sind.
    Ref<CombatLootResult> loot_result;
    bool loot_generated = false;
    bool loot_generation_processed = false;
    bool loot_collection_processed = false;
    bool gold_awarded = false;
    // "MONSTER", wenn der Spieler durch einen Gegnerangriff stirbt (Analyse
    // Abschnitt 3.5/4.3, Todesursache-Code K=3) -- reines Diagnosefeld, kein
    // Todesbildschirm (siehe Aufgabenstellung "kein vollstaendiges Kampfsystem").
    String defeat_cause;
    // Meldungen aus dem zuletzt verarbeiteten Gegnerzug (Angriffe, Treffer,
    // Tod) -- getrennt von CombatActionResult.messages, da der Gegnerzug
    // innerhalb von apply_player_action() automatisch mitlaeuft und mehrere
    // Gegner gleichzeitig Meldungen erzeugen koennen.
    TypedArray<String> last_enemy_turn_messages;
    // Farbwechsel in `last_enemy_turn_messages`, gleiche Form und gleiche
    // Begruendung wie `CombatActionResult.messages_color_spans` -- im Original
    // traegt jeder Block des Gegnerzugs sein eigenes Farbbyte:
    //
    //   twna 189  SYS5681:PRINT"{99}"M$(M(I))" HAT{13}"     Treffer   -> 13
    //   twna 216  ...PRINT"{99}"M$(M(I))" IST{13}"          Flucht    -> 13
    //   twna 161  ...PRINT"{96}"M$(M(I));                   Gifttod   -> 10
    //   twna 221  ...PRINT"{9A}ZAUBERBANN{13}"              Bann      -> 14
    TypedArray<Dictionary> last_enemy_turn_message_color_spans;
    // Klangereignisse des letzten Gegnerzugs, in Auslaesereihenfolge -- das
    // Gegenstueck zu CombatActionResult.sound_event_id fuer die Spielerseite.
    // Im Original steht der Klang jeweils auf derselben Zeile wie die Meldung
    // (twna Z. 182/184/186/187/216/219/220/222), deshalb laeuft er hier parallel
    // zu last_enemy_turn_messages und nicht in einem eigenen Kanal.
    // Zuordnung belegt in data/audio/sound_effect_events.json.
    TypedArray<String> last_enemy_turn_sound_events;
    // Animationsereignisse des zuletzt verarbeiteten Gegnerzugs -- ein Eintrag
    // `{"position": Vector2i, "hit": bool, "path": Array[Vector2i]}` je
    // tatsaechlichem Angriffsversuch. `path` enthaelt beim Distanzangriff die
    // Bahnzellen VOR dem Zielfeld in Flugreihenfolge (Analyse Abschnitt 10,
    // Z. 179-181: das Original zeigt den Marker Feld fuer Feld), beim Nahkampf
    // ist es leer. Bei einer an einem Hindernis verpufften Bahn ist `position`
    // die Abbruchzelle, nicht die Spielerposition
    // (nicht je Zug: ein Gegner, der sich nur bewegt oder zaubert, erzeugt
    // keinen Eintrag). `position` ist immer `player_actor.position` (das Ziel
    // des Angriffs), `hit` unterscheidet einen echten Treffer von Fehlschlag/
    // Parade. Auch bei Fehlschlag/Parade ein Eintrag mit `hit=false`, weil das
    // Original den Angriffsmarker in JEDEM Fall bis zum Spielerfeld bewegt und
    // erst danach ueber Parade/Treffer entscheidet (DDD-Quellcode.bas Z.
    // 178-186, siehe docs/combat_tile_identity_analysis.md Abschnitt 4). Reine
    // Praesentationsdaten fuer CombatFieldController._play_attack_animation(),
    // keine Spiellogik liest dies.
    TypedArray<Dictionary> last_enemy_attack_animations;
    // Diagnosefelder fuer das Debugoverlay (Aufgabenstufe 3, siehe
    // docs/combat_equipment_implementation.md Abschnitt Debugoverlay) --
    // rein informativ, keine Spiellogik. Werden bei jedem Treffer (Spieler
    // oder Gegner) aktualisiert, bleiben bei Fehlschlag/Parade unveraendert.
    Int last_raw_damage = 0;
    Int last_damage_reduction = 0;
    Int last_final_damage = 0;
    bool last_attack_was_critical = false;
    // Einzige Quelle der Spieler-Kampfwerte (Vitalitaet, Angriff, Parade,
    // Staerke) -- siehe Klassendoku "CharacterData bleibt Quelle der
    // Spielerwerte". Wird von GameStateData.begin_combat() gesetzt.
    Ref<CharacterData> character;
    // Rueckreferenz auf den besitzenden Runtime-Zustand (siehe
    // GameStateData.begin_combat()), ausschliesslich fuer die zentrale
    // Todesentscheidung (docs/death_architecture.md, Architekturregel
    // "DeathService entscheidet über Tod" -- CombatState darf Tod nicht mehr
    // selbst entscheiden). Analog zu `character`: keine Kopie, dieselbe
    // Autoload-Instanz.
    Ref<GameStateData> game_state;
    // RNG-Seed, mit dem initialize_from_encounter() aufgerufen wurde (rein
    // diagnostisch/dokumentarisch, siehe WorldEncounterData.source_rolls fuer
    // dasselbe Muster). Derselbe RNG wird fuer die gesamte Kampfdauer
    // weiterverwendet (Gegnerbewegung), nicht nur fuer die Initialisierung.
    Int encounter_seed = 0;
    Ref<RandomNumberGenerator> _rng;
    Vector2i return_world_position = Vector2i::ZERO;
    String return_scene = "res://scenes/map/world_map.tscn"_s;
    bool is_initialized = false;
    String initialization_error;
    // Z. 71 `GOSUB275` -- Zauberwirkungen und Betaeubung altern am KOPF des
    // Zuges, vor Z. 72 und vor der Taste. Laeuft je Zug genau einmal: im Spiel
    // ueber `begin_player_turn()`, sonst spaetestens mit der Spieleraktion
    // (Nr. 428). Eine Betaeubung von N kostet damit N-1 Zuege.
    bool _turn_head_done = false;
    // Nr. 427: die Richtung wird erst NACH `ES GELINGT!` erfragt (Z. 350-352).
    // `Vector2i.ZERO` heisst `KEINE` (Z. 103): Energie und Zutaten sind weg,
    // der Zug auch.
    Ref<SpellData> _awaiting_direction_spell;

    void initialize_from_encounter(Ref<WorldEncounterData> p_encounter_data, Ref<RandomNumberGenerator> rng);
    bool is_ready();
    void clear();
    TypedArray<Vector2i> get_all_occupied_positions();
    bool can_place_actor(Vector2i position);
    Ref<SwampGasResult> begin_player_turn();
    Ref<CombatActionResult> apply_player_action(Ref<CombatAction> action, bool defer_enemy_turn = false);
    void _advance_turn_head();
    void _clear_enemy_turn_output();
    bool run_enemy_turn();
    bool has_pending_enemy_turn();
    Ref<CombatActionResult> complete_variable_heal(Int amount, bool defer_enemy_turn = false);
    void _finish_held_turn(Ref<CombatActionResult> result, bool defer_enemy_turn);
    bool is_awaiting_spell_direction();
    Ref<CombatActionResult> complete_directed_spell(Vector2i direction, bool defer_enemy_turn = false);
    bool is_awaiting_variable_amount();
    void _apply_move_action(Ref<CombatAction> action, Ref<CombatActionResult> result);
    void _apply_escape(Ref<CombatActionResult> result);
    void _apply_wait_action(Ref<CombatActionResult> result);
    void _apply_pass_action(Ref<CombatActionResult> result);
    void _apply_attack_action(Ref<CombatAction> action, Ref<CombatActionResult> result);
    Int _marker_color_index_for_weapon();
    void _apply_ranged_attack(Ref<CombatAction> action, Ref<CombatActionResult> result);
    void _fill_projectile_animation(Ref<LineOfSightResult> los, Ref<CombatActionResult> result);
    void _fill_return_flight(Ref<LineOfSightResult> los, Ref<CombatActionResult> result);
    void _apply_poison_to_enemy(Ref<CombatActorState> enemy, Ref<CombatActionResult> result, Int amount = 1);
    void _begin_message_color(Ref<CombatActionResult> result, Int color_index);
    void _begin_enemy_turn_message_color(Int color_index);
    Ref<CombatActorState> _find_enemy_at(Vector2i position);
    Ref<CombatActorState> _find_enemy_by_id(String actor_id);
    void _apply_cast_spell_action(Ref<CombatAction> action, Ref<CombatActionResult> result);
    void _apply_spell_effect(Ref<SpellData> spell, Vector2i direction, Ref<CombatActionResult> result, Int variable_amount = -1);
    void _mark_area_strike(Vector2i cell, Ref<SpellData> spell, Ref<CombatActionResult> result);
    bool _resolve_spell_damage(Ref<CombatActorState> enemy, Ref<CombatActionResult> result, Ref<SpellData> spell);
    void _apply_spell_cure_poison();
    void _apply_spell_heal_variable(Int variable_amount);
    void _apply_spell_instant_kill_filtered(TypedArray<String> target_ids, Ref<SpellData> spell, Ref<CombatActionResult> result);
    void _apply_spell_vitality_reduce_filtered(TypedArray<String> target_ids);
    void _apply_spell_damage_all_enemies_and_self(TypedArray<String> target_ids, Ref<SpellData> spell, Ref<CombatActionResult> result);
    void _resolve_player_attack(Ref<CombatActorState> enemy, Ref<CombatActionResult> result);
    void _kill_enemy(Ref<CombatActorState> enemy, Ref<CombatActionResult> result, String enemy_name, Int experience_divisor = 1);
    void _kill_enemy_short_reward(
        Ref<CombatActorState> enemy, Ref<CombatActionResult> result, String enemy_name, bool applies_animal_rule = true,
        bool blank_line_before_points = false);
    void _award_experience(Ref<CombatActorState> enemy, Int experience);
    bool _hit_enemy(Ref<CombatActorState> enemy, Int damage);
    String _injury_text(Ref<CombatActorState> enemy);
    Int _roll_weapon_damage(double base_damage, Int strength);
    void _finish_player_half_turn();
    void _run_enemy_half_turn();
    bool _enemy_turn_is_skipped();
    void _process_enemy_turn();
    void _process_single_enemy_turn(Ref<CombatActorState> enemy);
    bool _can_attack_at_range(Ref<CombatActorState> enemy);
    bool _wants_ranged_attack(Ref<CombatActorState> enemy);
    bool _is_enemy_fleeing(Ref<CombatActorState> enemy);
    void _report_enemy_fled(Ref<CombatActorState> enemy);
    bool _tick_enemy_poison_and_check_death(Ref<CombatActorState> enemy);
    bool _try_enemy_spell_cast(Ref<CombatActorState> enemy);
    void _record_enemy_attack_animation(
        bool was_hit, Vector2i position = Vector2i(-1, -1), TypedArray<Vector2i> path = TypedArray<Vector2i>(),
        Dictionary appearance = Dictionary());
    void _resolve_enemy_attack(Ref<CombatActorState> enemy);
    TypedArray<String> _enemy_hit_intensity_lines(Int damage);
    Dictionary _enemy_marker_appearance(Ref<CombatActorState> enemy);
    void _apply_enemy_hit_side_effect(Ref<CombatActorState> enemy, Int marker_color_index);
    void _drop_exclamation_mark();
    void _evaluate_combat_end();
    Ref<CombatActorState> _build_player_actor(Ref<CombatMapData> p_map_data);
    TypedArray<Ref<CombatActorState>> _build_enemy_actors(
        Ref<CombatMapData> p_map_data, Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    Vector2i _take_spawn_cell(TypedArray<Vector2i> candidates, Int movement_type, Ref<CombatMapData> p_map_data);
    Dictionary _resolve_primary_blueprint(Ref<WorldEncounterData> encounter);
    Dictionary _resolve_member_blueprint(Int member_index);
    Dictionary _blueprint_from_stats(Dictionary stats);
    void _set_player_graphic(bool is_down);
    void _apply_player_stun(Int turns);
    Int _extract_graphic_id(Dictionary actor_data);
    void _shuffle_positions(TypedArray<Vector2i> positions, Ref<RandomNumberGenerator> rng);
    static String experience_points_line(Int amount);
};

}  // namespace ddd
