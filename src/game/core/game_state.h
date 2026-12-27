// Uebersetzt aus scripts/core/game_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CombatState;
class DeathResult;
class DeathState;
class DungeonRuntimeState;
class EquipmentResult;
class GameFlagState;
class MapMutationService;
class QuestCatalog;
class QuestItemState;
class QuestStateService;
class TravelState;
class TurnCounterState;
class WorldEncounterData;
class WorldFlagCatalog;
class WorldMonsterState;

// Minimaler zentraler Laufzeitstatus fuer die ersten technischen
// Weltkartenstufen. Keine Persistenz.
class GameStateData : public Node {
    DDD_CLASS(GameStateData, Node)
public:
    // Startfeld eines neuen Charakters (ddd.prep.prg Z. 1430
    // `POKE49154,64:POKE49155,89`, siehe docs/new_game_start_analysis.md).
    //
    // Das Original speichert **Peek-Koordinaten**; das extrahierte Kartenraster
    // ist um drei Spalten verschoben (`json_x = peek_x - 3`, dreifach an den
    // Stadt-Pruefliteralen gegengeprueft). Peek (64|89) ist damit json (61|89) --
    // ein Feld **flachen Wassers**, drei Felder westlich der Druidenhuette
    // (Tile 14, kartenweit einmalig auf json (64|89)).
    //
    // Bis 2026-08-09 stand hier die Peek-Koordinate unverandert, der Spieler
    // startete also auf der Huette selbst. Das Loesungsheft (Z. 98) bestaetigt
    // das Wasserfeld: "verlasse sofort den See in Richtung Osten".
    //
    // Dass das Startfeld zu Fuss nicht begehbar ist, ist Original -- die
    // Begehbarkeitstabelle gilt nur fuer Bewegungsziele.
    static constexpr Vector2i NEW_GAME_START_POSITION = Vector2i(61, 89);
    static constexpr Int WORLD_ACTOR_FOOT_GRAPHIC_ID = 27;
    static constexpr Int WORLD_ACTOR_HORSE_GRAPHIC_ID = 28;
    static constexpr Int WORLD_ACTOR_UNICORN_GRAPHIC_ID = 29;
    static constexpr Int WORLD_ACTOR_SHIP_GRAPHIC_ID = 30;
    static constexpr Int WORLD_ACTOR_FLIGHT_GRAPHIC_ID = 31;
    // Area-IDs fuer den Ortszustand. Original-Referenz: AREAS.md (siehe
    // docs/location_entry_analysis.md Abschnitt 7). Nur die aktuell
    // implementierten Areas bekommen hier eine eigene Konstante; weitere
    // Areas (Schloss, Staedte, Turm, ...) werden von LocationRegistry als
    // reine Datenwerte gefuehrt, nicht hier.
    static constexpr Int AREA_OVERWORLD = 0;
    static constexpr Int AREA_DRUID_COTTAGE = 1;
    // Area 3/D laut AREAS.md (siehe docs/location_entry_analysis.md Abschnitt
    // 7, docs/merchant_system_analysis.md Abschnitt 10) -- erster
    // implementierter Haendlerort.
    static constexpr Int AREA_TRISDIC = 3;
    // Area 12 laut AREAS.md (siehe docs/first_3d_dungeon_selection.md/
    // docs/original_3d_dungeon_inventory.md) -- erster implementierter
    // Ego-3D-Dungeon.
    static constexpr Int AREA_SCHATZHOEHLE = 12;
    // Area 13/N laut AREAS.md ("Dragon lair") -- Drachenhort, Riesenlindwurm-
    // Sonderkampf/Prinzessin Sheila, siehe
    // docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.1.
    static constexpr Int AREA_DRAGON_LAIR = 13;
    // Area 14/O laut AREAS.md ("Fire castle") -- Burg Fulgar, Draufsichtkarte
    // im Stadtformat, siehe docs/fire_castle_analysis.md.
    static constexpr Int AREA_FIRE_CASTLE = 14;
    // Area 15/P laut AREAS.md ("Vampire count") -- Burg Kroloc, zweiter
    // Ego-3D-Dungeon, siehe docs/kroloc_castle_original_inventory.md.
    static constexpr Int AREA_KROLOC_CASTLE = 15;
    // Sentinel fuer "keine gueltige lokale Position", solange sich der Spieler
    // in der Aussenwelt befindet.
    static constexpr Vector2i INVALID_LOCAL_POSITION = Vector2i(-1, -1);
    // Sentinel fuer "keine Begegnungs-Rueckkehrposition gesetzt" (siehe
    // encounter_origin_world_position unten).
    static constexpr Vector2i INVALID_ENCOUNTER_ORIGIN = Vector2i(-1, -1);
    // Original-Start-Vitalitaet (ddd.prep.prg Zeile 1440: "POKE49230,99:
    // POKE49232,99"), siehe docs/character_creation_analysis.md Abschnitt 5.
    // Nur fuer den Uebergangs-Standardcharakter genutzt (siehe
    // _create_default_character()), solange keine echte Charaktererstellung
    // durchlaufen wurde.
    static constexpr Int DEFAULT_MAX_HP = 99;

    // Wird immer ausgeloest, wenn sich die aktive Charakterinstanz aendert
    // (neu erstellt, zurueckgesetzt) oder ihre Werte sich aendern koennten
    // (z.B. Heilung). UI-Komponenten wie PlayerStatusPanel abonnieren dieses
    // Signal, statt GameState aktiv abzufragen (siehe AGENTS.md: "Abhaengig-
    // keiten bevorzugt ueber Signale").
    Signal character_updated{this, "character_updated"_s};  // character
    // Wird ausgeloest, sobald eine Zufallsbegegnung beginnt bzw. endet (siehe
    // begin_encounter()/clear_encounter()). WorldMapView/IngameScreen abonnieren
    // dieses Signal, statt has_pending_encounter() aktiv abzufragen (siehe
    // AGENTS.md: "Abhaengigkeiten bevorzugt ueber Signale").
    Signal encounter_started{this, "encounter_started"_s};  // encounter
    Signal encounter_cleared{this, "encounter_cleared"_s};
    Signal world_flag_changed{this, "world_flag_changed"_s};      // flag_id, old_value, new_value
    Signal quest_item_changed{this, "quest_item_changed"_s};      // item_id, old_amount, new_amount
    Signal quest_step_changed{this, "quest_step_changed"_s};      // quest_id, old_step_id, new_step_id
    Signal quest_completed{this, "quest_completed"_s};            // quest_id
    Signal map_mutation_applied{this, "map_mutation_applied"_s};  // mutation_id, changed_tiles
    // Wird ausgeloest, sobald DeathService einen Tod tatsaechlich ausloest
    // (siehe request_death()) -- genau einmal pro Runtime-Lauf, niemals erneut
    // fuer denselben Lauf (Doppelschutz in DeathService/DeathState). Abonniert
    // von DeathFlowController (siehe scripts/death/death_flow_controller.gd).
    Signal death_triggered{this, "death_triggered"_s};  // result

    // Abweichung Nr. 542: solange gesetzt, laesst der Statuskasten das Gold bzw.
    // alle uebrigen Werte stehen (siehe StatusPanelHold).
    bool status_gold_held = false;
    bool status_values_held = false;
    Vector2i player_map_position = NEW_GAME_START_POSITION;
    // Fortbewegungsart und abgestellte Fahrzeuge (Original-Adressen 49157 und
    // 49156+J/49160+J, siehe TravelState und docs/ship_system_analysis.md
    // Abschnitt 1). Einzige Wahrheit ueber die Fortbewegung.
    Ref<TravelState> travel_state;
    // Sicht auf `travel_state.mode` in der Vier-Werte-Skala des Kachelkatalogs
    // (`WorldTileTypes.TravelMode`), die Grafikwahl, Passierbarkeit und
    // Ortszugang benutzen. Bewusst eine abgeleitete Property und kein zweites
    // Feld -- wer sie setzt (z. B. die Feuerechse in Burg Fulgar), aendert
    // denselben Zustand, den auch das Ein-/Aussteigen auf der Weltkarte fuehrt.
    Int travel_mode = 0;
    bool has_started_new_game = false;
    // Originalgetreue Boot-Reihenfolge (siehe docs/boot_intro_final_report.md
    // Abschnitt 2 und docs/boot_state_order_correction.md): die Introsequenz
    // laeuft genau einmal, VOR dem ersten Startmenue -- nicht erst nach "N"
    // wie in der vorherigen Implementierung. BootController prueft dieses Flag
    // in _ready(); OriginalIntroController setzt beim Abschluss keinen eigenen
    // Zustand, sondern kehrt zu boot.tscn zurueck, das dank dieses Flags direkt
    // das Startmenue zeigt. Bewusst NICHT auf Save-Daten oder eine einzelne
    // Szene beschraenkt, da es die App-Laufzeit ("bereits gebootet"), nicht den
    // Spielfortschritt beschreibt.
    bool has_shown_boot_intro = false;
    // Genau eine aktive Charakterinstanz (siehe scripts/character/character_data.gd).
    // Null, solange weder eine echte Charaktererstellung noch begin_new_game()
    // gelaufen ist. `player_hp`/`player_max_hp`/`player_poison_factor` sind
    // Uebergangs-Properties auf dieses Objekt (siehe unten), damit bestehende
    // Aufrufer (Druidenhuette, Heilung) unveraendert weiterfunktionieren.
    Ref<CharacterData> character;
    // Zentraler Ortszustand (Stufe 1: Ortswechsel). `current_area_id` ist die
    // Area, in der sich der Spieler gerade befindet; `previous_area_id` ist die
    // zuletzt aktive Area vor dem letzten Wechsel. `saved_world_position` ist
    // die Aussenweltposition, die beim Betreten eines Ortes gesichert wird und
    // beim Verlassen wieder als `player_map_position` hergestellt wird.
    Int current_area_id = AREA_OVERWORLD;
    Int previous_area_id = AREA_OVERWORLD;
    Vector2i player_local_position = INVALID_LOCAL_POSITION;
    Vector2i saved_world_position = NEW_GAME_START_POSITION;
    bool is_inside_location = false;
    // Laufzeitzustand einer aktiven Ego-3D-Dungeon-Sitzung (siehe
    // scripts/dungeon3d/dungeon_runtime_state.gd) -- null, solange sich der
    // Spieler nicht in einem Ego-3D-Dungeon befindet. Rein serialisierbar,
    // KEINE Node-/Resource-Referenzen (siehe docs/dungeon3d_architecture.md).
    Ref<DungeonRuntimeState> dungeon_runtime_state;
    // Die 10 wandernden Weltkarten-Gegner (siehe
    // docs/world_map_monster_pursuit_analysis.md). Gehoert bewusst HIERHER und
    // nicht in WorldMapView: die Slots muessen einen Szenenwechsel ueberleben
    // -- sonst waere die Karte nach jedem Kampf gegnerfrei, obwohl im Original
    // nur der kaempfende Gegner verschwindet. Im Original ist der Zustand aus
    // demselben Grund Teil der gespeicherten 209 Bytes (BASIC Z. 612).
    Ref<WorldMonsterState> world_monster_state;
    // Der EINE Zugzaehler (Original 49208-49210). Gehoert aus demselben Grund
    // hierher wie world_monster_state: das Original hat genau eine Adresse, und
    // sowohl der Weltkarten- als auch die beiden Dungeontreiber pruefen sie
    // (twna Z. 7, twnm/twnp Z. 104). Lag frueher pro Szeneninstanz im
    // WorldTurnProcessor und fing damit bei jedem Ortswechsel wieder bei 0 an --
    // siehe TurnCounterState und Abweichung Nr. 69.
    Ref<TurnCounterState> turn_counter_state;
    // Textfensterzeilen, die die NAECHSTE Szene uebernimmt (Abweichung Nr. 262).
    //
    // Das Original wechselt beim Kampfende keinen Bildschirm: `twna` Z. 258 geht
    // mit `GOTO3` in die Weltkartenschleife, und „`----- SIEG -----`" /
    // „`DU ERBEUTEST`" / „`<n> GOLDSTÜCKE!`" bleiben im Meldungsfenster stehen,
    // bis neue Zeilen sie hochschieben. Der Port wechselt dafuer die Szene --
    // ohne diese Uebergabe waeren die Zeilen genau einen Frame lang sichtbar.
    //
    // Der Inhalt ist ein Schnappschuss aus `IngameScreen.snapshot_message_lines()`
    // (`[{"text": …, "color": …}]`) -- also das **ganze** Fenster samt
    // Trefferkette und Farben, nicht nur die Abschlusszeilen.
    Array carried_screen_messages;
    // Zustand einer laufenden Zufallsbegegnung (siehe
    // docs/turn_and_encounter_system_analysis.md Abschnitt 3.2). `pending_encounter`
    // referenziert die von WorldEncounterRoller erzeugte WorldEncounterData-
    // Instanz -- diese enthaelt bereits Weltposition und Spielerstufe als
    // Momentaufnahme; `character` (oben) bleibt die einzige lebende
    // Charakterinstanz, es wird hier bewusst KEINE Kopie davon gehalten
    // (Vorgabe: "PendingEncounter darf CharacterData und Weltposition nicht
    // duplizieren"). `encounter_origin_world_position` haelt ausschliesslich die
    // Rueckkehrposition fest, die beim Szenenwechsel in die Kampfvorbereitung
    // sonst verloren ginge.
    Ref<WorldEncounterData> pending_encounter;
    Vector2i encounter_origin_world_position = INVALID_ENCOUNTER_ORIGIN;
    String encounter_return_scene;
    bool encounter_in_progress = false;
    // Statischer Kampfzustand (Aufgabenstufe 3, siehe scripts/combat/combat_state.gd).
    // Referenziert dieselbe pending_encounter-Instanz (CombatState.encounter_data),
    // es wird keine zweite, widerspruechliche Wahrheit gefuehrt -- PendingEncounter
    // und ActiveCombat werden ausschliesslich gemeinsam ueber
    // complete_encounter_debug_return()/clear_encounter() bereinigt. GameStateData
    // ist ein Autoload und ueberlebt daher Szenenwechsel unveraendert; dadurch
    // uebersteht active_combat den Wechsel Aussenwelt -> CombatField.
    Ref<CombatState> active_combat;
    // Zentraler Todeszustand (siehe scripts/death/death_state.gd,
    // docs/death_architecture.md). Wird bei jedem Runtime-Neuaufbau (neues
    // Spiel/Laden, siehe replace_runtime_state()/prepare_for_character_creation())
    // durch eine frische ALIVE-Instanz ersetzt -- keine alte Todesursache/kein
    // altes Ergebnis wird je in einen neuen Lauf uebernommen.
    Ref<DeathState> death_state;
    Ref<WorldFlagCatalog> world_flag_catalog;
    Ref<GameFlagState> game_flag_state;
    Ref<QuestItemState> quest_item_state;
    Ref<QuestCatalog> quest_catalog;
    Ref<QuestStateService> quest_state_service;
    Ref<MapMutationService> map_mutation_service;
    Dictionary boot_debug;
    // Uebergangs-Properties: bestehender Code liest/schreibt weiterhin
    // `player_hp`/`player_max_hp`/`player_poison_factor` direkt auf GameState,
    // die tatsaechliche Ablage erfolgt aber ausschliesslich in `character`
    // (keine doppelte Vitalitaetsvariable).
    Int player_hp = 0;
    Int player_max_hp = 0;
    Int player_poison_factor = 0;

    GameStateData();
    Int get_travel_mode();
    void set_travel_mode(Int value);
    Int get_player_hp();
    void set_player_hp(Int value);
    Int get_player_max_hp();
    void set_player_max_hp(Int value);
    Int get_player_poison_factor();
    void set_player_poison_factor(Int value);
    void _ready() override;
    void begin_new_game();
    void start_new_game();
    void prepare_for_character_creation();
    void replace_runtime_state(Ref<GameStateData> source);
    Ref<CharacterData> create_new_character();
    void apply_character_creation_result(Ref<CharacterData> new_character);
    void reset_character();
    bool has_valid_character();
    String get_character_summary();
    void enter_location(Int area_id, Vector2i local_start);
    void leave_location();
    bool is_in_overworld();
    bool is_in_location();
    void heal_player();
    void raise_magic_receptivity(Int new_maximum);
    Ref<EquipmentResult> equip_weapon(Int weapon_id);
    Ref<EquipmentResult> equip_armor(Int armor_id);
    Ref<EquipmentResult> equip_shield(Int shield_id);
    Ref<EquipmentResult> unequip_shield();
    bool debug_grant_item(String catalog, Int item_id);
    void debug_clear_inventory();
    bool debug_grant_spell(Int spell_id);
    void debug_set_astral_energy(Int current, Int max_value);
    void begin_encounter(Ref<WorldEncounterData> encounter_data);
    void clear_encounter();
    bool has_pending_encounter();
    void begin_combat(Ref<WorldEncounterData> encounter_data, Ref<RandomNumberGenerator> rng = nullptr);
    bool has_active_combat();
    void clear_active_combat();
    Ref<DeathResult> request_death(Int cause, String source_id = ""_s, String source_context = ""_s, Int turns_played = -1);
    void complete_encounter_debug_return();
    void complete_encounter_regular_return();
    void carry_screen_messages(Array snapshot);
    Array take_carried_screen_messages();
    void _return_to_overworld_after_encounter();
    void _reset_location_state();
    void _create_default_character();
    Int get_world_actor_graphic_id();
    String get_travel_mode_display_name();
    void reset_for_tests();
    void _initialize_quest_state();
    void _recreate_runtime_services();
    void _connect_runtime_service_signals();
    void _disconnect_runtime_service_signals();
    void _on_world_flag_changed(String flag_id, Variant old_value, Variant new_value);
    void _on_quest_item_changed(String item_id, Int old_amount, Int new_amount);
    void _on_quest_step_changed(String quest_id, String old_step_id, String new_step_id);
    void _on_quest_completed(String quest_id);
    void _on_map_mutation_applied(String mutation_id, Int changed_tiles);
};

}  // namespace ddd
