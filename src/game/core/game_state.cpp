#include "game/core/game_state.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/combat/combat_state.h"
#include "game/death/death_request.h"
#include "game/death/death_result.h"
#include "game/death/death_service.h"
#include "game/death/death_state.h"
#include "game/items/equipment_result.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_service.h"
#include "game/magic/spell_catalog.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/map_mutation_service.h"
#include "game/quests/quest_catalog.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"
#include "game/quests/world_flag_catalog.h"
#include "game/world/travel_state.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_monster_state.h"

namespace ddd {

GameStateData::GameStateData() {
    travel_state = make<TravelState>();
    world_monster_state = make<WorldMonsterState>();
    turn_counter_state = make<TurnCounterState>();
    death_state = make<DeathState>();
    world_flag_catalog = make<WorldFlagCatalog>();
    game_flag_state = make<GameFlagState>();
    quest_item_state = make<QuestItemState>();
    quest_catalog = make<QuestCatalog>();
    map_mutation_service = make<MapMutationService>();
}

Int GameStateData::get_travel_mode() {
    return TravelState::to_world_travel_mode(travel_state->mode);
}

void GameStateData::set_travel_mode(Int value) {
    // Nr. 399: die Skala kennt nur "beritten". Wer den unveraenderten
    // Wert zurueckschreibt (jeder Weltkartenschritt), darf aus dem
    // Einhorn kein Pferd machen.
    if (value == get_travel_mode()) {
        return;
    }
    travel_state->mode = TravelState::from_world_travel_mode(value);
}

Int GameStateData::get_player_hp() {
    return character != nullptr ? character->vitality : 0;
}

void GameStateData::set_player_hp(Int value) {
    if (character != nullptr) {
        character->vitality = value;
    }
}

Int GameStateData::get_player_max_hp() {
    return character != nullptr ? character->vitality_max : 0;
}

void GameStateData::set_player_max_hp(Int value) {
    if (character != nullptr) {
        character->vitality_max = value;
    }
}

Int GameStateData::get_player_poison_factor() {
    return character != nullptr ? character->poison_level : 0;
}

void GameStateData::set_player_poison_factor(Int value) {
    if (character != nullptr) {
        character->poison_level = value;
    }
}

void GameStateData::_ready() {
    _initialize_quest_state();
    if (!has_started_new_game) {
        begin_new_game();
    }
}

void GameStateData::begin_new_game() {
    _initialize_quest_state();
    player_map_position = NEW_GAME_START_POSITION;
    travel_state = make<TravelState>();
    has_started_new_game = true;
    if (character == nullptr) {
        _create_default_character();
    }
    _reset_location_state();
}

void GameStateData::start_new_game() {
    begin_new_game();
}

// Baut den Laufzeitzustand fuer einen neuen Charakterlauf vollstaendig neu
// auf. Der Charakter selbst wird anschliessend ausschliesslich durch
// CharacterCreationController erzeugt.
void GameStateData::prepare_for_character_creation() {
    _recreate_runtime_services();
    player_map_position = NEW_GAME_START_POSITION;
    travel_state = make<TravelState>();
    has_started_new_game = true;
    character = nullptr;
    death_state = make<DeathState>();
    _reset_location_state();
    clear_active_combat();
    clear_encounter();
}

// Atomarer Austausch des fachlichen Runtime-Zustands. Der Autoload-Knoten
// bleibt stabil, damit Szenen keine veraltete /root/GameState-Referenz
// behalten. Charakter, Dienste und Signalquellen stammen vollstaendig aus
// der frischen Quellinstanz.
void GameStateData::replace_runtime_state(Ref<GameStateData> source) {
    if (source == nullptr) {
        return;
    }
    _disconnect_runtime_service_signals();
    source->_disconnect_runtime_service_signals();
    player_map_position = source->player_map_position;
    travel_state = source->travel_state;
    has_started_new_game = source->has_started_new_game;
    character = source->character;
    current_area_id = source->current_area_id;
    previous_area_id = source->previous_area_id;
    player_local_position = source->player_local_position;
    saved_world_position = source->saved_world_position;
    is_inside_location = source->is_inside_location;
    dungeon_runtime_state = source->dungeon_runtime_state;
    world_monster_state = source->world_monster_state;
    turn_counter_state = source->turn_counter_state;
    pending_encounter = nullptr;
    encounter_origin_world_position = INVALID_ENCOUNTER_ORIGIN;
    encounter_return_scene = ""_s;
    encounter_in_progress = false;
    active_combat = nullptr;
    world_flag_catalog = source->world_flag_catalog;
    game_flag_state = source->game_flag_state;
    quest_item_state = source->quest_item_state;
    quest_catalog = source->quest_catalog;
    quest_state_service = source->quest_state_service;
    map_mutation_service = source->map_mutation_service;
    death_state = source->death_state;
    _connect_runtime_service_signals();
    character_updated.emit(character);
}

// Erstellt eine neue, leere Charakterinstanz und macht sie zur aktiven
// Charakterinstanz. Fuer die eigentliche originalgetreue Erstellung siehe
// CharacterCreationController/CharacterCreationRules -- diese Methode ist
// nur der GameState-seitige Einstiegspunkt.
Ref<CharacterData> GameStateData::create_new_character() {
    character = make<CharacterData>();
    return character;
}

// Uebernimmt das Ergebnis einer abgeschlossenen Charaktererstellung als
// aktive Charakterinstanz.
void GameStateData::apply_character_creation_result(Ref<CharacterData> new_character) {
    character = new_character;
    character_updated.emit(character);
}

// Setzt die aktive Charakterinstanz zurueck (kein Charakter vorhanden).
void GameStateData::reset_character() {
    character = nullptr;
    character_updated.emit(Variant());
}

bool GameStateData::has_valid_character() {
    return character != nullptr && character->is_valid();
}

String GameStateData::get_character_summary() {
    if (character == nullptr) {
        return "Kein Charakter erstellt."_s;
    }
    return character->describe();
}

// Betritt einen Ort. `player_map_position` (die Aussenweltkoordinate)
// bleibt dabei unveraendert -- sie wird lediglich als
// `saved_world_position` gesichert, damit `leave_location()` sie spaeter
// wiederherstellen kann. Originalverhalten: `ddd.twnb.prg` liest/schreibt
// die Aussenwelt-X/Y-Adressen waehrend des gesamten Ortsbesuchs nie
// (siehe docs/location_entry_analysis.md Abschnitt 8).
void GameStateData::enter_location(Int area_id, Vector2i local_start) {
    saved_world_position = player_map_position;
    previous_area_id = current_area_id;
    current_area_id = area_id;
    player_local_position = local_start;
    is_inside_location = true;
}

// Verlaesst den aktuellen Ort und stellt die zuvor gesicherte
// Aussenweltposition wieder her. Originalverhalten: `POKE2,0` plus
// Neuladen des Overworld-Treibers (siehe
// docs/location_entry_analysis.md Abschnitt 2).
void GameStateData::leave_location() {
    previous_area_id = current_area_id;
    current_area_id = AREA_OVERWORLD;
    player_map_position = saved_world_position;
    player_local_position = INVALID_LOCAL_POSITION;
    is_inside_location = false;
}

bool GameStateData::is_in_overworld() {
    return current_area_id == AREA_OVERWORLD;
}

bool GameStateData::is_in_location() {
    return !is_in_overworld();
}

// Cerfax kann den Spieler kostenlos heilen (ddd.twnb.prg Zeilen 504-516):
// HP auf Maximum, Giftfaktor auf 0. Der Bildschirmeffekt (Abschnitt 9.10)
// ist Sache des Aufrufers, nicht des Zustands.
void GameStateData::heal_player() {
    if (character == nullptr) {
        return;
    }
    character->vitality = character->vitality_max;
    character->poison_level = 0;
    character_updated.emit(character);
}

// Cerfax erhoeht die "Empfaenglichkeit fuer Magie" (ddd.twnb.prg Z. 1000-1006):
// das Astralmaximum wird auf `new_maximum` gesetzt, die aktuellen
// Astralpunkte auf denselben Wert (Z. 1004/1006 kopieren das neue Maximum in
// die aktuellen Punkte -- der Charakter ist danach voll aufgeladen). Die
// Entscheidung, OB und mit welchem Wert das geschieht, trifft der Aufrufer
// (siehe CerfaxDialogueData.magic_receptivity_for_level()).
void GameStateData::raise_magic_receptivity(Int new_maximum) {
    if (character == nullptr) {
        return;
    }
    character->astral_energy_max = maxi(new_maximum, 0);
    character->astral_energy = character->astral_energy_max;
    character_updated.emit(character);
}

// Ausruestungswechsel-Wrapper (siehe scripts/items/equipment_service.gd,
// docs/equipment_system_analysis.md). Dient zugleich als Debughook fuer
// MCP-Tests (`game_eval`) -- Statusanzeige/Kampfwerte duerfen nicht per
// Frame pollen, deshalb loest jede erfolgreiche Aenderung `character_updated`
// aus (identisches Muster wie heal_player()).
Ref<EquipmentResult> GameStateData::equip_weapon(Int weapon_id) {
    if (character == nullptr) {
        return nullptr;
    }
    Ref<EquipmentResult> result = EquipmentService::equip_weapon(character, weapon_id);
    if (result->success) {
        character_updated.emit(character);
    }
    return result;
}

Ref<EquipmentResult> GameStateData::equip_armor(Int armor_id) {
    if (character == nullptr) {
        return nullptr;
    }
    Ref<EquipmentResult> result = EquipmentService::equip_armor(character, armor_id);
    if (result->success) {
        character_updated.emit(character);
    }
    return result;
}

Ref<EquipmentResult> GameStateData::equip_shield(Int shield_id) {
    if (character == nullptr) {
        return nullptr;
    }
    Ref<EquipmentResult> result = EquipmentService::equip_shield(character, shield_id);
    if (result->success) {
        character_updated.emit(character);
    }
    return result;
}

Ref<EquipmentResult> GameStateData::unequip_shield() {
    if (character == nullptr) {
        return nullptr;
    }
    Ref<EquipmentResult> result = EquipmentService::unequip_shield(character);
    character_updated.emit(character);
    return result;
}

// Debughook (Auftrag Stufe 2.9): fuegt eine Waffen-/Ruestungs-/Schild-ID
// zum Besitz hinzu. Ausschliesslich fuer Tests/Livetests gedacht, solange
// Haendler/Beute nicht Teil dieses Projekts sind -- wird nie automatisch
// im normalen Spiel (New Game, siehe game_state.gd begin_new_game())
// aufgerufen. `catalog` ist "weapon"/"armor"/"shield"
// (EquipmentService.SLOT_*).
bool GameStateData::debug_grant_item(String catalog, Int item_id) {
    if (character == nullptr) {
        return false;
    }
    bool granted = InventoryService::grant_item(character, catalog, item_id);
    if (granted) {
        character_updated.emit(character);
    }
    return granted;
}

// Debughook (Auftrag Stufe 2.9): leert Besitz und Ausruestung vollstaendig.
// Ausschliesslich fuer Tests/Livetests gedacht.
void GameStateData::debug_clear_inventory() {
    if (character == nullptr) {
        return;
    }
    InventoryService::clear_all(character);
    character_updated.emit(character);
}

// Debughook (Aufgabenstufe 2, siehe docs/combat_magic_analysis.md Abschnitt
// 2 Punkt 8/14): fuegt eine Zauber-ID zum bekannten Zauberrepertoire hinzu.
// Ausschliesslich fuer Tests/Livetests gedacht -- wird NIE automatisch im
// normalen Spiel aufgerufen (der Spieler kennt originalgetreu keinen
// Zauber zu Spielbeginn, siehe CharacterData.known_spell_ids-Dokumentation).
bool GameStateData::debug_grant_spell(Int spell_id) {
    if (character == nullptr) {
        return false;
    }
    if (SpellCatalog::get_spell(spell_id) == nullptr) {
        return false;
    }
    if (character->known_spell_ids.has(spell_id)) {
        return false;
    }
    character->known_spell_ids.append(spell_id);
    character_updated.emit(character);
    return true;
}

// Debughook (Aufgabenstufe 2, siehe docs/combat_magic_analysis.md Abschnitt
// 3): setzt Astralenergie und -maximum direkt. Ausschliesslich fuer Tests/
// Livetests gedacht -- im normalen Spiel setzt das Astralmaximum genau eine
// Stelle, und die steht direkt hier darueber: raise_magic_receptivity()
// (Cerfax, `twnb` Z. 1000-1006).
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 121): hier stand "das Original
// erhoeht das Astralmaximum ausschliesslich ueber den noch nicht
// implementierten Koenigs-Levelaufstieg". Beide Haelften waren falsch. Der
// Koenig ist gebaut (ProgressionService.apply_level_up_at_king(), von
// KingConversation gerufen) und ruehrt das Astralmaximum nicht an
// (docs/king_level_up_analysis.md); ein Durchlauf durch alle achtzehn
// Treiber findet fuer 49236/49237 genau EINEN Schreibzugriff, und der
// gehoert Cerfax. Geprueft von tests/test_astral_maximum_single_writer.gd.
void GameStateData::debug_set_astral_energy(Int current, Int max_value) {
    if (character == nullptr) {
        return;
    }
    character->astral_energy_max = maxi(max_value, 0);
    character->astral_energy = clampi(current, 0, character->astral_energy_max);
    character_updated.emit(character);
}

// Startet eine Zufallsbegegnung (siehe WorldEncounterRoller). Ignoriert den
// Aufruf, wenn bereits eine Begegnung laeuft, damit niemals zwei
// PendingEncounter-Instanzen gleichzeitig existieren koennen (siehe
// has_pending_encounter()).
void GameStateData::begin_encounter(Ref<WorldEncounterData> encounter_data) {
    if (encounter_in_progress) {
        push_warning("GameState: begin_encounter() ignoriert -- Begegnung laeuft bereits."_s);
        return;
    }
    pending_encounter = encounter_data;
    encounter_origin_world_position = player_map_position;
    encounter_return_scene = encounter_data->return_scene;
    encounter_in_progress = true;
    encounter_started.emit(encounter_data);
}

// Beendet die aktuelle Begegnung (regulaer oder per Debug-Ruecksprung) und
// setzt den Begegnungszustand vollstaendig zurueck.
void GameStateData::clear_encounter() {
    pending_encounter = nullptr;
    encounter_origin_world_position = INVALID_ENCOUNTER_ORIGIN;
    encounter_return_scene = ""_s;
    encounter_in_progress = false;
    encounter_cleared.emit();
}

bool GameStateData::has_pending_encounter() {
    return encounter_in_progress && pending_encounter != nullptr;
}

// Initialisiert den statischen Kampfzustand fuer die uebergebene Begegnung
// (Aufgabenstufe 3). Ignoriert den Aufruf, wenn bereits ein Kampf laeuft --
// es kann niemals mehr als eine ActiveCombat-Instanz gleichzeitig existieren
// (analog zu begin_encounter()/has_pending_encounter()).
void GameStateData::begin_combat(Ref<WorldEncounterData> encounter_data, Ref<RandomNumberGenerator> rng) {
    if (has_active_combat()) {
        push_warning("GameState: begin_combat() ignoriert -- Kampf laeuft bereits."_s);
        return;
    }
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter_data, rng != nullptr ? rng : make<RandomNumberGenerator>());
    // Referenziert die einzige lebende CharacterData-Instanz (siehe
    // CombatState-Klassendoku "character") -- keine Kopie der Spieler-
    // Vitalitaet im Kampfzustand.
    combat->character = character;
    combat->game_state = Ref<GameStateData>(this);
    active_combat = combat;
}

bool GameStateData::has_active_combat() {
    return active_combat != nullptr && active_combat->is_ready();
}

void GameStateData::clear_active_combat() {
    active_combat = nullptr;
}

// Einziger Einstiegspunkt fuer jede belegte toedliche Vitalitaetsaenderung
// (siehe docs/death_architecture.md, Architekturregel "DeathService
// entscheidet über Tod" -- CombatState/WorldTurnProcessor rufen diese
// Methode, statt selbst zu entscheiden). Setzt die Abbruch-Diagnosefelder
// (F3, Aufgabenstufe 6) anhand des Zustands UNMITTELBAR VOR dem Ausloeser --
// reine Diagnose, keine eigene Abbruchlogik (der eigentliche Abbruch
// geschieht strukturell durch DeathFlowController.change_scene_to_file()).
Ref<DeathResult> GameStateData::request_death(Int cause, String source_id, String source_context, Int turns_played) {
    Ref<DeathRequest> request = make<DeathRequest>(character, cause, source_id, source_context, turns_played);
    Ref<DeathResult> result = DeathService::check_and_apply(character, death_state, request);
    if (result->triggered) {
        death_state->combat_aborted = has_active_combat();
        death_state->conversation_aborted = is_inside_location;
        death_state->world_turn_aborted = !death_state->combat_aborted;
        death_triggered.emit(result);
    }
    return result;
}

// Reiner Entwicklungshilfe-Ruecksprung in die Aussenwelt ohne Kampf (siehe
// docs/turn_and_encounter_system_analysis.md Abschnitt 3: kein
// Originalvorbild, da das Original ausser der Flucht keinen
// Begegnungsabbruch kennt -- und die ist gebaut, siehe
// CombatEscapeService und CombatMovementRules.resolve_enemy_step();
// KORRIGIERT 2026-08-21, Abweichung Nr. 125). Stellt die gesicherte
// Weltposition wieder her und raeumt Kampf- und Begegnungszustand gemeinsam
// auf, damit PendingEncounter und ActiveCombat nie widersprechen (siehe
// active_combat-Klassendoku).
void GameStateData::complete_encounter_debug_return() {
    if (!has_pending_encounter()) {
        return;
    }
    _return_to_overworld_after_encounter();
}

// Regulaerer Kampfabschluss (Aufgabenstufe 3, siehe
// docs/combat_completion_analysis.md): identische Zustandsbereinigung wie
// complete_encounter_debug_return(), aber der eigene, dokumentierte
// Aufrufpfad nach Sieg/Niederlage (CombatFieldController, ueber
// CombatCompletionService) -- vergibt/veraendert selbst keine Erfahrung
// (bereits in Aufgabenstufe 2 vollstaendig verarbeitet), heilt keine
// Niederlage.
void GameStateData::complete_encounter_regular_return() {
    if (!has_pending_encounter()) {
        return;
    }
    _return_to_overworld_after_encounter();
}

// Legt den Fensterinhalt fuer die naechste Szene ab (Nr. 262, siehe
// `carried_screen_messages`). Ein leerer Schnappschuss wird verworfen.
void GameStateData::carry_screen_messages(Array snapshot) {
    if (snapshot.is_empty()) {
        return;
    }
    carried_screen_messages = snapshot.duplicate();
}

// Holt den abgelegten Fensterinhalt und leert den Speicher -- er gehoert
// genau einer Szene, nicht jeder folgenden.
Array GameStateData::take_carried_screen_messages() {
    Array carried = carried_screen_messages;
    carried_screen_messages = Array();
    return carried;
}

void GameStateData::_return_to_overworld_after_encounter() {
    if (encounter_origin_world_position != INVALID_ENCOUNTER_ORIGIN) {
        player_map_position = encounter_origin_world_position;
    }
    clear_active_combat();
    clear_encounter();
}

// KEINE Rundenkopf-Sperre mehr (Abweichung Nr. 94). Hier stand
// `suppress_world_entry_turn = true` mit der Begruendung, `twna` Z. 57 ff.
// kehrten per `GOTO` statt per `RUN` zurueck. Das Sprungziel ist aber
// Z. 3 (Z. 151 Flucht, Z. 255/258 Sieg), und Z. 3 faellt auf Z. 4 durch --
// dieselbe Durchfallregel, aus der Nr. 79.4 den Eintrittszug ueberhaupt
// erst hergeleitet hatte.

void GameStateData::_reset_location_state() {
    current_area_id = AREA_OVERWORLD;
    previous_area_id = AREA_OVERWORLD;
    player_local_position = INVALID_LOCAL_POSITION;
    saved_world_position = NEW_GAME_START_POSITION;
    is_inside_location = false;
    dungeon_runtime_state = nullptr;
    // ddd.prep.prg Z. 1450 setzt beim Spielstart einen festen Gegnerslot:
    // die Seeschlange im Startsee (siehe docs/new_game_start_analysis.md
    // Abschnitt 4). Kein Begegnungswurf, sondern vorbelegter Zustand.
    world_monster_state = WorldMonsterState::for_new_game();
    // `ddd.prep.prg` Z. 1200 nullt 49152-49400, also auch den Zugzaehler.
    turn_counter_state = make<TurnCounterState>();
}

// Uebergangs-Standardcharakter fuer Aufrufer, die noch keine echte
// Charaktererstellung durchlaufen haben (z.B. bestehende Tests fuer
// Druidenhuette/Heilung). `character_name` bleibt bewusst leer, damit
// `has_valid_character()` weiterhin `false` meldet.
void GameStateData::_create_default_character() {
    character = make<CharacterData>();
    character->vitality = DEFAULT_MAX_HP;
    character->vitality_max = DEFAULT_MAX_HP;
    character->poison_level = 0;
    // Dieselben Rationen wie nach einer echten Charaktererstellung. Bis zum
    // 2026-08-22 blieb `food` hier auf dem Feldstandard 0, und damit schlug
    // der Hungerwurf aus `twna` Z. 262/263 mit 1 zu 3 in JEDEM Zug an --
    // "DU HUNGERST!" schob sich zwischen die Zeilen, die eine Suite gerade
    // pruefte. Der Platzhalter ist ueber den leeren `character_name`
    // ungueltig (siehe oben), nicht ueber leere Vorraete; die Nulldiaet war
    // eine Luecke, keine Regel. Vorher raeumte sie jede betroffene Suite
    // einzeln weg.
    character->food = CharacterCreationRules::START_FOOD;
    character_updated.emit(character);
}

Int GameStateData::get_world_actor_graphic_id() {
    switch (get_travel_mode()) {
        case WorldTileTypes::TravelMode::FOOT: {
            return WORLD_ACTOR_FOOT_GRAPHIC_ID;
        }
        case WorldTileTypes::TravelMode::MOUNTED: {
            // `26 + $C005`: das Einhorn hat seine eigene Figur (Nr. 488).
            if (travel_state->mode == TravelState::Mode::MOUNT) {
                return WORLD_ACTOR_UNICORN_GRAPHIC_ID;
            }
            return WORLD_ACTOR_HORSE_GRAPHIC_ID;
        }
        case WorldTileTypes::TravelMode::SHIP: {
            return WORLD_ACTOR_SHIP_GRAPHIC_ID;
        }
        case WorldTileTypes::TravelMode::FLIGHT: {
            return WORLD_ACTOR_FLIGHT_GRAPHIC_ID;
        }
    }
    push_warning("GameState: Unbekannter TravelMode %d, nutze Spieler zu Fuss."_s % get_travel_mode());
    return WORLD_ACTOR_FOOT_GRAPHIC_ID;
}

String GameStateData::get_travel_mode_display_name() {
    switch (get_travel_mode()) {
        case WorldTileTypes::TravelMode::FOOT: {
            return "zu Fuss"_s;
        }
        case WorldTileTypes::TravelMode::MOUNTED: {
            return "Pferd"_s;
        }
        case WorldTileTypes::TravelMode::SHIP: {
            return "Schiff"_s;
        }
        case WorldTileTypes::TravelMode::FLIGHT: {
            return "Flug"_s;
        }
    }
    return "unbekannt"_s;
}

void GameStateData::reset_for_tests() {
    _initialize_quest_state();
    game_flag_state->configure(world_flag_catalog);
    if (!quest_item_state->load_default()) {
        push_error(quest_item_state->last_error);
    }
    player_map_position = NEW_GAME_START_POSITION;
    travel_state = make<TravelState>();
    has_started_new_game = false;
    has_shown_boot_intro = false;
    character = nullptr;
    death_state = make<DeathState>();
    _create_default_character();
    _reset_location_state();
    clear_active_combat();
    clear_encounter();
}

void GameStateData::_initialize_quest_state() {
    if (world_flag_catalog == nullptr) {
        world_flag_catalog = make<WorldFlagCatalog>();
    }
    if (game_flag_state == nullptr) {
        game_flag_state = make<GameFlagState>();
    }
    if (quest_item_state == nullptr) {
        quest_item_state = make<QuestItemState>();
    }
    if (quest_catalog == nullptr) {
        quest_catalog = make<QuestCatalog>();
    }
    if (map_mutation_service == nullptr) {
        map_mutation_service = make<MapMutationService>();
    }
    if (!world_flag_catalog->load_default()) {
        push_error(world_flag_catalog->last_error);
    }
    if (!game_flag_state->world_flag_changed.is_connected(
            method(this, &GameStateData::_on_world_flag_changed, "_on_world_flag_changed"_s))) {
        game_flag_state->world_flag_changed.connect(method(this, &GameStateData::_on_world_flag_changed, "_on_world_flag_changed"_s));
    }
    if (game_flag_state->catalog == nullptr) {
        game_flag_state->configure(world_flag_catalog);
    }
    if (quest_item_state->definitions.is_empty()) {
        if (!quest_item_state->load_default()) {
            push_error(quest_item_state->last_error);
        }
    }
    if (!quest_item_state->quest_item_changed.is_connected(
            method(this, &GameStateData::_on_quest_item_changed, "_on_quest_item_changed"_s))) {
        quest_item_state->quest_item_changed.connect(method(this, &GameStateData::_on_quest_item_changed, "_on_quest_item_changed"_s));
    }
    if (quest_catalog->quests.is_empty()) {
        if (!quest_catalog->load_default()) {
            push_error(quest_catalog->last_error);
        }
    }
    if (quest_state_service == nullptr) {
        quest_state_service = make<QuestStateService>(quest_catalog);
        quest_state_service->quest_step_changed.connect(method(this, &GameStateData::_on_quest_step_changed, "_on_quest_step_changed"_s));
        quest_state_service->quest_completed.connect(method(this, &GameStateData::_on_quest_completed, "_on_quest_completed"_s));
    }
    if (!map_mutation_service->map_mutation_applied.is_connected(
            method(this, &GameStateData::_on_map_mutation_applied, "_on_map_mutation_applied"_s))) {
        map_mutation_service->map_mutation_applied.connect(
            method(this, &GameStateData::_on_map_mutation_applied, "_on_map_mutation_applied"_s));
    }
}

void GameStateData::_recreate_runtime_services() {
    _disconnect_runtime_service_signals();
    world_flag_catalog = make<WorldFlagCatalog>();
    game_flag_state = make<GameFlagState>();
    quest_item_state = make<QuestItemState>();
    quest_catalog = make<QuestCatalog>();
    quest_state_service = nullptr;
    map_mutation_service = make<MapMutationService>();
    _initialize_quest_state();
}

void GameStateData::_connect_runtime_service_signals() {
    if (game_flag_state != nullptr
        && !game_flag_state->world_flag_changed.is_connected(
            method(this, &GameStateData::_on_world_flag_changed, "_on_world_flag_changed"_s))) {
        game_flag_state->world_flag_changed.connect(method(this, &GameStateData::_on_world_flag_changed, "_on_world_flag_changed"_s));
    }
    if (quest_item_state != nullptr
        && !quest_item_state->quest_item_changed.is_connected(
            method(this, &GameStateData::_on_quest_item_changed, "_on_quest_item_changed"_s))) {
        quest_item_state->quest_item_changed.connect(method(this, &GameStateData::_on_quest_item_changed, "_on_quest_item_changed"_s));
    }
    if (quest_state_service != nullptr) {
        if (!quest_state_service->quest_step_changed.is_connected(
                method(this, &GameStateData::_on_quest_step_changed, "_on_quest_step_changed"_s))) {
            quest_state_service->quest_step_changed.connect(
                method(this, &GameStateData::_on_quest_step_changed, "_on_quest_step_changed"_s));
        }
        if (!quest_state_service->quest_completed.is_connected(
                method(this, &GameStateData::_on_quest_completed, "_on_quest_completed"_s))) {
            quest_state_service->quest_completed.connect(method(this, &GameStateData::_on_quest_completed, "_on_quest_completed"_s));
        }
    }
    if (map_mutation_service != nullptr
        && !map_mutation_service->map_mutation_applied.is_connected(
            method(this, &GameStateData::_on_map_mutation_applied, "_on_map_mutation_applied"_s))) {
        map_mutation_service->map_mutation_applied.connect(
            method(this, &GameStateData::_on_map_mutation_applied, "_on_map_mutation_applied"_s));
    }
}

void GameStateData::_disconnect_runtime_service_signals() {
    if (game_flag_state != nullptr
        && game_flag_state->world_flag_changed.is_connected(
            method(this, &GameStateData::_on_world_flag_changed, "_on_world_flag_changed"_s))) {
        game_flag_state->world_flag_changed.disconnect(method(this, &GameStateData::_on_world_flag_changed, "_on_world_flag_changed"_s));
    }
    if (quest_item_state != nullptr
        && quest_item_state->quest_item_changed.is_connected(
            method(this, &GameStateData::_on_quest_item_changed, "_on_quest_item_changed"_s))) {
        quest_item_state->quest_item_changed.disconnect(method(this, &GameStateData::_on_quest_item_changed, "_on_quest_item_changed"_s));
    }
    if (quest_state_service != nullptr) {
        if (quest_state_service->quest_step_changed.is_connected(
                method(this, &GameStateData::_on_quest_step_changed, "_on_quest_step_changed"_s))) {
            quest_state_service->quest_step_changed.disconnect(
                method(this, &GameStateData::_on_quest_step_changed, "_on_quest_step_changed"_s));
        }
        if (quest_state_service->quest_completed.is_connected(method(this, &GameStateData::_on_quest_completed, "_on_quest_completed"_s))) {
            quest_state_service->quest_completed.disconnect(method(this, &GameStateData::_on_quest_completed, "_on_quest_completed"_s));
        }
    }
    if (map_mutation_service != nullptr
        && map_mutation_service->map_mutation_applied.is_connected(
            method(this, &GameStateData::_on_map_mutation_applied, "_on_map_mutation_applied"_s))) {
        map_mutation_service->map_mutation_applied.disconnect(
            method(this, &GameStateData::_on_map_mutation_applied, "_on_map_mutation_applied"_s));
    }
}

void GameStateData::_on_world_flag_changed(String flag_id, Variant old_value, Variant new_value) {
    world_flag_changed.emit(flag_id, old_value, new_value);
}

void GameStateData::_on_quest_item_changed(String item_id, Int old_amount, Int new_amount) {
    quest_item_changed.emit(item_id, old_amount, new_amount);
}

void GameStateData::_on_quest_step_changed(String quest_id, String old_step_id, String new_step_id) {
    quest_step_changed.emit(quest_id, old_step_id, new_step_id);
}

void GameStateData::_on_quest_completed(String quest_id) {
    quest_completed.emit(quest_id);
}

void GameStateData::_on_map_mutation_applied(String mutation_id, Int changed_tiles) {
    map_mutation_applied.emit(mutation_id, changed_tiles);
}

static const ClassBinder<GameStateData> binder_GameStateData("GameStateData", "res://scripts/core/game_state.gd", [](ClassInfo& c) {
    c.field("player_map_position", &GameStateData::player_map_position);
    c.field("travel_state", &GameStateData::travel_state);
    c.property(
        "travel_mode", [](Object* o) { return Variant(static_cast<GameStateData*>(o)->get_travel_mode()); },
        [](Object* o, const Variant& v) { static_cast<GameStateData*>(o)->set_travel_mode(v.to<Int>()); });
    c.field("has_started_new_game", &GameStateData::has_started_new_game);
    c.field("character", &GameStateData::character);
    c.field("current_area_id", &GameStateData::current_area_id);
    c.field("previous_area_id", &GameStateData::previous_area_id);
    c.field("player_local_position", &GameStateData::player_local_position);
    c.field("saved_world_position", &GameStateData::saved_world_position);
    c.field("is_inside_location", &GameStateData::is_inside_location);
    c.field("turn_counter_state", &GameStateData::turn_counter_state);
    c.field("encounter_return_scene", &GameStateData::encounter_return_scene);
    c.field("encounter_in_progress", &GameStateData::encounter_in_progress);
    c.field("death_state", &GameStateData::death_state);
    c.field("quest_item_state", &GameStateData::quest_item_state);
    c.method("has_active_combat", &GameStateData::has_active_combat);
});

}  // namespace ddd
