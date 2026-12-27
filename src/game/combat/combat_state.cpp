#include "game/combat/combat_state.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_equipment_calculator.h"
#include "game/combat/combat_equipment_values.h"
#include "game/combat/combat_escape_result.h"
#include "game/combat/combat_escape_service.h"
#include "game/combat/combat_line_of_sight_service.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_movement_rules.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/combat/enemy_group_composition.h"
#include "game/combat/enemy_group_composition_service.h"
#include "game/combat/line_of_sight_result.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/weapon_data.h"
#include "game/loot/combat_loot_result.h"
#include "game/loot/loot_roll_service.h"
#include "game/magic/astral_service.h"
#include "game/magic/combat_spell_targeting_service.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/magic/spell_target_result.h"
#include "game/magic/spell_target_type.h"
#include "game/magic/wunderheilung_effect_service.h"
#include "game/map/world_tile_types.h"
#include "game/progression/progression_service.h"
#include "game/world/swamp_gas_result.h"
#include "game/world/swamp_gas_service.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_data.h"
#include "game/world/world_monster_slot.h"

namespace ddd {

const Dictionary& CombatState::Phase::dictionary() {
    static const Dictionary value = dict(
        {{"UNINITIALIZED"_s, UNINITIALIZED},
         {"SETUP"_s, SETUP},
         {"PLAYER_TURN"_s, PLAYER_TURN},
         {"ENEMY_TURN"_s, ENEMY_TURN},
         {"ROUND_END"_s, ROUND_END},
         {"VICTORY"_s, VICTORY},
         {"DEFEAT"_s, DEFEAT},
         {"ESCAPED"_s, ESCAPED},
         {"DEBUG_RETURN"_s, DEBUG_RETURN}});
    return value;
}

const Dictionary& CombatState::ENEMY_COMBAT_NAME_OVERRIDES() {
    static const Dictionary value = dict(
        {{"Brueckentrolle"_s, "TROLL"_s},
         {"Moorleichen"_s, "ZOMBIE"_s},
         {"Waldschrate"_s, "WALDSCHRAT"_s},  // Nr. 106: `data/enemies/world_enemies.json` fuehrt PROJEKTnamen (gemischte
                                             // Schreibung, dienen als Schluessel des `project_encounter_mapping`), keine
                                             // Anzeigetexte. Bei den fuenf oben faellt das nicht auf, weil `.to_upper()`
                                             // den Originalnamen trifft -- "Raeuber" ergibt dagegen "RAEUBER", und
                                             // `twna` Z. 593 schreibt an dieser Stelle "RÄUBER".

         {"Raeuber"_s, "RÄUBER"_s}});
    return value;
}

// Baut das Kampffeld (CombatMapLoader) und platziert Spieler/Gegner. Liefert
// niemals eine Exception -- bei Fehlern bleibt phase UNINITIALIZED und
// initialization_error enthaelt eine lesbare Meldung. Nach erfolgreichem
// Aufbau steht die Phase direkt auf PLAYER_TURN (siehe Klassendoku: keine
// separate "READY"-Zwischenphase, PLAYER_TURN signalisiert bereits
// Eingabebereitschaft).
void CombatState::initialize_from_encounter(Ref<WorldEncounterData> p_encounter_data, Ref<RandomNumberGenerator> rng) {
    phase = Phase::SETUP;
    encounter_data = p_encounter_data;
    is_initialized = false;
    initialization_error = ""_s;
    round_number = 0;
    active_enemy_index = -1;
    action_consumed = false;
    last_action_result = nullptr;
    combat_finished = false;
    victory = false;
    defeat = false;
    escaped = false;
    defeat_cause = ""_s;
    last_enemy_turn_messages = TypedArray<String>();
    last_enemy_turn_message_color_spans = TypedArray<Dictionary>();
    last_enemy_turn_sound_events = TypedArray<String>();
    last_enemy_attack_animations = TypedArray<Dictionary>();
    last_raw_damage = 0;
    last_damage_reduction = 0;
    last_final_damage = 0;
    last_attack_was_critical = false;
    defeated_enemy_ids = TypedArray<String>();
    total_experience_awarded = 0;
    total_experience_penalty = 0;
    progression_processed = false;
    loot_result = nullptr;
    loot_generated = false;
    loot_generation_processed = false;
    loot_collection_processed = false;
    gold_awarded = false;
    if (encounter_data == nullptr) {
        initialization_error = "WorldEncounterData fehlt -- Kampf kann nicht initialisiert werden."_s;
        phase = Phase::UNINITIALIZED;
        return;
    }
    terrain_id = encounter_data->terrain_id;
    return_world_position = encounter_data->world_position;
    // Uebernimmt den vom Ausloeser (Weltkarte ODER Dungeon3D) gesetzten
    // Rueckkehrpfad (siehe WorldEncounterData.return_scene-Klassendoku).
    // Leerer String (z. B. in aelteren Testfixtures) laesst den Default
    // (Weltkarte) unveraendert -- kein Verhaltensbruch fuer bestehende
    // Aufrufer, die das Feld nicht setzen.
    if (!encounter_data->return_scene.is_empty()) {
        return_scene = encounter_data->return_scene;
    }
    encounter_seed = rng->get_seed();
    _rng = rng;
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    map_data = loader->build_for_encounter(encounter_data, encounter_data->travel_mode, rng);
    if (map_data == nullptr) {
        initialization_error = loader->last_error;
        phase = Phase::UNINITIALIZED;
        return;
    }
    player_actor = _build_player_actor(map_data);
    enemy_actors = _build_enemy_actors(map_data, encounter_data, rng);
    // Beutewurf (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md
    // Abschnitt 3): laeuft originalgetreu HIER, VOR dem ersten Spielerzug
    // (Z. 70), nicht erst bei Sieg. `encounter_data.player_level` statt
    // `character.level`, weil GameStateData.begin_combat() `character` erst
    // NACH diesem Aufruf zuweist (siehe Klassendoku "character") --
    // `encounter_data.player_level` wurde von WorldEncounterRoller bereits
    // beim Begegnungswurf (unmittelbar vor Kampfbeginn, keine
    // Stufenaufstiegsmoeglichkeit dazwischen) mit demselben Wert gefuellt.
    if (!enemy_actors.is_empty()) {
        // Z. 70 `1+FNR(20+SU*(1+MZ/16))`: die Goldformel rechnet mit dem
        // 0-basierten Hoechstindex `MZ`, nicht mit der Mitgliederzahl
        // (siehe docs/mixed_enemy_groups_analysis.md Abschnitt 2/6).
        //
        // Hier stand bis zum 2026-08-21 eine Weiche auf
        // `LootRollService.roll_dungeon_combat_loot()` fuer Begegnungen mit
        // `resolved_stats` -- der Rest des alten Wegs, auf dem
        // Dungeonkaempfe im 11x11-Kampffeld landeten (Abweichung Nr. 127).
        // Der Dungeon kaempft in DungeonCombatState und wuerfelt sein Gold
        // selbst.
        loot_result = LootRollService::roll_combat_loot(
            enemy_actors, encounter_data->player_level,
            EnemyGroupCompositionService::group_size_to_original_mz(encounter_data->enemy_count), rng);
        loot_generated = loot_result->generation_processed;
        loot_generation_processed = true;
    }
    is_initialized = true;
    phase = Phase::PLAYER_TURN;
}

// true ab erfolgreichem Aufbau bis zur Bereinigung (clear()), unabhaengig
// davon, in welcher aktiven Phase sich der Kampf gerade befindet (siehe
// Phasenmodell in der Klassendoku).
bool CombatState::is_ready() {
    return is_initialized && phase != Phase::UNINITIALIZED;
}

void CombatState::clear() {
    encounter_data = nullptr;
    terrain_id = -1;
    map_data = nullptr;
    player_actor = nullptr;
    enemy_actors = TypedArray<Ref<CombatActorState>>();
    last_group_composition = nullptr;
    phase = Phase::UNINITIALIZED;
    round_number = 0;
    active_enemy_index = -1;
    action_consumed = false;
    last_action_result = nullptr;
    combat_finished = false;
    victory = false;
    defeat = false;
    escaped = false;
    defeat_cause = ""_s;
    last_enemy_turn_messages = TypedArray<String>();
    last_enemy_turn_message_color_spans = TypedArray<Dictionary>();
    last_enemy_turn_sound_events = TypedArray<String>();
    last_enemy_attack_animations = TypedArray<Dictionary>();
    last_raw_damage = 0;
    last_damage_reduction = 0;
    last_final_damage = 0;
    last_attack_was_critical = false;
    defeated_enemy_ids = TypedArray<String>();
    total_experience_awarded = 0;
    total_experience_penalty = 0;
    progression_processed = false;
    loot_result = nullptr;
    loot_generated = false;
    loot_generation_processed = false;
    loot_collection_processed = false;
    gold_awarded = false;
    character = nullptr;
    game_state = nullptr;
    _rng = nullptr;
    is_initialized = false;
    initialization_error = ""_s;
}

TypedArray<Vector2i> CombatState::get_all_occupied_positions() {
    TypedArray<Vector2i> positions;
    if (player_actor != nullptr) {
        positions.append(player_actor->position);
    }
    for (Ref<CombatActorState> enemy : enemy_actors) {
        positions.append(enemy->position);
    }
    return positions;
}

bool CombatState::can_place_actor(Vector2i position) {
    if (map_data == nullptr || !map_data->is_inside(position)) {
        return false;
    }
    return !get_all_occupied_positions().has(position);
}

// Zugbeginn im Kampf -- der Teil von Z. 71
// ("KP=1:GOSUB275:SYS5681:IFQ=6THENGOSUB271"), der VOR der Eingabe laeuft
// und deshalb NICHT in apply_player_action() passt: der Sumpfgas-Wurf
// erzeugt zwei Meldungen und einen Klang, bevor der Spieler ueberhaupt eine
// Taste druecken kann (siehe docs/combat_swamp_gas_analysis.md).
//
// Der Zaubereffekt-/Betaeubungsabbau derselben Originalzeile (`GOSUB275`)
// bleibt dagegen in apply_player_action() (siehe dortige Begruendung) --
// beide Teile sind voneinander unabhaengig, das Sumpfgas liest und schreibt
// ausschliesslich den Giftfaktor.
//
// Aufrufstellen im Port: Kampfbeginn (nach der Ausruestungsansage aus
// Z. 69/70) und jeder Ruecksprung auf PLAYER_TURN -- im Original Z. 217
// ("NEXT:GOTO71") nach dem Gegnerzug und Z. 153/154 beim Zusatzzug durch
// GEWANDTHEIT. Liefert immer ein Ergebnis, auch wenn gar nicht gewuerfelt
// wurde.
Ref<SwampGasResult> CombatState::begin_player_turn() {
    if (phase != Phase::PLAYER_TURN || combat_finished) {
        return make<SwampGasResult>();
    }
    if (character == nullptr || map_data == nullptr || player_actor == nullptr) {
        return make<SwampGasResult>();
    }
    if (_awaiting_variable_amount || _awaiting_direction_spell != nullptr) {
        return make<SwampGasResult>();
    }
    _advance_turn_head();
    // Z. 73 `POKEP,27` -- der Zugkopf richtet die Figur wieder auf. Er steht
    // HINTER Z. 72 (`IFPEEK(49279)THEN…GOTO153`), wird bei stehender
    // Betaeubung also gar nicht erreicht (Nr. 285).
    if (!character->stunned) {
        _set_player_graphic(false);
    }
    // Z. 71 prueft `Q` -- die Kachel UNTER dem Spieler, nicht das
    // Weltkartenterrain der Begegnung. Ein Sumpf-Kampffeld besteht nur zu
    // rund 88 Prozent aus Sumpfkacheln (CombatMapLoader._SWAMP_STEPS), und
    // `Q` wird im Original bei jedem Schritt nachgefuehrt (Z. 90 "Q=J").
    if (map_data->get_tile(player_actor->position) != WorldTileTypes::Id::TERRAIN_SWAMP) {
        return make<SwampGasResult>();
    }
    return SwampGasService::roll(character, _rng);
}

// Wendet eine Spieleraktion an (Aufgabenstufe 2: MOVE/WAIT; MELEE_ATTACK
// siehe Aufgabenstufe 3). Nur ausserhalb PLAYER_TURN oder bei bereits
// beendetem Kampf sicher abgelehnt (kein Absturz). Verbraucht die Aktion
// den Zug, wird automatisch der Gegnerzug angestossen und -- falls kein
// Sieg/Niederlage eintritt -- direkt wieder PLAYER_TURN gesetzt.
// `defer_enemy_turn` haelt den Zug nach dem SPIELERHALBZUG an: Munition und
// Phase sind gesetzt, aber die Gegner haben noch nicht gehandelt. Der
// Aufrufer holt das mit `run_enemy_turn()` nach.
//
// **Abweichung Nr. 288, zweiter Teil -- die Reihenfolge.** Das Original
// fliegt ERST und laesst die Gegner DANACH ziehen:
//
//   110-121  die Bahnschleife: der Marker wandert Feld fuer Feld
//   122-147  Trefferauswertung und Meldung
//   153/154  LD=LD+1:POKE198,0 … -- Zugende, Abspruenge
//   155      Astralregeneration des Kampfes
//   158-217  der Gegnerzug, Bewegung in Z. 202-214
//
// Der Port loeste bis zum 2026-09-09 den GANZEN Zug synchron auf und
// spielte die Animation als Zugabe hinterher -- die Gegner standen damit
// schon auf ihren neuen Feldern, waehrend das Geschoss noch flog. Bei einem
// Fernkampfschuss ueber fuenf Felder sind das fast zwei Sekunden
// (`PROJECTILE_STEP_SECONDS` 0,22 je Feld plus 0,4 fuer den Marker).
//
// Die Vorgabe `false` laesst jeden bestehenden Aufrufer unveraendert: wer
// den Zug in einem Stueck will, bekommt ihn.
Ref<CombatActionResult> CombatState::apply_player_action(Ref<CombatAction> action, bool defer_enemy_turn) {
    Ref<CombatActionResult> result = make<CombatActionResult>();
    result->phase_before = phase;
    if (phase != Phase::PLAYER_TURN || player_actor == nullptr) {
        result->valid = false;
        result->blocked_reason = "not_player_turn"_s;
        result->phase_after = phase;
        return result;
    }
    // Zaubereffekt-/Betaeubungsabbau (Aufgabenstufe 3, siehe
    // docs/combat_magic_analysis.md Abschnitt 8/9, Z. 71 "GOSUB275") --
    // am ANFANG jedes neuen Spielerzugs, VOR der Betaeubungssperrpruefung
    // (Z. 72), NICHT am Ende des Zugs, der den Effekt gesetzt hat (sonst
    // waere ein soeben gewirkter Zauber noch im selben Zug dekrementiert --
    // im Original liegt der naechste GOSUB275-Aufruf immer eine volle
    // Zugrunde spaeter).
    _advance_turn_head();
    _turn_head_done = false;
    // Betaeubung sperrt den gesamten Zug (Aufgabenstufe 3, siehe
    // docs/combat_magic_analysis.md Abschnitt 9, Z. 72
    // "IFPEEK(49279)THENPRINT"DU BIST BETÄUBT.":GOTO153") -- keine
    // Eingabe wird verarbeitet, der Zug gilt trotzdem als verbraucht (der
    // Gegnerzug findet danach normal statt).
    if (character != nullptr && character->stunned) {
        result->valid = true;
        result->action_consumed = true;
        _begin_message_color(result, COLOR_PURPLE);  // Nr. 449: Z. 72 `{9C}`
        result->messages.append("DU BIST BETÄUBT."_s);
    } else {
        switch (action->action_type) {
            case CombatAction::Type::MOVE: {
                _apply_move_action(action, result);
                break;
            }
            case CombatAction::Type::WAIT: {
                _apply_wait_action(result);
                break;
            }
            case CombatAction::Type::PASS: {
                _apply_pass_action(result);
                break;
            }
            case CombatAction::Type::MELEE_ATTACK: {
                _apply_attack_action(action, result);
                break;
            }
            case CombatAction::Type::RANGED_ATTACK: {
                _apply_ranged_attack(action, result);
                break;
            }
            case CombatAction::Type::CAST_SPELL: {
                _apply_cast_spell_action(action, result);
                break;
            }
            default: {
                result->valid = false;
                result->blocked_reason = "unsupported_action"_s;
                break;
            }
        }
    }
    last_action_result = result;
    // Nr. 398: die Ausgaben des VORIGEN Gegnerzugs gehoeren nicht zu diesem
    // Zug. Nach einer Flucht laeuft keiner mehr, der sie ersetzt -- der alte
    // Klang schnitt sonst den Fluchtklang ab.
    _clear_enemy_turn_output();
    // Waechterbedingung (docs/combat_escape_analysis.md Abschnitt 7.1/3.2):
    // nach einer erfolgreichen Flucht darf kein Gegnerzug mehr stattfinden --
    // combat_finished ist zu diesem Zeitpunkt bereits durch _apply_escape()
    // gesetzt (originalgetreu, GOTO150 ueberspringt den Gegnerzug komplett).
    // WUNDERHEILUNG haelt den Zug an, bis die Menge feststeht (Z. 314-318).
    // Der Gegnerzug kommt erst mit complete_variable_heal().
    if (result->awaiting_variable_amount || result->awaiting_spell_direction) {
        result->phase_after = phase;
        return result;
    }
    if (result->action_consumed && !combat_finished) {
        action_consumed = true;
        _finish_player_half_turn();
        // Der Gegnerzug ist ab hier IMMER faellig -- `defer_enemy_turn`
        // entscheidet nur, ob ihn dieser Aufruf selbst einloest oder der
        // Aufrufer nach der Bahn.
        _enemy_turn_pending = true;
        if (!defer_enemy_turn) {
            run_enemy_turn();
        }
    }
    result->phase_after = phase;
    return result;
}

void CombatState::_advance_turn_head() {
    if (_turn_head_done || character == nullptr) {
        return;
    }
    _turn_head_done = true;
    CombatStatusEffectService::advance_buffs(character);
    CombatStatusEffectService::advance_stun(character);
}

void CombatState::_clear_enemy_turn_output() {
    last_enemy_turn_messages = TypedArray<String>();
    last_enemy_turn_message_color_spans = TypedArray<Dictionary>();
    last_enemy_turn_sound_events = TypedArray<String>();
    last_enemy_attack_animations = TypedArray<Dictionary>();
}

// Der zurueckgestellte Gegnerzug (Z. 155-217). Tut nichts, wenn keiner
// aussteht -- ein zweiter Aufruf ist damit harmlos, und ein Aufrufer, der
// `defer_enemy_turn` gar nicht benutzt, ruft ihn nie vergeblich.
//
// Liefert `true`, wenn der Gegnerzug hier tatsaechlich gelaufen ist.
bool CombatState::run_enemy_turn() {
    if (!_enemy_turn_pending) {
        return false;
    }
    _enemy_turn_pending = false;
    _run_enemy_half_turn();
    return true;
}

// Steht ein zurueckgestellter Gegnerzug aus? Der Aufrufer erkennt daran,
// ob er `run_enemy_turn()` noch schuldet.
//
bool CombatState::has_pending_enemy_turn() {
    return _enemy_turn_pending;
}

// Der zweite Halbzug von WUNDERHEILUNG: die dreistellige Menge ist da
// (`twna` Z. 318 `IFJ>ASTHENJ=AS`, Z. 319 `IFJ>HM-HPTHENJ=HM-HP`,
// Z. 320 `AS=AS-J-1:HP=HP+J`). Danach laeuft der Gegnerzug -- im Original
// der Ruecksprung von `GOSUB291` nach Z. 351.
//
// Liefert dasselbe Ergebnisobjekt wie apply_player_action(), damit der
// Aufrufer Meldungen, Klaenge und Kampfende auf demselben Weg auswertet.
//
// `defer_enemy_turn` wie bei apply_player_action() -- der zweite Halbzug
// von WUNDERHEILUNG traegt dieselbe Reihenfolge (Nr. 288).
Ref<CombatActionResult> CombatState::complete_variable_heal(Int amount, bool defer_enemy_turn) {
    Ref<CombatActionResult> result = make<CombatActionResult>();
    result->phase_before = phase;
    if (!_awaiting_variable_amount) {
        result->blocked_reason = "no_pending_variable_amount"_s;
        result->phase_after = phase;
        return result;
    }
    _awaiting_variable_amount = false;
    result->valid = true;
    result->action_consumed = true;
    // Z. 319: erst die Menge, dann der Klang.
    result->cast_sound_event_id = SpellCastingService::world_cast_sound_event(4);
    _apply_spell_heal_variable(amount);
    _finish_held_turn(result, defer_enemy_turn);
    return result;
}

void CombatState::_finish_held_turn(Ref<CombatActionResult> result, bool defer_enemy_turn) {
    last_action_result = result;
    _clear_enemy_turn_output();
    if (!combat_finished) {
        action_consumed = true;
        _finish_player_half_turn();
        _enemy_turn_pending = true;
        if (!defer_enemy_turn) {
            run_enemy_turn();
        }
    }
    result->phase_after = phase;
}

bool CombatState::is_awaiting_spell_direction() {
    return _awaiting_direction_spell != nullptr;
}

Ref<CombatActionResult> CombatState::complete_directed_spell(Vector2i direction, bool defer_enemy_turn) {
    Ref<CombatActionResult> result = make<CombatActionResult>();
    result->phase_before = phase;
    Ref<SpellData> spell = _awaiting_direction_spell;
    if (spell == nullptr) {
        result->blocked_reason = "no_pending_spell_direction"_s;
        result->phase_after = phase;
        return result;
    }
    _awaiting_direction_spell = nullptr;
    result->valid = true;
    result->action_consumed = true;
    result->source_position = player_actor->position;
    if (direction != Vector2i::ZERO) {
        _apply_spell_effect(spell, direction, result);
    }
    _finish_held_turn(result, defer_enemy_turn);
    return result;
}

// true, solange ein begonnener Zauber noch auf seine Mengenangabe wartet.
bool CombatState::is_awaiting_variable_amount() {
    return _awaiting_variable_amount;
}

void CombatState::_apply_move_action(Ref<CombatAction> action, Ref<CombatActionResult> result) {
    result->source_position = player_actor->position;
    String block_reason = CombatMovementRules::get_block_reason(Ref<CombatState>(this), player_actor, action->direction);
    // Randueberschreitung des Spielers ist originalgetreu keine Blockade,
    // sondern eine garantierte Flucht (docs/combat_escape_analysis.md
    // Abschnitt 2.1, Z. 87-100) -- muss vor der allgemeinen
    // blocked_reason-Behandlung geprueft werden.
    if (block_reason == "out_of_bounds"_s && CombatEscapeService::is_escape_move(Ref<CombatState>(this), player_actor, action->direction)) {
        _apply_escape(result);
        return;
    }
    if (block_reason != ""_s) {
        result->valid = true;
        result->action_consumed = true;
        result->blocked_reason = block_reason;
        result->target_position = CombatMovementRules::get_target_position(player_actor, action->direction);
        result->messages = array_of<String>({"BLOCKIERT!"_s});
        return;
    }
    player_actor->position = CombatMovementRules::get_target_position(player_actor, action->direction);
    result->valid = true;
    result->action_consumed = true;
    result->actor_moved = true;
    result->target_position = player_actor->position;
    // Z. 90: `GOSUB584` hinter dem ausgefuehrten Schritt. "BLOCKIERT!"
    // (Z. 91) erreicht die Zeile nie und ist deshalb stumm.
    result->sound_event_id = "world_combat_player_steps"_s;
}

// Wendet eine reguläre Spielerflucht an (Aufgabenstufe 2, siehe
// docs/combat_escape_analysis.md Abschnitt 4/11): entfernt alle noch
// lebenden Gegner ohne Toetungsmeldung/Beute/Kategoriepruefung (kein
// _kill_enemy()-Aufruf, siehe Analyse Abschnitt 4.1), zieht die
// Fluchtstrafe von der Erfahrung ab und beendet den Kampf als
// eigenstaendigen dritten Ausgang.
void CombatState::_apply_escape(Ref<CombatActionResult> result) {
    Ref<CombatEscapeResult> escape_result = CombatEscapeService::resolve_escape(Ref<CombatState>(this));
    if (character != nullptr) {
        ProgressionService::penalize_experience(character, escape_result->experience_penalty);
    }
    total_experience_penalty += escape_result->experience_penalty;
    enemy_actors.clear();
    escaped = true;
    combat_finished = true;
    phase = Phase::ESCAPED;
    // Z. 151 endet auf `GOTO3` -- dieselbe Aufraeumzeile wie beim Sieg.
    CombatStatusEffectService::clear_all_counters(character);
    result->valid = true;
    result->action_consumed = true;
    result->actor_moved = false;
    result->messages = escape_result->messages;
    // Z. 150: der Klang steht auf derselben Zeile, vor "-- DU FLIEHST --".
    result->sound_event_id = "world_combat_player_flees"_s;
}

void CombatState::_apply_wait_action(Ref<CombatActionResult> result) {
    result->valid = true;
    result->action_consumed = true;
    result->messages = array_of<String>({"WARTEN..."_s});
}

// Zug ohne eigene Wirkung und ohne eigene Meldung (Z. 82/84/85/86, siehe
// CombatAction.Type.PASS): Waffenwechsel, Inventur, Pause und die unbekannte
// Taste enden alle auf `GOTO153` und ziehen damit einen vollen Zug -- der
// Gegner ist danach dran. Die zugehoerige Bildschirmausgabe stammt vom
// Controller, hier entsteht bewusst keine.
void CombatState::_apply_pass_action(Ref<CombatActionResult> result) {
    result->valid = true;
    result->action_consumed = true;
}

// Unbewaffneter Nahkampfangriff (Aufgabenstufe 3, siehe
// docs/combat_turn_system_analysis.md Abschnitt 3). Reichweite 1 Feld,
// nur die vier Kardinalrichtungen (keine Diagonale, siehe Abschnitt 3.1/3.2).
// Verbraucht die Aktion immer, unabhaengig von Treffer/Fehlschlag (Analyse
// Abschnitt 1.3).
void CombatState::_apply_attack_action(Ref<CombatAction> action, Ref<CombatActionResult> result) {
    result->source_position = player_actor->position;
    Vector2i target_position = CombatMovementRules::get_target_position(player_actor, action->direction);
    result->target_position = target_position;
    result->valid = true;
    result->action_consumed = true;
    // Z. 110 `LD=0` steht vor JEDER Bahn, auch der des Nahkampfs (Nr. 426).
    CombatAmmunitionService::consume_shot(player_actor);
    // Auch der Nahkampf ist im Original ein Projektilflug -- nur mit Z=0,
    // also genau EINEM Schritt (Z. 110 "IFWA>10ANDWA<18THENZ=1", sonst bleibt
    // Z=0 und Z. 119 fuehrt nie zurueck zu Z. 116). Der Marker erscheint
    // deshalb ausschliesslich auf dem Zielfeld, ohne Zwischenfelder.
    result->projectile_color_index = _marker_color_index_for_weapon();
    if (map_data->is_inside(target_position)) {
        result->projectile_end_position = target_position;
    }
    if (!map_data->is_inside(target_position)) {
        result->messages = array_of<String>({"DANEBEN!"_s});
        result->sound_event_id = "world_combat_shot_blocked"_s;
        return;
    }
    Ref<CombatActorState> target_enemy = _find_enemy_at(target_position);
    if (target_enemy == nullptr) {
        result->messages = array_of<String>({"DANEBEN!"_s});
        result->sound_event_id = "world_combat_shot_blocked"_s;
        return;
    }
    result->target_actor_id = target_enemy->actor_instance_id;
    _resolve_player_attack(target_enemy, result);
}

const Dictionary& CombatState::MARKER_COLOR_BY_WEAPON_INDEX() {
    static const Dictionary value = dict({{11, 15}, {13, 13}});
    return value;
}

Int CombatState::_marker_color_index_for_weapon() {
    if (character == nullptr) {
        return MARKER_COLOR_DEFAULT;
    }
    Int weapon_index = character->equipped_weapon_id;
    if (weapon_index >= MARKER_COLOR_HIGH_INDEX_MIN_WEAPON) {
        return MARKER_COLOR_HIGH_INDEX;
    }
    return to_int(MARKER_COLOR_BY_WEAPON_INDEX().get(weapon_index, MARKER_COLOR_DEFAULT));
}

// Fernkampfangriff (Aufgabenstufe 3, siehe docs/combat_ranged_analysis.md).
// Die Waffe (nicht der Spieler) bestimmt automatisch, ob ein Angriff Nah-
// oder Fernkampf ist (Analyse Abschnitt 3) -- diese Methode wird nur
// erreicht, wenn CombatFieldController anhand der ausgeruesteten Waffe
// CombatAction.Type.RANGED_ATTACK gewaehlt hat. Verbraucht die Aktion immer
// (Analyse Abschnitt 3/4.1), auch bei Zwangsnachladen oder Fehlschuss.
void CombatState::_apply_ranged_attack(Ref<CombatAction> action, Ref<CombatActionResult> result) {
    result->source_position = player_actor->position;
    result->valid = true;
    result->action_consumed = true;
    Ref<WeaponData> weapon = character != nullptr ? EquipmentCatalog::get_weapon(character->equipped_weapon_id) : Ref<WeaponData>(nullptr);
    if (weapon == nullptr || !weapon->is_ranged) {
        // Defensiv: ueber die reguläre Eingabekette nicht erreichbar, da die
        // Waffe selbst den Aktionstyp bestimmt (Analyse Abschnitt 3).
        result->messages = array_of<String>({"KEIN FERNKAMPF!"_s});
        return;
    }
    if (!CombatAmmunitionService::can_fire(player_actor, weapon)) {
        // Originalgetreu automatisches Zwangsnachladen (Analyse Abschnitt
        // 4.1, Z. 101/152) -- kein Schuss in diesem Zug, keine Wahlmoeglichkeit.
        CombatAmmunitionService::force_reload(player_actor);
        result->messages = array_of<String>({"%s"_s % weapon->item_name, "LADEN..."_s});
        return;
    }
    Ref<LineOfSightResult> los =
        CombatLineOfSightService::check(Ref<CombatState>(this), player_actor, action->direction, weapon->pierces_terrain_obstacles);
    // Ladezustand wird bei JEDEM tatsaechlichen Schuss auf 0 gesetzt, VOR
    // Kenntnis des Trefferergebnisses (Analyse Abschnitt 4.1/7, Z. 110 vor
    // Z. 116-149) -- unabhaengig davon, ob die Sichtlinie ueberhaupt ein
    // Ziel findet.
    CombatAmmunitionService::consume_shot(player_actor);
    _fill_projectile_animation(los, result);
    if (weapon->returns_to_thrower) {
        _fill_return_flight(los, result);
    }
    if (!los->clear) {
        result->target_position = !los->checked_cells.is_empty() ? los->checked_cells[-1] : player_actor->position;
        result->messages = array_of<String>({"DANEBEN!"_s});
        result->sound_event_id = "world_combat_shot_blocked"_s;
        return;
    }
    Ref<CombatActorState> target_enemy = _find_enemy_at(los->target_position);
    if (target_enemy == nullptr) {
        result->messages = array_of<String>({"DANEBEN!"_s});
        result->sound_event_id = "world_combat_shot_blocked"_s;
        return;
    }
    result->target_position = los->target_position;
    result->target_actor_id = target_enemy->actor_instance_id;
    // Dieselbe Treffer-/Schadensformel wie Nahkampf (Analyse Abschnitt 6:
    // kein waffen- oder distanzabhaengiger Modifikator im Original).
    _resolve_player_attack(target_enemy, result);
    // Z. 148 `IFJ=99GOTO4`: nach dem letzten Gegner fliegt nichts mehr zurueck.
    if (enemy_actors.is_empty()) {
        result->projectile_return_path.clear();
    }
    // BLASROHR-Sonderregel (Analyse Abschnitt 6.1): zusaetzliche Vergiftung
    // bei einem nicht-toedlichen Treffer -- der reguläre Schaden oben wurde
    // bereits unveraendert angewendet, dies ist ein ZUSATZeffekt, kein Ersatz.
    // Nr. 451: Z. 126/131 (`VERFEHLT!`, `HAT PARIERT.`) springen vorher ab.
    if (weapon->poison_on_hit && result->sound_event_id == "world_combat_player_hits"_s && enemy_actors.has(target_enemy)) {
        _apply_poison_to_enemy(target_enemy, result);
    }
}

// Uebertraegt eine Spieler-Geschossbahn in die Animationsfelder des
// Ergebnisses (Z. 116-121, siehe docs/combat_message_flow_analysis.md
// Abschnitt 12). Wichtig fuer die Originaltreue: die Zelle AUSSERHALB des
// Kampffelds wird nie angezeigt (Z. 116 prueft den Rand VOR dem Zeichnen in
// Z. 117), das Hindernisfeld dagegen schon -- der Marker erscheint dort
// kurz und wird erst danach geloescht (Z. 117 zeichnet, Z. 120 raeumt auf).
void CombatState::_fill_projectile_animation(Ref<LineOfSightResult> los, Ref<CombatActionResult> result) {
    result->projectile_color_index = _marker_color_index_for_weapon();
    TypedArray<Vector2i> cells = los->checked_cells.duplicate();
    if (!cells.is_empty() && map_data != nullptr && !map_data->is_inside(cells[-1])) {
        cells.remove_at(cells.size() - 1);
    }
    if (cells.is_empty()) {
        return;
    }
    result->projectile_end_position = cells[-1];
    cells.remove_at(cells.size() - 1);
    result->projectile_path = cells;
}

// Z. 281-283 `IFWA<>16ORZZ>.GOTO153`, dann `H` Schritt fuer Schritt zurueck
// bis `H=P`. Flog die Axt aus dem Feld, beginnt sie auf dem letzten Feld
// innerhalb noch einmal, sonst auf dem Feld vor dem Ziel.
void CombatState::_fill_return_flight(Ref<LineOfSightResult> los, Ref<CombatActionResult> result) {
    for (Int index = los->checked_cells.size() - 2; index > -1; --index) {
        result->projectile_return_path.append(los->checked_cells[index]);
    }
    result->projectile_return_path.append(player_actor->position);
}

// Vergiftet einen Gegner durch BLASROHR (`amount=1`, Analyse Abschnitt 6.1,
// Z. 145-146: "G(I)=G(I)+1...") oder GIFT U. GALLE (`amount=2`, Aufgabenstufe
// 3, Analyse Abschnitt 6: Formel "1-(ZZ=2)"). Delegiert an
// CombatStatusEffectService (zentrale, einzige Gegnergiftlogik, siehe
// docs/combat_magic_analysis.md Abschnitt 8 Implementierungsplan Punkt 7) --
// kein paralleler Cap-Code mehr hier.
void CombatState::_apply_poison_to_enemy(Ref<CombatActorState> enemy, Ref<CombatActionResult> result, Int amount) {
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    CombatStatusEffectService::apply_enemy_poison(enemy, amount);
    // Z. 146 `SYS5681:PRINT"{99}"M$(M(I))" IST{13}"` -- hellgruen, ein
    // EIGENER Block. Beim BLASROHR haengt er an den hellroten Angriffsblock
    // an, deshalb eine zweite Spanne und keine Blockfarbe (Nr. 286).
    _begin_message_color(result, COLOR_LIGHT_GREEN);
    result->messages.append("%s IST"_s % enemy_name);
    result->messages.append("MIT FAKTOR %d"_s % enemy->poison_factor);
    result->messages.append("VERGIFTET."_s);
}

void CombatState::_begin_message_color(Ref<CombatActionResult> result, Int color_index) {
    if (result == nullptr) {
        return;
    }
    result->messages_color_spans.append(dict({{"from"_s, result->messages.size()}, {"color_index"_s, color_index}}));
}

void CombatState::_begin_enemy_turn_message_color(Int color_index) {
    last_enemy_turn_message_color_spans.append(dict({{"from"_s, last_enemy_turn_messages.size()}, {"color_index"_s, color_index}}));
}

Ref<CombatActorState> CombatState::_find_enemy_at(Vector2i position) {
    for (Ref<CombatActorState> enemy : enemy_actors) {
        if (enemy->position == position) {
            return enemy;
        }
    }
    return nullptr;
}

Ref<CombatActorState> CombatState::_find_enemy_by_id(String actor_id) {
    for (Ref<CombatActorState> enemy : enemy_actors) {
        if (enemy->actor_instance_id == actor_id) {
            return enemy;
        }
    }
    return nullptr;
}

// Zauberwirkung (Aufgabenstufe 3, siehe docs/combat_magic_analysis.md).
// Reihenfolge exakt nach Analyse Abschnitt 3.1/4: (1) bekannt? (2) im Kampf
// castbar? (3) genug Astral (nur Pruefung, kein Abzug)? (4) zauberspezifische
// Vorbedingung (Exklusivitaet/HP-Mindestwert)? (5) Astral tatsaechlich
// abziehen (6) Gelingenswurf (Charisma) -- Astral bleibt bei Fehlschlag
// verbraucht (7) Wirkung. Verbraucht die Aktion in JEDEM Fall.
void CombatState::_apply_cast_spell_action(Ref<CombatAction> action, Ref<CombatActionResult> result) {
    result->source_position = player_actor->position;
    result->valid = true;
    result->action_consumed = true;
    // Analyse Abschnitt 2, Z. 293-294: jede Eingabe ausserhalb A-P (hier:
    // keine gueltige spell_id gewaehlt) fuehrt zu "KEINER", nicht zu einem
    // Katalogfehler -- keine SpellCatalog-Abfrage fuer diesen Sentinelwert.
    if (action->spell_id <= 0) {
        result->messages = array_of<String>({"KEINER"_s});
        return;
    }
    Ref<SpellCastRequest> request = SpellCastRequest::from_combat_action(Ref<CombatState>(this), action);
    Ref<SpellCastResult> cast_result = SpellCastingService::begin_cast(request, character, _rng);
    result->messages = cast_result->messages;
    result->cast_sound_event_id = cast_result->sound_event_id;
    if (!cast_result->success) {
        result->blocked_reason = cast_result->blocked_reason;
        return;
    }
    Ref<SpellData> spell = SpellCatalog::get_spell(action->spell_id);
    if (spell == nullptr) {
        result->messages = array_of<String>({"WOZU JETZT?"_s});
        return;
    }
    // Z. 314-318: die Menge wird erst NACH dem Gelingenswurf erfragt. Ohne
    // sie darf der Zug hier nicht enden -- sonst heilt der Zauber null Punkte
    // und der Gegner ist schon dran.
    if (SpellTargetType::requires_direction(spell->target_type) && action->direction == Vector2i::ZERO) {
        _awaiting_direction_spell = spell;
        result->awaiting_spell_direction = true;
        return;
    }
    if (spell->effect_type == "heal_variable"_s && action->spell_variable_amount < 0) {
        result->cast_sound_event_id = ""_s;
        _awaiting_variable_amount = true;
        result->awaiting_variable_amount = true;
        return;
    }
    _apply_spell_effect(spell, action->direction, result, action->spell_variable_amount);
}

// Wendet die Zauberwirkung nach erfolgreichem Gelingenswurf an (Analyse
// Abschnitt 5/6/7/8/12). Zielwahl fuer Selbstzauber/AoE-Filterzauber
// benoetigt keine Sichtlinienpruefung (CombatSpellTargetingService uebernimmt
// das je Zieltyp bereits korrekt).
void CombatState::_apply_spell_effect(Ref<SpellData> spell, Vector2i direction, Ref<CombatActionResult> result, Int variable_amount) {
    const String subject = spell->effect_type;
    if (subject == "cure_poison"_s) {
        _apply_spell_cure_poison();
        return;
    } else if (subject == "heal_variable"_s) {
        _apply_spell_heal_variable(variable_amount);
        return;
    } else if (
        subject == "buff_armor_double"_s || subject == "buff_block_enemy_magic"_s || subject == "buff_skip_enemy_turn_odd"_s
        || subject == "buff_skip_enemy_turn_full"_s) {
        CombatStatusEffectService::apply_buff(character, spell->status_type, spell->id);
        return;
    }
    if (SpellTargetType::requires_direction(spell->target_type)) {
        // Z. 114 `IFZZTHENZ=1:LD=2` -- ein Richtungszauber laedt die Waffe.
        CombatAmmunitionService::force_loaded(player_actor);
    }
    Ref<SpellTargetResult> target_result = CombatSpellTargetingService::resolve(Ref<CombatState>(this), spell, player_actor, direction);
    result->target_actor_ids = target_result->selected_actor_ids;
    result->target_position = target_result->selected_position;
    if (target_result->selected_actor_ids.size() == 1) {
        result->target_actor_id = target_result->selected_actor_ids[0];
    }
    // Die Geschossbahn des Zaubers (Abweichung Nr. 260). Zeichen und Farbe
    // stehen im Katalog, weil `twna` Z. 114/115 sie je `ZZ` setzen:
    // Kachel 22 in 14/13/10 fuer DONNERKEIL, GIFT U. GALLE, FEUERBALL und
    // FLAMMENSPUR, Kachel 23 in Weiss fuer den TODESBLITZ. TOTENBANN und
    // MAG. BOMBE fliegen nicht -- sie setzen ihre Zeichen in
    // `_mark_area_strike()`.
    if (spell->projectile_graphic_id >= 0 && !AREA_EFFECT_TYPES().has(spell->effect_type)) {
        result->projectile_tile_id = spell->projectile_graphic_id;
        result->projectile_color_index = spell->projectile_color_index;
        result->projectile_path = target_result->path;
        if (spell->target_type == SpellTargetType::Type::DIRECTION_ALL_IN_LINE) {
            for (String actor_id : target_result->selected_actor_ids) {
                result->projectile_hit_cells.append(_find_enemy_by_id(actor_id)->position);
            }
        } else if (target_result->selected_position != Vector2i(-1, -1)) {
            result->projectile_end_position = target_result->selected_position;
        }
    }
    if (!target_result->valid) {
        result->messages.append("DANEBEN!"_s);
        result->sound_event_id = "world_combat_shot_blocked"_s;
        return;
    }
    const String subject2 = spell->effect_type;
    if (subject2 == "damage"_s) {
        for (String actor_id : target_result->selected_actor_ids) {
            Ref<CombatActorState> enemy = _find_enemy_by_id(actor_id);
            if (enemy != nullptr) {
                _resolve_spell_damage(enemy, result, spell);
            }
        }
        if (spell->target_type == SpellTargetType::Type::DIRECTION_ALL_IN_LINE) {
            // Z. 116 -> Z. 121: hinter jedem Treffer geht es bis zum Rand.
            _begin_message_color(result, COLOR_LIGHT_RED);
            result->messages.append("DANEBEN!"_s);
            result->sound_event_ids.append("world_combat_shot_blocked"_s);
        }
    } else if (subject2 == "poison_status"_s) {
        Ref<CombatActorState> enemy = _find_enemy_by_id(target_result->selected_actor_ids[0]);
        // Z. 134 `IFZZ>1THENK=.` und Z. 136 `IFK<1THENK=1`: das Gift
        // verletzt auch -- einen Punkt, mit Trefferansage (Nr. 434).
        if (enemy != nullptr && _resolve_spell_damage(enemy, result, spell)) {
            _apply_poison_to_enemy(enemy, result, spell->status_strength);
        }
    } else if (subject2 == "instant_kill_filtered"_s) {
        _apply_spell_instant_kill_filtered(target_result->selected_actor_ids, spell, result);
    } else if (subject2 == "vitality_reduce_filtered"_s) {
        _apply_spell_vitality_reduce_filtered(target_result->selected_actor_ids);
    } else if (subject2 == "damage_all_enemies_and_self"_s) {
        _apply_spell_damage_all_enemies_and_self(target_result->selected_actor_ids, spell, result);
    }
}

const TypedArray<String>& CombatState::AREA_EFFECT_TYPES() {
    static const TypedArray<String> value = array_of<String>({"instant_kill_filtered"_s, "damage_all_enemies_and_self"_s});
    return value;
}

// `twna` Z. 333 und 382 setzen den gelben Doppelkreis auf das Feld jedes
// getroffenen Gegners, Z. 386 zuletzt auf das des Spielers -- ohne Flug
// dazwischen (Nr. 260). Ein Endpunkt wird bewusst NICHT gesetzt. Aufgerufen
// VOR dem Tod des Gegners: auch wer faellt, traegt das Zeichen (Nr. 528).
void CombatState::_mark_area_strike(Vector2i cell, Ref<SpellData> spell, Ref<CombatActionResult> result) {
    result->area_strikes = true;
    result->projectile_tile_id = spell->projectile_graphic_id;
    result->projectile_color_index = spell->projectile_color_index;
    result->projectile_path.append(cell);
}

// Zauberschaden (Analyse Abschnitt 6): identische Formel zu Nah-/Fernkampf,
// aber Trefferwurf fest auf 3 (kein kritischer Treffer moeglich, Ruestung
// wirkt deshalb immer), Parade wird immer uebersprungen, Schaden ist fix
// (kein Zufallswuerfel). `true`: getroffen, und der Gegner steht noch.
bool CombatState::_resolve_spell_damage(Ref<CombatActorState> enemy, Ref<CombatActionResult> result, Ref<SpellData> spell) {
    if (character == nullptr) {
        return false;
    }
    // Derselbe Meldungspfad wie ein Waffentreffer (siehe Kopfkommentar),
    // also auch dessen Farbbyte aus Z. 124 (Nr. 286).
    _begin_message_color(result, COLOR_LIGHT_RED);
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    // Analyse Abschnitt 6, Z. 124: "J=FNR(20):IFZZTHENJ=3" -- Zauber
    // erzwingen J=3, durchlaufen aber weiterhin die Trefferwurf-Pruefung.
    Int forced_roll = 3;
    if (forced_roll > equipment->effective_attack) {
        result->messages.append(enemy_name);
        result->messages.append("VERFEHLT!"_s);
        result->sound_event_ids.append("world_combat_player_miss"_s);
        return false;
    }
    Int armor = to_int(enemy->metadata.get("armor"_s, 0));
    Int damage = maxi(spell->damage_min - armor, 1);
    last_raw_damage = spell->damage_min;
    last_damage_reduction = armor;
    last_final_damage = damage;
    last_attack_was_critical = false;
    // Zauberschaden durchlaeuft im Original denselben Meldungspfad wie ein
    // normaler Waffentreffer (Z. 124-138, ZZ>0 erzwingt nur J=3 und
    // ueberspringt die Parade) -- also ebenfalls "<NAME> IST" als Namenszeile,
    // siehe docs/combat_message_flow_analysis.md Abschnitt 1.
    result->messages.append("%s IST"_s % enemy_name);
    result->sound_event_ids.append("world_combat_player_hits"_s);  // Z. 133 `GOSUB592`
    if (_hit_enemy(enemy, damage)) {
        Ref<CombatActionResult> sub_result = make<CombatActionResult>();
        _kill_enemy(enemy, sub_result, enemy_name);
        result->messages.append_array(sub_result->messages);
        return false;
    }
    result->messages.append(_injury_text(enemy));
    return true;
}

// GIFT NEUTRAL. (Analyse Abschnitt 3.2/8, Z. 307-311): entfernt Gift
// Punkt fuer Punkt, netto 2 Astral je Punkt (Abzug 3, Ruckerstattung 1),
// bis Gift 0 erreicht ist oder Astral < 2 faellt.
void CombatState::_apply_spell_cure_poison() {
    while (character->poison_level > 0 && character->astral_energy >= 2) {
        character->astral_energy -= 3;
        CombatStatusEffectService::reduce_player_poison(character, 1);
        AstralService::refund(character, 1);
    }
}

// WUNDERHEILUNG (DDD-Quellcode.bas Z. 312-320): nach Basisabzug von 10 AS
// und gelungenem Charismawurf wird die dreistellige Eingabe 000..999 auf
// Rest-AS und fehlende Vitalitaet gedeckelt. Netto kostet jeder geheilte
// Punkt genau 1 AS; keine Auto-Maximalheilung mehr.
void CombatState::_apply_spell_heal_variable(Int variable_amount) {
    WunderheilungEffectService::apply_variable_healing(character, maxi(variable_amount, 0));
}

// TOTENBANN (Analyse Abschnitt 6.1/8/12): sofortige Toetung aller Gegner
// mit passendem Original-Tabellenindex (bereits durch
// CombatSpellTargetingService gefiltert), inklusive der TROLL-Sonderregel.
void CombatState::_apply_spell_instant_kill_filtered(TypedArray<String> target_ids, Ref<SpellData> spell, Ref<CombatActionResult> result) {
    for (String actor_id : target_ids) {
        Ref<CombatActorState> enemy = _find_enemy_by_id(actor_id);
        if (enemy == nullptr) {
            continue;
        }
        if (enemy->original_enemy_id == TOTENBANN_BONUS_TYPE_INDEX
            && _rng->randi_range(1, TOTENBANN_BONUS_CHANCE_DENOMINATOR) != TOTENBANN_BONUS_CHANCE_DENOMINATOR) {
            continue;
        }
        String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
        // Z. 334-335 prueft die Tierkategorie NICHT -- TOTENBANN zahlt auch
        // fuer ein Tier die vollen Punkte (siehe _kill_enemy_short_reward()).
        // Z. 333/334: der Troll wird zu Stein und bleibt als Fels (Kachel 24)
        // auf seinem Feld liegen (Nr. 436).
        if (enemy->original_enemy_id == TOTENBANN_BONUS_TYPE_INDEX) {
            enemy_name = "STEINTROLL"_s;
            if (map_data->is_inside(enemy->position)) {
                map_data->tiles[enemy->position.y].set(enemy->position.x, STONE_TROLL_TILE);
            }
        }
        _mark_area_strike(enemy->position, spell, result);
        _kill_enemy_short_reward(enemy, result, enemy_name, false);
        // Z. 333: jeder vernichtete Gegner klingt einzeln, mit gewuerfelter
        // Tonhoehe (`POKES+1,FNR(6)`).
        result->sound_event_ids.append("world_combat_enemy_destroyed_by_spell"_s);
    }
}

// FURCHTFLUCH (Analyse Abschnitt 6.1/8/12, Z. 364 "THENL(I)=1"): reduziert
// alle passenden Gegner (bereits gefiltert) auf 1 Vitalitaet, toetet sie
// aber nicht (kein GOSUB535-Aufruf im Original an dieser Stelle).
void CombatState::_apply_spell_vitality_reduce_filtered(TypedArray<String> target_ids) {
    for (String actor_id : target_ids) {
        Ref<CombatActorState> enemy = _find_enemy_by_id(actor_id);
        if (enemy != nullptr) {
            enemy->current_vitality = 1;
        }
    }
}

// MAG. BOMBE (Analyse Abschnitt 6.1/12, Z. 378-386): 20 Schaden an allen
// Gegnern (kein Trefferwurf, keine Ruestung) UND 20 Selbstschaden --
// originalgetreu OHNE Todespruefung an dieser Stelle (die
// HP>=21-Vorbedingung, siehe SpellCastingService._combat_precondition_block(), verhindert
// bereits, dass der Zaubernde dadurch auf 0 faellt).
void CombatState::_apply_spell_damage_all_enemies_and_self(
    TypedArray<String> target_ids, Ref<SpellData> spell, Ref<CombatActionResult> result) {
    for (String actor_id : target_ids) {
        Ref<CombatActorState> enemy = _find_enemy_by_id(actor_id);
        if (enemy == nullptr) {
            continue;
        }
        enemy->current_vitality = maxi(enemy->current_vitality - spell->damage_min, 0);
        _mark_area_strike(enemy->position, spell, result);
        // Z. 382: der Einschlag klingt bei JEDEM getroffenen Gegner, ob er
        // daran stirbt oder nicht.
        result->sound_event_ids.append("world_combat_enemy_hit_by_spell"_s);
        if (enemy->current_vitality <= 0) {
            String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
            // Z. 619-621: `SYS5681` vor UND hinter der Tierpruefung (Nr. 436).
            _kill_enemy_short_reward(enemy, result, enemy_name, true, true);
        }
    }
    character->vitality = maxi(character->vitality - spell->damage_min, 0);
    // Z. 386: zuletzt trifft die eigene Bombe den Zaubernden selbst -- ein
    // anderer Klang als der der Gegner (POKES+5,11 statt 9).
    _mark_area_strike(player_actor->position, spell, result);
    result->sound_event_ids.append("world_combat_player_hit_by_own_spell"_s);
}

// Trefferformel/Schadensformel exakt nach docs/combat_turn_system_analysis.md
// Abschnitt 3.1/3.3 und docs/equipment_system_analysis.md Abschnitt 5/6
// (Aufgabenstufe 3: Ausruestung im Nahkampf). J=FNR(20)<=effective_attack
// (== CharacterData.attack, kein Waffenmodifikator belegt); kritischer
// Treffer bei J<=2 umgeht die Parade, bei J=1 zusaetzlich die Ruestung
// (Z. 135, siehe Kommentar an der Ruestungszeile unten).
void CombatState::_resolve_player_attack(Ref<CombatActorState> enemy, Ref<CombatActionResult> result) {
    // Z. 124 `SYS5681:PRINT"{96}"M$(M(I))" ";` -- hellrot ab dem Gegnernamen,
    // und es gilt bis zum Blockende: Z. 126 VERFEHLT!, Z. 127-129 IST/DURCH
    // EINEN/GUTEN TREFFER, Z. 131 HAT PARIERT., Z. 138-142 die
    // Verletzungstexte und Z. 535 GETOETET!/PUNKTE. tragen KEIN eigenes
    // Farbbyte. Live gemessen am 2026-09-08 (Nr. 286).
    _begin_message_color(result, COLOR_LIGHT_RED);
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    if (character == nullptr || _rng == nullptr) {
        result->messages = array_of<String>({"DANEBEN!"_s});
        result->sound_event_id = "world_combat_shot_blocked"_s;
        return;
    }
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    Int roll = _rng->randi_range(1, 20);
    if (roll > equipment->effective_attack) {
        result->messages = array_of<String>({"%s"_s % enemy_name, "VERFEHLT!"_s});
        result->sound_event_id = "world_combat_player_miss"_s;
        return;
    }
    bool is_critical = roll <= 2;
    if (!is_critical) {
        Int parry_roll = _rng->randi_range(1, 20);
        if (parry_roll <= enemy->metadata.get("parry_stat"_s, 0)) {
            result->messages = array_of<String>({"%s"_s % enemy_name, "HAT PARIERT."_s});
            result->sound_event_id = "world_combat_enemy_parries"_s;
            return;
        }
    }
    // Namenszeile und Kritischtreffer-Zeilen (siehe
    // docs/combat_message_flow_analysis.md Abschnitt 1, Z. 124/127-129/132):
    // "IST" haengt im Original ohne Zeilenwechsel an der Namenszeile, die
    // beiden Zusatzzeilen erscheinen NUR bei J<3.
    result->sound_event_id = "world_combat_player_hits"_s;
    result->messages = array_of<String>({"%s IST"_s % enemy_name});
    if (is_critical) {
        result->messages.append("DURCH EINEN"_s);
        result->messages.append(roll == 1 ? "GLÜCKSTREFFER"_s : "GUTEN TREFFER"_s);
    }
    // Z. 135 `L=PEEK(50748+M(I)):IFJ=1THENL=.` -- die Ruestung faellt NUR
    // beim GLUECKSTREFFER (J=1) weg, nicht beim GUTEN TREFFER (J=2). Die
    // Parade dagegen umgehen beide (Z. 128/129 springen an Z. 130 vorbei).
    // Hier stand bis zum 2026-08-20 `0 if is_critical`, also roll <= 2 --
    // ein Wurf 2 ignorierte die Gegnerruestung. Die Dungeonfassung
    // (`DungeonCombatState`, Z. 1604 `IFJ=1THENL=.`) hatte es die ganze Zeit
    // richtig; die beiden Umsetzungen derselben Originalregel waren
    // auseinandergelaufen.
    Int armor = roll == 1 ? 0 : to_int(enemy->metadata.get("armor"_s, 0));
    Int raw_damage = _roll_weapon_damage(double(equipment->weapon_max_damage), character->strength);
    Int damage = maxi(raw_damage - armor, 1);
    last_raw_damage = raw_damage;
    last_damage_reduction = armor;
    last_final_damage = damage;
    last_attack_was_critical = is_critical;
    if (_hit_enemy(enemy, damage)) {
        _kill_enemy(enemy, result, enemy_name);
    } else {
        result->messages.append(_injury_text(enemy));
    }
}

const TypedArray<String>& CombatState::ANIMAL_NO_POINTS_LINES() {
    static const TypedArray<String> value = array_of<String>({"KEINE PUNKTE, DA"_s, "ES EIN TIER WAR."_s});
    return value;
}

// Erfahrungsgutschrift (Aufgabenstufe 2, siehe
// docs/progression_system_analysis.md Abschnitt 1.1): sofort bei Toetung,
// originalgetreu ("EF=EF+L" direkt am Toetungscodeort, nicht erst beim
// Sieg gesammelt). Jeder Gegner liefert nur einmal Erfahrung
// (experience_awarded-Schutz, Analyse Abschnitt 5).
// `experience_divisor` (Aufgabenstufe 3, Analyse Abschnitt 8, Z. 537
// "L=INT((...+.5)/Z2)"): `1` fuer normale Toetungen (Standard), `2` fuer
// Gifttod (halbe Erfahrung) -- Rundungsformel exakt nach Original.
// `enemy_name` wird ausschliesslich noch fuer die Erfahrungsbuchung/Diagnose
// durchgereicht -- die Namenszeile selbst erzeugt der AUFRUFER, weil sie im
// Original je nach Todesart unterschiedlich lautet (siehe
// docs/combat_message_flow_analysis.md Abschnitt 2/5): "<NAME> IST" beim
// Waffentreffer (Z. 124/132), aber "<NAME>"/"WURDE DURCH GIFT" beim Gifttod
// (Z. 161). GOSUB535 selbst beginnt erst bei "GETÖTET!".
void CombatState::_kill_enemy(Ref<CombatActorState> enemy, Ref<CombatActionResult> result, String enemy_name, Int experience_divisor) {
    Int base_experience = to_int(enemy->metadata.get("experience_reward"_s, 0));
    Int experience = Int((double(base_experience) + 0.5) / double(maxi(experience_divisor, 1)));
    // Leerzeilen nach "GETÖTET!" und am Ende (Nutzerhinweis, Live-VICE-
    // Pixelvergleich 2026-08-05, Raeuber-Begegnung): das Original zeigt
    // "<NAME> IST"/"GETÖTET!"/(Leerzeile)/"DU ERHÄLST"/"<n> PUNKTE."/
    // (Leerzeile), bevor der naechste Eingabe-Cursor erscheint.
    result->messages.append_array(array({"GETÖTET!"_s, ""_s, "DU ERHÄLST"_s}));
    // Tierkategorie (category=0): seit der G64-Uebernahme (Nutzerentscheidung
    // 2026-08-20) gibt es dafuer KEINE Punkte statt eines Abzugs -- siehe
    // ANIMAL_NO_POINTS_LINES. Die "<n> PUNKTE."-Zeile entfaellt dabei ganz:
    // G64 Z. 607 schreibt mit `{91}` (CRSR UP) genau ueber sie.
    bool is_animal = to_int(enemy->metadata.get("category"_s, 1)) == 0;
    if (is_animal) {
        result->messages.append_array(ANIMAL_NO_POINTS_LINES());
    } else {
        result->messages.append(experience_points_line(experience));
    }
    result->messages.append(""_s);
    _award_experience(enemy, is_animal ? 0 : experience);
    enemy_actors.erase(enemy);
}

// Kurzform-Toetung fuer TOTENBANN und MAG. BOMBE (siehe
// docs/combat_message_flow_analysis.md Abschnitt 8, Z. 334-335/383-384):
// beide Zauber rufen GOSUB535 NICHT auf und zeigen deshalb weder "GETÖTET!"
// noch "DU ERHÄLST", sondern nur "<NAME>" / "<n> PUNKTE.". Erfahrung und
// Entfernung vom Feld laufen identisch zu _kill_enemy().
//
// `applies_animal_rule` trennt die beiden Zauber, die das Original an
// dieser Stelle UNTERSCHIEDLICH behandelt -- in beiden Auflagen:
//
//   TOTENBANN  Z. 334-335: `L=PEEK(50634+J)` … `EF=EF+L` -- **keine**
//              Tierpruefung, ein getoetetes Tier bringt hier die vollen
//              Punkte (GD-Linie und G64 wortgleich).
//   MAG.BOMBE  GD Z. 383-384: `EF=EF-L-L` + "ABZUG!".
//              G64 Z. 619-621: `IFPEEK(50900+M(I))=.THENL=.` -- der Wert
//              wird VOR der Ausgabe auf 0 gesetzt, auf dem Schirm steht
//              also "0 PUNKTE." und kein Sondertext.
//
// Bis 2026-08-20 haengte der Port "ABZUG!" an beide Zauber; fuer TOTENBANN
// war das nie belegt.
void CombatState::_kill_enemy_short_reward(
    Ref<CombatActorState> enemy, Ref<CombatActionResult> result, String enemy_name, bool applies_animal_rule,
    bool blank_line_before_points) {
    Int experience = to_int(enemy->metadata.get("experience_reward"_s, 0));
    bool is_animal = applies_animal_rule && to_int(enemy->metadata.get("category"_s, 1)) == 0;
    Int awarded = is_animal ? 0 : experience;
    // Z. 334 `SYS5681:PRINT"{9E}"M$(J);` -- der Flaechenzauberblock ist GELB,
    // nicht hellrot wie der Waffentreffer. Z. 335 (`" PUNKTE."`) traegt kein
    // eigenes Byte und erbt (Nr. 286).
    _begin_message_color(result, COLOR_YELLOW);
    result->messages.append(enemy_name);
    if (blank_line_before_points) {
        result->messages.append(""_s);
    }
    // Z. 335 und Z. 621 kennen keine Einzahl: `1 PUNKTE.` (Nr. 436).
    result->messages.append("%d PUNKTE."_s % awarded);
    _award_experience(enemy, awarded);
    enemy_actors.erase(enemy);
}

// Vergibt ausschliesslich Erfahrungspunkte -- kein Stufenaufstieg (siehe
// docs/progression_system_analysis.md Abschnitt 3): ein moeglicher Aufstieg
// bleibt fuer den kuenftigen Koenig-NPC reserviert, es gibt daher keine
// Stufenaufstiegsmeldung an dieser Stelle.
//
// Der Betrag kommt vom Aufrufer: die Tierregel (0 statt Abzug, siehe
// ANIMAL_NO_POINTS_LINES) gilt nicht in jedem Toetungspfad -- TOTENBANN
// kennt sie im Original ueberhaupt nicht.
void CombatState::_award_experience(Ref<CombatActorState> enemy, Int experience) {
    if (enemy->experience_awarded || character == nullptr) {
        return;
    }
    enemy->experience_awarded = true;
    ProgressionService::grant_experience(character, experience);
    defeated_enemy_ids.append(enemy->actor_instance_id);
    total_experience_awarded += experience;
}

// Z. 137 `L(I)=L(I)-K:...:IFL(I)<.THENL(I)=.:...:GOTO147` -- erst UNTER null
// stirbt der Gegner. Genau null ueberlebt er als `AUF DER FLUCHT.`
// (Nr. 432). Gift (Z. 160) und MAG. BOMBE (Z. 382) toeten schon bei null.
bool CombatState::_hit_enemy(Ref<CombatActorState> enemy, Int damage) {
    Int remaining = enemy->current_vitality - damage;
    enemy->current_vitality = maxi(remaining, 0);
    return remaining < 0;
}

String CombatState::_injury_text(Ref<CombatActorState> enemy) {
    if (enemy->vitality_max <= 0) {
        return "GETROFFEN!"_s;
    }
    double ratio = double(enemy->current_vitality) / double(enemy->vitality_max);
    if (ratio > 0.8) {
        return "KAUM ANGEKRATZT."_s;
    }
    if (ratio > 0.6) {
        return "LEICHT VERLETZT."_s;
    }
    if (ratio > 0.4) {
        return "VERWUNDET."_s;
    }
    if (ratio > 0.2) {
        return "SCHWER VERLETZT."_s;
    }
    return "AUF DER FLUCHT."_s;
}

// Original-Schadensformel (Analyse Abschnitt 3.3): K=INT(K/3+.8) als
// Untergrenze, danach Zufallswert zwischen Untergrenze und Basiswert,
// plus Staerkebonus ab SR>11.
Int CombatState::_roll_weapon_damage(double base_damage, Int strength) {
    Int lower = Int(base_damage / 3.0 + 0.8);
    double span = base_damage - lower;
    Int damage = lower + clampi(Int(span * _rng->randf()) + 1, 1, maxi(ceili(span), 1));
    if (strength > 11) {
        damage += Int(double(strength - 10) / 2.0);
    }
    return damage;
}

// Der erste Halbzug: alles, was noch zum SPIELERZUG gehoert. Danach kann
// der Aufrufer die Bahn spielen (Nr. 288), bevor `_run_enemy_half_turn()`
// die Gegner ziehen laesst.
void CombatState::_finish_player_half_turn() {
    // Originalgetreu bedingungslos bei jedem Zugende, unabhaengig vom
    // Aktionstyp (docs/combat_ranged_analysis.md Abschnitt 4.1, Z. 153
    // "LD=LD+1") -- auch nach Bewegung/Warten/Nahkampf, nicht nur nach Fernkampf.
    CombatAmmunitionService::advance_turn(player_actor);
    // Zaubereffekt-/Betaeubungsabbau erfolgt NICHT hier, sondern am Anfang
    // des naechsten apply_player_action()-Aufrufs (siehe dortige
    // Dokumentation) -- Z. 71 "GOSUB275" liegt im Original am Beginn des
    // naechsten Zyklus, nicht am Ende des aktuellen.
    phase = Phase::ENEMY_TURN;
}

// Der zweite Halbzug (Z. 155-217): verarbeitet den Gegnerzug
// (Aufgabenstufe 2, siehe docs/combat_turn_system_analysis.md Abschnitt 4)
// und wertet danach Sieg-/Niederlagebedingung aus (Abschnitt 6).
// Reihenfolge: feste Slot-Reihenfolge (Array-Index), jeder unterstuetzte
// lebende Gegner handelt genau einmal.
void CombatState::_run_enemy_half_turn() {
    if (_enemy_turn_is_skipped()) {
        // Z. 153/154 springen zurueck auf Z. 71: der Gegnerzug faellt komplett
        // aus, inklusive der Astralregeneration aus Z. 155.
        _clear_enemy_turn_output();
    } else {
        // Z. 155 "IFFNR(7)=7ANDAS<AMTHENGOSUB269" -- die Astralregeneration des
        // Kampfes hat einen eigenen Nenner (1/7 statt der 1/3 aus Z. 268) und
        // steht HINTER den beiden Abspruengen, siehe
        // docs/combat_turn_head_analysis.md Abschnitt 2.
        AstralService::regenerate_in_combat(character, _rng);
        // Z. 156 `FORI=0TOMZ:IFM(I)<99GOTO158` -- der Sieg wird NUR hier
        // geprueft, hinter dem Spielerzug. Stirbt oder flieht der letzte
        // Gegner in seinem eigenen Zug (Z. 217 `NEXT:GOTO71`), bekommt der
        // Spieler noch einen Zug vor leerem Feld (Nr. 438).
        _clear_enemy_turn_output();
        _evaluate_combat_end();
        if (!combat_finished) {
            _process_enemy_turn();
        }
    }
    round_number += 1;
    if (!combat_finished) {
        phase = Phase::PLAYER_TURN;
    }
}

// Die beiden Zauber, die den GESAMTEN Gegnerzug ausfallen lassen (Z. 153/154):
//
//   153 LD=LD+1:POKE198,0:IFPEEK(49283)GOTO71
//   154 J=PEEK(49282):IFJTHENIFJ/2>INT(J/2)GOTO71
//
// ZEIT GEFRIER. ($C105) sperrt ihn vollstaendig, GEWANDTHEIT ($C102) bei
// UNGERADEM Restzaehler, also in jedem zweiten Zug. Beide Zaehler stehen zu
// diesem Zeitpunkt bereits auf dem Wert, den Z. 71 am Anfang dieses Zuges
// abgebaut hat (im Port: apply_player_action()) -- dieselbe Reihenfolge wie
// im Original, deshalb ist hier kein Zwischenspeichern noetig.
//
// Der Nachladezaehler wird davon NICHT beruehrt: Z. 153 zaehlt `LD` hoch,
// bevor der erste der beiden Absprunge greift.
bool CombatState::_enemy_turn_is_skipped() {
    if (character == nullptr) {
        return false;
    }
    if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_FREEZE_TIME)) {
        return true;
    }
    Int agility_turns = to_int(character->active_effect_turns.get(CombatStatusEffectService::EFFECT_AGILITY, 0));
    return agility_turns > 0 && agility_turns % 2 == 1;
}

// Iteriert ueber eine KOPIE der Gegnerliste: ein Gegner kann waehrend des
// eigenen Zugs aus `enemy_actors` verschwinden -- durch Gifttod
// (_tick_enemy_poison_and_check_death()) oder Flucht vom Kampffeld
// (CombatMovementRules.resolve_enemy_step()). Eine Indexschleife ueber die Originalliste
// liefe dann ueber das Arrayende hinaus bzw. wuerde den nachrueckenden
// Gegner ueberspringen. `active_enemy_index` bleibt der Slotindex der
// Ausgangsliste (reines Debugfeld).
void CombatState::_process_enemy_turn() {
    _clear_enemy_turn_output();
    TypedArray<Ref<CombatActorState>> turn_order = enemy_actors.duplicate();
    for (Int i = 0, i_end = turn_order.size(); i < i_end; ++i) {
        if (combat_finished) {
            break;
        }
        active_enemy_index = i;
        Ref<CombatActorState> enemy = turn_order[i];
        if (!enemy_actors.has(enemy)) {
            continue;
        }
        if (!truthy(enemy->metadata.get("is_supported"_s, false))) {
            continue;
        }
        _process_single_enemy_turn(enemy);
    }
    active_enemy_index = -1;
}

// Gegner-KI eines Zuges (Analyse Abschnitt 4.2, Z. 164-168): angegriffen
// wird aus Chebyshev-Nachbarschaft (Z. 164) ODER -- fuer Gegner mit
// Distanzangriff -- aus der Ferne entlang einer Geraden/Diagonale (Z. 166).
// Sonst ein Schritt Richtung Spieler bzw. im Fluchtzustand von ihm weg
// (kein Pfadfinden).
void CombatState::_process_single_enemy_turn(Ref<CombatActorState> enemy) {
    if (player_actor == nullptr) {
        return;
    }
    if (_tick_enemy_poison_and_check_death(enemy)) {
        return;
    }
    if (_try_enemy_spell_cast(enemy)) {
        return;
    }
    bool fleeing = _is_enemy_fleeing(enemy);
    bool wants_attack = CombatMovementRules::is_chebyshev_adjacent(enemy->position, player_actor->position);
    if (!wants_attack) {
        wants_attack = _wants_ranged_attack(enemy);
    }
    // Rueckzugsverhalten (siehe docs/combat_message_flow_analysis.md
    // Abschnitt 6, Z. 168): ab 20 % Restvitalitaet -- exakt die Schwelle des
    // Verletzungstexts "AUF DER FLUCHT." -- greift der Gegner nur noch mit
    // 50 % Wahrscheinlichkeit an und bewegt sich sonst VOM Spieler weg statt
    // auf ihn zu. Die Probe liegt im Original HINTER der Angriffsentscheidung
    // und gilt deshalb fuer Nah- UND Distanzangriff gleichermassen.
    if (wants_attack && fleeing && _rng != nullptr && _rng->randf() < 0.5) {
        wants_attack = false;
    }
    if (wants_attack) {
        _resolve_enemy_attack(enemy);
        return;
    }
    // Z. 202-216: Schrittkette und Feldabgang sind EIN Ablauf, nicht zwei
    // (Abweichung Nr. 156). `K=2` bleibt dabei am ERSTEN Kandidaten
    // haengen -- nachgerechnet, nicht angenommen: die Grenzpruefung der
    // spaeteren Kandidaten benutzt auf der schon verworfenen Achse
    // denselben oder einen betragskleineren Versatz, und der
    // Wiederholungslauf hat mit `Z1=2` den Fluchtzustand verloren.
    // Neu gegenueber dem Stand davor ist, dass der Feldabgang die
    // Grenzpruefung von Z. 228 auf BEIDEN Achsen bekommt statt nur auf der
    // Schrittachse.
    Dictionary step = CombatMovementRules::resolve_enemy_step(Ref<CombatState>(this), enemy, player_actor->position, fleeing, _rng);
    if (to_int(step.get("step"_s, CombatMovementRules::STEP_NONE)) == CombatMovementRules::STEP_FLED) {
        _report_enemy_fled(enemy);
        return;
    }
    Vector2i direction = step.get("direction"_s, Vector2i::ZERO).to<Vector2i>();
    if (to_int(step.get("step"_s, CombatMovementRules::STEP_NONE)) == CombatMovementRules::STEP_MOVE) {
        enemy->position = CombatMovementRules::get_target_position(enemy, direction);
        // Z. 215: `GOSUB584` hinter dem ausgefuehrten Gegnerschritt --
        // derselbe Klang wie beim Spielerschritt (Z. 90), aber eine eigene
        // Aufrufstelle. Ein Gegner, der sich nicht bewegen kann, ist stumm.
        last_enemy_turn_sound_events.append("world_combat_enemy_steps"_s);
    }
}

bool CombatState::_can_attack_at_range(Ref<CombatActorState> enemy) {
    Int ability_id = to_int(enemy->metadata.get("special_ability_id"_s, -1));
    return ability_id >= RANGED_ATTACK_MIN_ABILITY_ID && ability_id != RANGED_ATTACK_EXCLUDED_ABILITY_ID;
}

// Z. 166 "IFDX=.ORDY=0ORABS(DX)=ABS(DY)THENIFRND(TI)<.5GOTO168": der
// Distanzangriff setzt eine gemeinsame Zeile, Spalte oder exakte Diagonale
// voraus UND loest nur mit 50 % Wahrscheinlichkeit aus -- sonst bewegt sich
// der Gegner in diesem Zug. Die Sichtlinie selbst wird hier NICHT geprueft:
// im Original entscheidet sich erst beim Flug der Geschossbahn, ob sie ein
// Hindernis trifft (Z. 179-182), und der Zug ist dann trotzdem verbraucht.
bool CombatState::_wants_ranged_attack(Ref<CombatActorState> enemy) {
    if (_rng == nullptr || !_can_attack_at_range(enemy)) {
        return false;
    }
    Int dx = player_actor->position.x - enemy->position.x;
    Int dy = player_actor->position.y - enemy->position.y;
    if (dx != 0 && dy != 0 && absi(dx) != absi(dy)) {
        return false;
    }
    return _rng->randf() < 0.5;
}

// Z. 162 "Z1=1:IFL(I)/PEEK(50672+M(I))>.2THENZ1=." -- Fluchtzustand ab
// einschliesslich 20 % Restvitalitaet.
bool CombatState::_is_enemy_fleeing(Ref<CombatActorState> enemy) {
    if (enemy->vitality_max <= 0) {
        return false;
    }
    return double(enemy->current_vitality) / double(enemy->vitality_max) <= 0.2;
}

// Endgueltige Flucht vom Kampffeld (Z. 214 "IFK=2GOTO216", Z. 216). `K=2`
// setzt Z. 228 nur im Fluchtzustand und nur, wenn der geprueften Schritt
// das Feld verlaesst; die Entscheidung faellt in
// `CombatMovementRules.resolve_enemy_step()`, weil sie im Original Teil
// derselben Kette ist. Der Gegner verschwindet ohne Toetungsmeldung und
// ohne Erfahrungsgutschrift.
void CombatState::_report_enemy_fled(Ref<CombatActorState> enemy) {
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    last_enemy_turn_sound_events.append("world_combat_enemy_flees"_s);
    // Z. 216 `...PRINT"{99}"M$(M(I))" IST{13}"` -- hellgruen (Nr. 286).
    _begin_enemy_turn_message_color(COLOR_LIGHT_GREEN);
    last_enemy_turn_messages.append("%s IST"_s % enemy_name);
    last_enemy_turn_messages.append("GEFLOHEN."_s);
    enemy_actors.erase(enemy);
}

// Gift-Tick vor jedem Gegnerzug (Aufgabenstufe 3, siehe
// docs/combat_magic_analysis.md Abschnitt 8, docs/combat_turn_system_analysis.md
// Abschnitt 4.2, Z. 159-161) -- bereits vollstaendig analysiert, aber bislang
// nie tatsaechlich Schaden verursachend implementiert (nur der
// Giftfaktor-Zaehler existierte). Toetung durch Gift vergibt wie jede
// andere Toetung Erfahrung, aber nur die HALBE Menge (Z. 161 "Z2=2:GOSUB535",
// Z. 537 "L=INT((...+.5)/Z2)"). Liefert true, wenn der Gegner starb (sein
// Zug endet dann sofort).
bool CombatState::_tick_enemy_poison_and_check_death(Ref<CombatActorState> enemy) {
    Int damage = CombatStatusEffectService::tick_enemy_poison(enemy, _rng);
    if (damage <= 0) {
        return false;
    }
    // Z. 160 zeigt Zeichen 22 in Hellgruen auf dem Feld des Gegners und
    // schlaegt Z. 592 an -- VOR `IFL(I)>.GOTO162`, also auch dann, wenn er
    // weiterlebt (Nr. 521).
    last_enemy_turn_sound_events.append("world_combat_enemy_poison_damage"_s);
    last_enemy_attack_animations.append(dict(
        {{"position"_s, enemy->position},
         {"hit"_s, false},
         {"path"_s, TypedArray<Vector2i>()},
         {"tile_id"_s, ENEMY_MARKER_TILE_SPECIAL},
         {"color_index"_s, ENEMY_HIT_POISON_MARKER_COLOR},
         {"poisoned_enemy"_s, enemy}}));
    if (enemy->current_vitality > 0) {
        return false;
    }
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    // Z. 161 `...PRINT"{96}"M$(M(I));` -- HELLROT, anders als der
    // Trefferblock daneben (Nr. 286).
    _begin_enemy_turn_message_color(COLOR_LIGHT_RED);
    last_enemy_turn_messages.append(enemy_name);
    last_enemy_turn_messages.append("WURDE DURCH GIFT"_s);
    Ref<CombatActionResult> sub_result = make<CombatActionResult>();
    _kill_enemy(enemy, sub_result, enemy_name, 2);
    last_enemy_turn_messages.append_array(sub_result->messages);
    return true;
}

// Gegner-Magiezauber (Aufgabenstufe 3, siehe docs/combat_magic_analysis.md
// Abschnitt 9): reiner Betaeubungseffekt, keine Distanz-/Sichtlinienpruefung,
// 15 % Wahrscheinlichkeit pro Zug, Widerstand ueber Intelligenz, vollstaendig
// blockierbar durch aktiven Lichtschild. Alle Gegner mit `magic_ai_type=
// "stun_caster"` (special_ability_id 6/7/8/13) nutzen exakt dieselbe Routine
// -- keine erfundene Differenzierung, das Original behandelt sie identisch.
// Liefert true, sobald die 15%-Probe ausgeloest hat (auch bei Widerstand/
// Blockade) -- der Gegner bewegt/greift in diesem Zug dann nicht zusaetzlich
// an, identisch zum Original (Z. 218 fuehrt nie in denselben Zug zurueck zur
// Nahkampfpruefung).
bool CombatState::_try_enemy_spell_cast(Ref<CombatActorState> enemy) {
    if (enemy->magic_ai_type != "stun_caster"_s || character == nullptr || _rng == nullptr) {
        return false;
    }
    if (_rng->randf() > ENEMY_SPELL_TRIGGER_CHANCE) {
        return false;
    }
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    // Jeder Ausgang ist EIN Ereignis: der Schirm steht weiss, bis der Wurf
    // entschieden ist, und wird je Ausgang anders geloescht (Nr. 520).
    Int resist_roll = _rng->randi_range(1, 20);
    if (resist_roll <= character->intelligence) {
        last_enemy_turn_sound_events.append("world_combat_enemy_casts_spell"_s);
        // Z. 219 `SYS5681` steht vor dem Wurf: auch der abgewehrte Zauber
        // schiebt das Fenster eine Zeile weiter (Nr. 429).
        last_enemy_turn_messages.append(""_s);
        return true;
    }
    if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_LIGHT_SHIELD)) {
        last_enemy_turn_sound_events.append("world_combat_spell_warded"_s);
        // Z. 221 `...PRINT"{9A}ZAUBERBANN{13}"` -- hellblau (Nr. 286).
        last_enemy_turn_messages.append(""_s);
        _begin_enemy_turn_message_color(COLOR_LIGHT_BLUE);
        last_enemy_turn_messages.append("ZAUBERBANN"_s);
        last_enemy_turn_messages.append("ABGEWEHRT!"_s);
        return true;
    }
    // FNR(6)+1 (Analyse Abschnitt 9, Z. 198): Bereich 2-7, nicht 1-6.
    Int stun_turns = _rng->randi_range(1, 6) + 1;
    _apply_player_stun(stun_turns);
    last_enemy_turn_sound_events.append("world_combat_enemy_spell_hits"_s);
    _begin_enemy_turn_message_color(COLOR_PURPLE);  // Z. 222 `{9C}` (Nr. 437)
    last_enemy_turn_messages.append("DIE MAGIE DES"_s);
    last_enemy_turn_messages.append("%sS"_s % enemy_name);
    last_enemy_turn_messages.append("HAT DICH"_s);
    last_enemy_turn_messages.append("BETÄUBT!"_s);
    last_enemy_turn_messages.append(""_s);  // Z. 198 endet auf `SYS5681` (Nr. 429)
    return true;
}

// Gegnerangriff (Analyse Abschnitt 4.3, docs/equipment_system_analysis.md
// Abschnitt 5/6): Trefferwurf ohne Fehlschlagsmeldung (Original stumm bei
// Fehlschlag), Paradewurf des Spielers (effective_parry == CharacterData.defense,
// unterdrueckt bei Betaeubung), Schaden abzueglich Ruestungswert, zuzueglich
// Schildwert (nur falls nicht betaeubt, Analyse Abschnitt 4.3 -- kein
// Kritisch-Treffer-Konzept fuer Gegnerangriffe belegt, daher keine
// Ruestungs-Ignorierung hier). Schaden reduziert auf CharacterData.vitality
// -- keine getrennte Kopie (siehe Klassendoku "character").
// Siehe last_enemy_attack_animations-Klassendoku: ein Eintrag je
// Angriffsversuch, unabhaengig vom Ausgang.
// `path` (optional): die Zellen der Geschossbahn VOR dem Zielfeld, in
// Flugreihenfolge (Analyse Abschnitt 10, Z. 179-181 -- das Original zeigt
// den Marker auf jedem Feld der Bahn nacheinander). Leer beim Nahkampf, wo
// die Bahn nur aus dem Zielfeld selbst besteht.
void CombatState::_record_enemy_attack_animation(bool was_hit, Vector2i position, TypedArray<Vector2i> path, Dictionary appearance) {
    if (player_actor == nullptr) {
        return;
    }
    Vector2i target = position != Vector2i(-1, -1) ? position : player_actor->position;
    last_enemy_attack_animations.append(dict(
        {{"position"_s, target},
         {"hit"_s, was_hit},
         {"path"_s, path},
         {"tile_id"_s, to_int(appearance.get("tile_id"_s, ENEMY_MARKER_TILE_DEFAULT))},
         {"color_index"_s, to_int(appearance.get("color_index"_s, -1))}}));
}

void CombatState::_resolve_enemy_attack(Ref<CombatActorState> enemy) {
    if (character == nullptr || _rng == nullptr) {
        return;
    }
    String enemy_name = to_string(enemy->metadata.get("combat_name"_s, "GEGNER"_s)).to_upper();
    Ref<CombatEquipmentValues> equipment = CombatEquipmentCalculator::calculate(character);
    // Genau EINMAL je Angriff auswerten (siehe _enemy_marker_appearance()):
    // dieselbe Farbe steuert Darstellung UND Zusatzeffekt.
    Dictionary appearance = _enemy_marker_appearance(enemy);
    // Geschossbahn (Analyse Abschnitt 10, Z. 178-182): laeuft auch beim
    // Nahkampf durch -- dort besteht sie aus genau einem Schritt, der den
    // Spieler immer erreicht, das Ergebnis ist also unveraendert. Erreicht die
    // Bahn den Spieler nicht (Hindernis oder Kartenrand), verpufft der Angriff
    // STUMM: das Original spielt an dieser Stelle nur einen Ton (GOSUB590) und
    // gibt keine Textmeldung aus. Der Zug des Gegners ist trotzdem verbraucht.
    Ref<LineOfSightResult> projectile = CombatLineOfSightService::check_enemy_projectile(Ref<CombatState>(this), enemy);
    if (!projectile->clear) {
        Vector2i stop_position = projectile->blocking_position;
        if (stop_position == Vector2i(-1, -1)) {
            stop_position = !projectile->checked_cells.is_empty() ? projectile->checked_cells[-1] : enemy->position;
        }
        TypedArray<Vector2i> flight_path = projectile->checked_cells.duplicate();
        if (!flight_path.is_empty()) {
            flight_path.remove_at(flight_path.size() - 1);
        }
        last_enemy_turn_sound_events.append("world_combat_enemy_shot_blocked"_s);
        _record_enemy_attack_animation(false, stop_position, flight_path, appearance);
        return;
    }
    // Alle Bahnzellen ausser dem Zielfeld (auf dem der Spieler steht).
    TypedArray<Vector2i> attack_path = projectile->checked_cells.duplicate();
    if (!attack_path.is_empty()) {
        attack_path.remove_at(attack_path.size() - 1);
    }
    Int hit_roll = _rng->randi_range(1, 20);
    if (hit_roll > to_int(enemy->metadata.get("attack_stat"_s, 0))) {
        last_enemy_turn_sound_events.append("world_combat_enemy_misses"_s);
        _record_enemy_attack_animation(false, player_actor->position, attack_path, appearance);
        return;
    }
    Int parry_roll = _rng->randi_range(1, 20);
    if (parry_roll <= equipment->effective_parry && !character->stunned) {
        last_enemy_turn_messages.append("DU PARIERST."_s);
        last_enemy_turn_sound_events.append("world_combat_player_parries"_s);
        _record_enemy_attack_animation(false, player_actor->position, attack_path, appearance);
        return;
    }
    // Z. 187 `K=PEEK(50710+M(I))/2+2` -- BASIC rechnet mit dem halben Punkt
    // weiter, er oeffnet einen Schadenspunkt nach oben (Nr. 430).
    double base_damage = to_float(enemy->metadata.get("attack_damage_base"_s, 0)) / 2.0 + 2.0;
    Int raw_damage = _roll_weapon_damage(base_damage, 0);
    // Z. 187 `ZZ=RS:IFPEEK(49284)THENZZ=ZZ+ZZ` -- der SCHUTZSCHILD verdoppelt
    // den Ruestungswert. (`ZZ` ist hier NICHT der Zaubermerker, sondern eine
    // wiederverwendete Hilfsvariable des Gegnerzugs.) Fehlte hier bislang,
    // obwohl der Dungeonkampf sie seit 2026-08-11 kennt.
    Int armor_reduction = equipment->armor_value;
    if (CombatStatusEffectService::is_buff_active(character, CombatStatusEffectService::EFFECT_SHIELD)) {
        armor_reduction += armor_reduction;
    }
    // KORRIGIERT 2026-08-12: hier stand `armor_value - shield_value`, der
    // Schild ERHOEHTE also den erlittenen Schaden. Z. 188 lautet
    // `K=L+FNR(K-L)-ZZ+SH*(PEEK(49279)=0)` -- in CBM-BASIC ist eine wahre
    // Vergleichsoperation `-1`, `+SH*(-1)` zieht den Schildwert also ab.
    // Derselbe Vorzeichenfehler war am 2026-08-11 bereits im Dungeonkampf
    // gefunden worden; diese Fassung blieb damals stehen.
    Int reduction = armor_reduction + (!character->stunned ? equipment->shield_value : 0);
    Int damage = maxi(raw_damage - reduction, 1);
    last_raw_damage = raw_damage;
    last_damage_reduction = reduction;
    last_final_damage = damage;
    last_attack_was_critical = false;
    last_enemy_turn_sound_events.append("world_combat_enemy_hits"_s);
    _record_enemy_attack_animation(true, player_actor->position, attack_path, appearance);
    character->vitality = maxi(character->vitality - damage, 0);
    // Z. 189 `SYS5681:PRINT"{99}"M$(M(I))" HAT{13}"` -- hellgruen. Live
    // gemessen am 2026-09-08 (Nr. 286).
    _begin_enemy_turn_message_color(COLOR_LIGHT_GREEN);
    last_enemy_turn_messages.append("%s HAT"_s % enemy_name);
    last_enemy_turn_messages.append_array(_enemy_hit_intensity_lines(damage));
    if (character->vitality > 0) {  // Z. 194: der Tod springt vorbei (Nr. 544)
        _apply_enemy_hit_side_effect(enemy, to_int(appearance["color_index"_s]));
    }
    if (character->vitality <= 0) {
        // Z. 194 legt die Figur, BEVOR Z. 530 den Todestext schreibt:
        // `IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530`. Die Reihenfolge ist
        // seit Abweichung Nr. 290 nicht mehr gleichgueltig -- `request_death()`
        // laeuft synchron bis in DeathFlowController.capture_death_viewport()
        // durch und zieht dort den Abzug des Kampffelds. Stuende die Zeile
        // weiter unten, waere die Figur auf dem Todesbild noch stehend.
        _set_player_graphic(true);
        // Zentrale Todesentscheidung (docs/death_architecture.md): CombatState
        // selbst entscheidet nicht mehr ueber Tod, sondern fragt GameStateData/
        // DeathService. `defeat`/`defeat_cause`/`phase` bleiben zusaetzlich
        // gesetzt (bestehende Kampf-UI/Debugoverlay/Tests lesen diese Felder
        // weiterhin), der eigentliche Szenenabbruch erfolgt strukturell durch
        // DeathFlowController (Reaktion auf GameStateData.death_triggered).
        if (game_state != nullptr) {
            // Die Kampfschleife ruft kein `SYS5440` (twna Z. 83-...), der
            // Zaehler steht also noch auf dem Zug, in dem der Kampf begann --
            // deshalb `turns` und nicht current_turn_number() (Nr. 69).
            game_state->request_death(DeathCauseData::Cause::MONSTER, enemy_name, "combat"_s, game_state->turn_counter_state->turns);
        }
        combat_finished = true;
        defeat = true;
        defeat_cause = "MONSTER"_s;
        phase = Phase::DEFEAT;
    }
}

// Zeilen der Gegner-Trefferansage nach Schadenshoehe (siehe
// docs/combat_message_flow_analysis.md Abschnitt 3, Z. 189-194). Der Bereich
// 7-9 bekommt originalgetreu GAR KEIN Intensitaetswort -- Z. 192 springt ohne
// Zeilenwechsel direkt zu "GETROFFEN!", das dadurch in derselben Zeile wie
// "DICH " landet. `damage` ist der bereits ruestungsbereinigte Endschaden K.
TypedArray<String> CombatState::_enemy_hit_intensity_lines(Int damage) {
    // "SEHR" bei Mindest- UND Hoechstschaden (Z. 189 "IFK=1ORK>12").
    bool very = damage == 1 || damage > 12;
    String word = ""_s;
    if (damage < 4) {
        word = "SCHWACH"_s;
    } else if (damage < 7) {
        word = "LEICHT"_s;
    } else if (damage >= 10) {
        word = "SCHWER"_s;
    }
    if (word.is_empty()) {
        // 7-9: kein Intensitaetswort, "GETROFFEN!" bleibt in der "DICH"-Zeile.
        return !very ? array_of<String>({"DICH GETROFFEN!"_s}) : array_of<String>({"DICH SEHR"_s, "GETROFFEN!"_s});
    }
    if (very) {
        return array_of<String>({"DICH SEHR"_s, word, "GETROFFEN!"_s});
    }
    return array_of<String>({"DICH %s"_s % word, "GETROFFEN!"_s});
}

const Dictionary& CombatState::ENEMY_MARKER_TILE_BY_ABILITY() {
    static const Dictionary value = dict({{10, 24}, {11, 25}});
    return value;
}

const Dictionary& CombatState::ENEMY_MARKER_RANDOM_COLORS() {
    static const Dictionary value = dict({{12, array_of<Int>({4, 10, 13})}, {14, array_of<Int>({4, 13})}});
    return value;
}

Dictionary CombatState::_enemy_marker_appearance(Ref<CombatActorState> enemy) {
    Int ability_id = to_int(enemy->metadata.get("special_ability_id"_s, -1));
    Int tile_id = ENEMY_MARKER_TILE_DEFAULT;
    // Z. 169: Zeichen 21, Farbe 7 -- ausser bei Typ 1/9 (Farbe 13).
    Int color_index = ability_id == 1 || ability_id == 9 ? 13 : 7;
    // Z. 170: alle uebrigen Typen > 1 (ausser 3 und 7) nutzen Zeichen 22.
    if (ability_id > 1 && ability_id != 3 && ability_id != 7) {
        tile_id = ENEMY_MARKER_TILE_SPECIAL;
        color_index = 14;
        if (ability_id == 9) {
            color_index = 4;  // Z. 171
        } else if (ability_id == 4) {
            color_index = 10;  // Z. 172
        } else if (ability_id == 5) {
            color_index = 13;  // Z. 173
        }
    }
    if (ENEMY_MARKER_TILE_BY_ABILITY().has(ability_id)) {
        tile_id = ENEMY_MARKER_TILE_BY_ABILITY()[ability_id].to<Int>();
        color_index = ENEMY_MARKER_UNCOLORED_TILE_COLOR;
    }
    if (ENEMY_MARKER_RANDOM_COLORS().has(ability_id) && _rng != nullptr) {
        Array choices = ENEMY_MARKER_RANDOM_COLORS()[ability_id].to<TypedArray<Int>>();
        color_index = to_int(choices[_rng->randi_range(0, choices.size() - 1)]);
    }
    return dict({{"tile_id"_s, tile_id}, {"color_index"_s, color_index}});
}

const TypedArray<Int>& CombatState::ENEMY_HIT_SIDE_EFFECT_ABILITY_IDS() {
    static const TypedArray<Int> value = array_of<Int>({1, 5, 8, 9, 14});
    return value;
}

void CombatState::_apply_enemy_hit_side_effect(Ref<CombatActorState> enemy, Int marker_color_index) {
    if (character == nullptr || _rng == nullptr) {
        return;
    }
    Int ability_id = to_int(enemy->metadata.get("special_ability_id"_s, -1));
    if (!ENEMY_HIT_SIDE_EFFECT_ABILITY_IDS().has(ability_id)) {
        return;
    }
    // Z. 195 "ORFNR(20)<=GEGOTO201": ein gelungener Geschicklichkeitswurf
    // verhindert den Zusatzeffekt vollstaendig.
    if (_rng->randi_range(1, 20) <= character->dexterity) {
        return;
    }
    if (marker_color_index == ENEMY_HIT_POISON_MARKER_COLOR) {
        // Z. 199-200: Giftstufe +1, gedeckelt bei 9.
        character->poison_level = mini(character->poison_level + 1, CombatStatusEffectService::ENEMY_POISON_FACTOR_MAX);
        _drop_exclamation_mark();
        last_enemy_turn_messages.append("UND VERGIFTET!"_s);
    } else if (marker_color_index == ENEMY_HIT_STUN_MARKER_COLOR) {
        // Z. 198 "POKE49279,FNR(6)+1": Betaeubung 2-7 Runden, identische
        // Formel wie beim Gegner-Betaeubungszauber (_try_enemy_spell_cast()).
        _apply_player_stun(_rng->randi_range(1, 6) + 1);
        _drop_exclamation_mark();
        last_enemy_turn_messages.append("UND BETÄUBT!"_s);
        last_enemy_turn_messages.append(""_s);  // Z. 198 (Nr. 429)
    }
}

// Z. 194 `"GETROFFEN!{9D}";` laesst den Cursor auf dem Ausrufezeichen, Z. 197
// `PRINT" {13}"` ueberschreibt es (Nr. 433).
void CombatState::_drop_exclamation_mark() {
    Int last = last_enemy_turn_messages.size() - 1;
    if (last >= 0) {
        last_enemy_turn_messages.set(last, last_enemy_turn_messages[last].trim_suffix("!"_s));
    }
}

// Sieg: alle Gegner sind aus enemy_actors entfernt (siehe _kill_enemy()).
// Niederlage wird NICHT hier ausgewertet -- _resolve_enemy_attack() setzt
// combat_finished/defeat/phase bereits synchron beim toedlichen Treffer
// (siehe _run_enemy_half_turn(), das diese Methode nur bei not combat_finished
// aufruft).
void CombatState::_evaluate_combat_end() {
    if (enemy_actors.is_empty()) {
        combat_finished = true;
        victory = true;
        phase = Phase::VICTORY;
        // Z. 157 -> 255/258 enden auf `GOTO3`, und Z. 3 raeumt alle sieben
        // Statuszaehler ab (siehe clear_all_counters()).
        CombatStatusEffectService::clear_all_counters(character);
    }
}

Ref<CombatActorState> CombatState::_build_player_actor(Ref<CombatMapData> p_map_data) {
    Ref<CombatActorState> actor = make<CombatActorState>();
    actor->actor_instance_id = "player"_s;
    actor->actor_kind = CombatActorState::ActorKind::PLAYER;
    actor->original_enemy_id = -1;
    actor->movement_type = WorldEnemyData::MovementType::WALK;
    // Z. 69 `POKEP,27` -- bedingungslos, auch bei stehender Betaeubung
    // (Nr. 285). Erst Z. 198 legt die Figur wieder hin.
    Dictionary actor_data = CombatActorCatalog::get_player_actor(false);
    actor->graphic_id = _extract_graphic_id(actor_data);
    actor->metadata = dict({{"confidence"_s, actor_data.get("confidence"_s, "confirmed"_s)}});
    TypedArray<Vector2i> candidates = p_map_data->get_player_spawn_candidates();
    actor->position = !candidates.is_empty() ? candidates[0] : Vector2i(5, 9);
    return actor;
}

TypedArray<Ref<CombatActorState>> CombatState::_build_enemy_actors(
    Ref<CombatMapData> p_map_data, Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    TypedArray<Ref<CombatActorState>> enemies;
    Dictionary primary = _resolve_primary_blueprint(encounter);
    Int primary_index = to_int(primary.get("combat_index"_s, -1));
    TypedArray<Vector2i> candidates = p_map_data->get_enemy_spawn_candidates().duplicate();
    _shuffle_positions(candidates, rng);
    Int count = clampi(encounter->enemy_count, 0, candidates.size());
    // Gemischte Gruppen (Original Z. 504-514, siehe
    // docs/mixed_enemy_groups_analysis.md): erst HIER moeglich, weil die
    // Zusammensetzung das fertige Kampffeld braucht -- den Bruecken-Sonderfall
    // ueber das Weltkartenterrain und Zelle (0,0) fuer die Bewegungsart eines
    // fliegenden Leittyps (Z. 512 `PEEK(832)`).
    last_group_composition = EnemyGroupCompositionService::compose(
        primary_index, maxi(count, 1), encounter->player_level, encounter->terrain_id, p_map_data->get_tile(Vector2i(0, 0)), rng);
    // Grafik/Kampfwerte/Name je vorkommender Gegnerart genau einmal aufloesen.
    Dictionary blueprints = dict({{primary_index, primary}});
    for (Int i = 0, i_end = count; i < i_end; ++i) {
        Int member_index = primary_index;
        if (i < last_group_composition->member_indices.size()) {
            member_index = last_group_composition->member_indices[i];
        }
        if (!blueprints.has(member_index)) {
            blueprints.set(member_index, _resolve_member_blueprint(member_index));
        }
        Dictionary blueprint = blueprints[member_index].to<Dictionary>();
        Dictionary stats = blueprint.get("stats"_s, Dictionary()).to<Dictionary>();
        Ref<CombatActorState> actor = make<CombatActorState>();
        actor->actor_instance_id = "enemy_%d"_s % i;
        actor->actor_kind = CombatActorState::ActorKind::ENEMY;
        // Slot 0 behaelt die Original-ID der Begegnung (die Goldberechtigung
        // liest im Original ausschliesslich `M(0)`, Z. 70); beigemischte
        // Mitglieder tragen ihren eigenen Tabellenindex.
        actor->original_enemy_id = member_index == primary_index ? encounter->enemy_original_id : member_index;
        actor->graphic_id = to_int(blueprint.get("graphic_id"_s, -1));
        actor->movement_type = to_int(blueprint.get("movement_type"_s, WorldEnemyData::MovementType::WALK));
        actor->position = _take_spawn_cell(candidates, actor->movement_type, p_map_data);
        if (!p_map_data->is_inside(actor->position)) {
            if (i > 0) {
                continue;
            }
            // Ohne Leitfigur gaebe es keinen Kampf.
            actor->position = candidates.pop_front();
        }
        actor->vitality_max = !stats.is_empty() ? to_int(stats.get("vitality_max"_s, 1)) : 0;
        actor->current_vitality = actor->vitality_max;
        actor->magic_ai_type = to_string(blueprint.get("magic_ai_type"_s, "none"_s));
        actor->spell_ids = blueprint.get("spell_ids"_s, TypedArray<Int>()).to<TypedArray<Int>>();
        actor->metadata = dict(
            {{"project_name"_s, blueprint.get("project_name"_s, encounter->enemy_name)},
             {"combat_name"_s, EnemyGroupCompositionService::display_name_for(
                                   last_group_composition, member_index, to_string(blueprint.get("combat_name"_s, ""_s)))},
             {"confidence"_s, blueprint.get("confidence"_s, "unresolved"_s)},
             {"is_debug_placeholder"_s, blueprint.get("is_debug_placeholder"_s, false)},
             {"is_supported"_s, blueprint.get("is_supported"_s, false)},
             {"combat_index"_s, stats.get("index"_s, -1)},  // Kampfwerte fuer Aufgabenstufe 3 (Analyse Abschnitt 3.3/3.4/7),
                                                            // datengetrieben aus combat_enemy_stats.json -- keine Werte hart
                                                            // im Code kodiert.

             {"armor"_s, stats.get("armor"_s, 0)},
             {"parry_stat"_s, stats.get("parry_stat"_s, 0)},
             {"attack_stat"_s, stats.get("attack_stat"_s, 0)},
             {"attack_damage_base"_s, stats.get("attack_damage_base"_s, 0)},
             {"experience_reward"_s, stats.get("experience_reward"_s, 0)},
             {"category"_s, stats.get("category"_s, 1)},  // Original-Sonderfaehigkeit Z2 (siehe
                                                          // docs/combat_message_flow_analysis.md Abschnitt 4) -- steuert den
                                                          // Zusatzeffekt "UND VERGIFTET!"/"UND BETÄUBT!" nach einem
                                                          // Gegnertreffer. Bislang wurde dieses Feld ausschliesslich fuer die
                                                          // Zuordnung des Gegner-Betaeubungszaubers gelesen.

             {"special_ability_id"_s, stats.get("special_ability_id"_s, -1)}});
        enemies.append(actor);
    }
    return enemies;
}

// Nimmt die erste freie Zelle aus der gemischten Liste, auf der diese
// Bewegungsart stehen darf (Z. 486-488/516-518). Eine Gruppe kann Laeufer,
// Schwimmer und Flieger mischen, die Zone allein genuegt also nicht (Nr. 405).
Vector2i CombatState::_take_spawn_cell(TypedArray<Vector2i> candidates, Int movement_type, Ref<CombatMapData> p_map_data) {
    for (Int i = 0, i_end = candidates.size(); i < i_end; ++i) {
        if (CombatMovementRules::is_spawn_allowed(movement_type, p_map_data, candidates[i])) {
            return candidates.pop_at(i);
        }
    }
    return NO_SPAWN_CELL;
}

// Leittyp `K` der Begegnung: Grafik, Kampfwerte, Namen und der
// Kampfwerttabellenindex, mit dem EnemyGroupCompositionService weiterrechnet.
//
// Wandernder Weltkarten-Gegner (WorldMonsterService): stammt direkt aus
// der 38er-Kampfwerttabelle und hat deshalb eine ableitbare Grafik-ID
// (`original_graphic_id = index + 32`), aber KEINEN Eintrag im
// `project_encounter_mapping` -- das kennt nur die benannten
// Sonderbegegnungen. Ohne diesen Zweig wuerde
// get_actor_for_project_encounter() zu Recht einen Fehler melden.
Dictionary CombatState::_resolve_primary_blueprint(Ref<WorldEncounterData> encounter) {
    Dictionary actor_data;
    if (encounter->world_monster_index >= 0) {
        actor_data = CombatActorCatalog::get_actor_by_graphic_id(encounter->world_monster_index + WorldMonsterSlot::TILE_ID_OFFSET);
    }
    if (actor_data.is_empty()) {
        actor_data = CombatActorCatalog::get_actor_for_project_encounter(encounter->enemy_name);
    }
    Int graphic_id = _extract_graphic_id(actor_data);
    Dictionary stats;
    if (graphic_id >= 32) {
        stats = CombatEnemyStats::get_stats_by_graphic_id(graphic_id);
    }
    // Der Leittyp `K` ist im Original der Tabellenindex des Kartentiles
    // (Z. 57 `K=PEEK(892)-32`). `enemy_original_id` hat Vorrang vor dem aus
    // der Grafik abgeleiteten Index, weil beide auseinanderfallen koennen: die
    // Wasserbegegnung hat `K=2` (PIRATENSCHIFF), stellt aber Mitglieder mit
    // Index 34/36 ins Feld (Z. 505-507) -- das Schiff selbst kaempft nie
    // (Z. 511).
    Int table_index = to_int(stats.get("index"_s, -1));
    if (encounter->enemy_original_id >= 0) {
        Dictionary by_original_id = CombatEnemyStats::get_stats_by_index(encounter->enemy_original_id);
        if (!by_original_id.is_empty()) {
            table_index = encounter->enemy_original_id;
        }
    }
    Dictionary blueprint = _blueprint_from_stats(stats);
    blueprint.set("graphic_id"_s, graphic_id);
    blueprint.set("combat_index"_s, table_index);
    blueprint.set("is_debug_placeholder"_s, truthy(actor_data.get("is_debug_placeholder"_s, false)));
    blueprint.set("confidence"_s, to_string(actor_data.get("confidence"_s, "unresolved"_s)));
    blueprint.set("project_name"_s, encounter->enemy_name);
    blueprint.set("combat_name"_s, ENEMY_COMBAT_NAME_OVERRIDES().get(encounter->enemy_name, encounter->enemy_name));
    return blueprint;
}

// Beigemischtes Gruppenmitglied (Original `M(I)` mit `I > J`, Z. 509-514): rein
// ueber den Kampfwerttabellenindex aufgeloest, ohne
// `project_encounter_mapping` -- eine Ablehnungsstichprobe kann jeden der 38
// Indizes liefern, und die Grafik-ID ist daraus direkt ableitbar
// (`graphic_id = index + 32`, dieselbe Regel wie beim Weltkarten-Roamer).
Dictionary CombatState::_resolve_member_blueprint(Int member_index) {
    Dictionary stats = CombatEnemyStats::get_stats_by_index(member_index);
    Int graphic_id = member_index + WorldMonsterSlot::TILE_ID_OFFSET;
    Dictionary actor_data = CombatActorCatalog::get_actor_by_graphic_id(graphic_id);
    Dictionary blueprint = _blueprint_from_stats(stats);
    blueprint.set("graphic_id"_s, !actor_data.is_empty() ? _extract_graphic_id(actor_data) : -1);
    blueprint.set("combat_index"_s, member_index);
    blueprint.set("is_debug_placeholder"_s, truthy(actor_data.get("is_debug_placeholder"_s, false)));
    blueprint.set("confidence"_s, to_string(actor_data.get("confidence"_s, "unresolved"_s)));
    // Der Original-Tabellenname ist fuer ein beigemischtes Mitglied auch der
    // Anzeigename (Z. 124/146/383 lesen `M$(M(I))`); die befristete Umbenennung
    // im Wasserkampf setzt EnemyGroupCompositionService.display_name_for().
    String table_name = to_string(stats.get("name"_s, ""_s));
    blueprint.set("project_name"_s, table_name);
    blueprint.set("combat_name"_s, table_name);
    return blueprint;
}

// Gemeinsamer, aus der Kampfwerttabelle abgeleiteter Teil beider Blueprints.
//
// Bewegungsart und Nahkampf-Unterstuetzung stammen aus der
// Original-Kampfwerttabelle (docs/combat_turn_system_analysis.md
// Abschnitt 7/8), nicht aus der Aussenwelt-Begegnungsauswahl
// (WorldEnemyData) -- beide Systeme koennen abweichen, siehe
// docs/world_encounter_analysis.md Abschnitt 3.
//
// Aufgabenstufe 3 (siehe docs/combat_magic_analysis.md Abschnitt 9): die
// vier special_ability_id-Werte 6/7/8/13, die `is_supported_for_melee`
// bislang als "nicht unterstuetzt" ausschloss (weil ihr Fernkampf-/
// Zauber-Codepfad noch nicht implementiert war), sind ueber den
// Gegner-Betaeubungszauber unterstuetzt -- SpellCatalog bleibt einzige
// Quelle dieser Zuordnung, kein doppelt gepflegter Sonderfall.
Dictionary CombatState::_blueprint_from_stats(Dictionary stats) {
    Dictionary blueprint = dict(
        {{"stats"_s, stats},
         {"movement_type"_s, WorldEnemyData::MovementType::WALK},
         {"magic_ai_type"_s, "none"_s},
         {"spell_ids"_s, TypedArray<Int>()},
         {"is_supported"_s, false}});
    if (stats.is_empty()) {
        return blueprint;
    }
    blueprint.set("movement_type"_s, to_int(stats.get("movement_type"_s, WorldEnemyData::MovementType::WALK)));
    Ref<SpellData> enemy_spell = SpellCatalog::get_enemy_spell(to_int(stats.get("special_ability_id"_s, -1)));
    if (enemy_spell != nullptr) {
        blueprint.set("magic_ai_type"_s, "stun_caster"_s);
        blueprint.set("spell_ids"_s, array_of<Int>({enemy_spell->id}));
    }
    blueprint.set("is_supported"_s, truthy(stats.get("is_supported_for_melee"_s, false)) || blueprint["magic_ai_type"_s] != "none"_s);
    return blueprint;
}

// Abweichung Nr. 285 -- die Spielfigur hat ZWEI Grafiken, und `twna`
// schaltet zwischen ihnen an vier Stellen um:
//
//    69 P=832+11*Y+X:Q=PEEK(P):POKEP,27:SYS4361:…      Kampfbeginn, stehend
//    73 PRINT"{05}@{C7}{9D}";:Z=0:POKEP,27:SYS4361      Zugkopf, stehend
//   194 …IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530    toedlicher Treffer
//   198 PRINT"BETÄUBT!{13}":POKEP,26:SYS4361:…          Betaeubung
//
// **Keine Ableitung aus `character.stunned`.** Z. 69 setzt 27 bedingungslos
// und Z. 72 springt bei stehender Betaeubung weg, BEVOR Z. 73 laeuft -- wer
// betaeubt in einen Kampf geht, steht darin. Die Kachel ist ein
// geschriebener Zellinhalt, kein berechneter Zustand.
//
// Dass 26 die Figur ist und kein Bodenbelag, entscheidet Z. 180: die
// Bahnschleife des Gegners trifft den Spieler auf `HQ=27 OR HQ=26`.
void CombatState::_set_player_graphic(bool is_down) {
    if (player_actor == nullptr) {
        return;
    }
    Dictionary actor_data = is_down ? CombatActorCatalog::get_player_actor(true) : CombatActorCatalog::get_player_actor(false);
    player_actor->graphic_id = _extract_graphic_id(actor_data);
}

// Z. 198 setzt Zaehler UND Kachel in derselben Zeile; Z. 222 (der
// Betaeubungszauber) endet auf `GOTO198` und teilt sie sich deshalb.
void CombatState::_apply_player_stun(Int turns) {
    CombatStatusEffectService::apply_player_stun(character, turns);
    _set_player_graphic(true);
}

Int CombatState::_extract_graphic_id(Dictionary actor_data) {
    if (actor_data.is_empty()) {
        return -1;
    }
    Variant raw = actor_data.get("original_graphic_id"_s);
    return raw != nullptr ? to_int(raw) : -1;
}

void CombatState::_shuffle_positions(TypedArray<Vector2i> positions, Ref<RandomNumberGenerator> rng) {
    for (Int i = positions.size() - 1; i > 0; --i) {
        Int j = rng->randi_range(0, i);
        Vector2i tmp = positions[i];
        positions.set(i, positions[j]);
        positions.set(j, tmp);
    }
}

// Z. 535 (`twna`) bzw. Z. 13115 (`twnm`/`twnp`) -- die Singularform, und
// zwar als ANZEIGEkorrektur statt als eigener Text (Abweichung Nr. 144):
//
//     535 …PRINTMID$(STR$(L),2)" PUNKTE.";:IFL=1THENPRINT"{9D}{9D}. ";
//
// `PRINT` schreibt erst "1 PUNKTE.", dann fahren zwei `{9D}` (CRSR LEFT)
// auf das `E` zurueck und `". "` ueberschreibt `E.` mit `. ` -- auf dem
// Bildschirm steht `1 PUNKT.`. Wer nur das Detokenisat liest, sieht die
// Pluralform und den Cursor-Trick getrennt; das Bildschirmergebnis ist die
// Quelle, nicht die Druckreihenfolge (siehe
// [[reference_a_cursor_up_in_a_print_is_a_correction]]).
String CombatState::experience_points_line(Int amount) {
    return amount == 1 ? "%d PUNKT."_s % amount : "%d PUNKTE."_s % amount;
}

static const ClassBinder<CombatState> binder_CombatState("CombatState", "res://scripts/combat/combat_state.gd", [](ClassInfo& c) {
    c.constant("Phase", [] { return Variant(CombatState::Phase::dictionary()); });
    c.field("map_data", &CombatState::map_data);
    c.field("victory", &CombatState::victory);
    c.field("character", &CombatState::character);
    c.field("game_state", &CombatState::game_state);
    c.field("_rng", &CombatState::_rng);
    c.constant("COLOR_LIGHT_RED", [] { return Variant(CombatState::COLOR_LIGHT_RED); });
    c.constant("COLOR_YELLOW", [] { return Variant(CombatState::COLOR_YELLOW); });
    c.constant("COLOR_LIGHT_GREEN", [] { return Variant(CombatState::COLOR_LIGHT_GREEN); });
    c.constant("COLOR_LIGHT_BLUE", [] { return Variant(CombatState::COLOR_LIGHT_BLUE); });
    c.method("_try_enemy_spell_cast", &CombatState::_try_enemy_spell_cast);
    c.method("_enemy_marker_appearance", &CombatState::_enemy_marker_appearance);
});

}  // namespace ddd
