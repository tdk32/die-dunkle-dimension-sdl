#include "game/dungeon3d/dungeon_turn_processor.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_move_result.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_transition_service.h"
#include "game/dungeon3d/dungeon_trap_data.h"
#include "game/dungeon3d/dungeon_trap_result.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/loot/gold_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

DungeonTurnProcessor::DungeonTurnProcessor() {
    _world_turn_processor = make<WorldTurnProcessor>();
}

const TypedArray<String>& DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST"_s, "DEN RAUM."_s});
    return value;
}

const TypedArray<Int>& DungeonTurnProcessor::POISON_TICK_ACTIONS() {
    static const TypedArray<Int> value = array_of<Int>({Action::MOVE_FORWARD});
    return value;
}

const Dictionary& DungeonTurnProcessor::HUNGER_DAMAGE_BY_DUNGEON() {
    static const Dictionary value = dict({{"schatzhoehle"_s, 0}, {"kroloc_castle"_s, 1}});
    return value;
}

// Reicht den geteilten Zugzaehler des GameState durch (Nr. 69). Ohne diesen
// Aufruf zaehlt der Dungeon auf seinem eigenen Zaehler -- so bleiben
// Testaufbauten ohne GameState unveraendert.
void DungeonTurnProcessor::use_shared_counter(Ref<TurnCounterState> counter) {
    _world_turn_processor->use_shared_counter(counter);
}

// Der Wert, den `PEEK(49208)` waehrend des laufenden Zuges liefert -- fuer
// die Zuganzeige des Todesbildschirms (twnm/twnp Z. 12920), wenn der Tod IM
// Rundenkopf passiert (Gift, Hunger): dort ist process_turn() vorzeitig
// zurueckgekehrt und hat noch nicht erhoeht.
Int DungeonTurnProcessor::current_turn_number() {
    return _world_turn_processor->current_turn_number();
}

// Der bereits erhoehte Zaehlerstand -- fuer den Tod NACH abgeschlossenem
// Rundenkopf: die Falle (Z. 5225, Nr. 549) und jeder Kampftod.
// Die Kampfschleife (Z. 1100-1110) ruft kein `SYS5440`, der Zaehler steht
// noch auf dem Zug, in dem der Kampf begonnen hat.
Int DungeonTurnProcessor::turn_count() {
    return _world_turn_processor->get_turn_count();
}

const Dictionary& DungeonTurnProcessor::TICK_SOUNDS() {
    static const Dictionary value =
        dict({{"world_poison_damage"_s, "dungeon_poison_damage"_s}, {"world_starvation_damage"_s, "dungeon_starvation_damage"_s}});
    return value;
}

void DungeonTurnProcessor::_append_tick_sounds(Ref<WorldTurnResult> world_tick, Ref<DungeonTurnResult> result) {
    for (String event_id : world_tick->sound_event_ids) {
        String mapped = to_string(TICK_SOUNDS().get(event_id, ""_s));
        if (!mapped.is_empty()) {
            result->sound_event_ids.append(mapped);
        }
    }
}

// Der Rundenkopf Z. 100-104 (siehe NEUTRAL_TERRAIN_ID-Klassendoku). Er steht
// im Original VOR der Tasteneingabe -- erreicht wird er aber durch das
// `GOTO100` am Ende JEDER Aktion (Z. 250 und die Rueckspruenge aus Fallen,
// Sonderraum, SUCHEN, Menuetasten). Aus Spielersicht folgt er also der
// gerade ausgefuehrten Aktion, und genau dort steht er hier: erst die
// Aktion, dann Gift/Astral/Hunger/Nahrung, dann deren Meldungen unter der
// Aktionsmeldung.
//
// `poison_action` ist die Taste dieses Zuges (`U$` in Z. 100); `-1` steht
// fuer die Menuetasten und BENUTZE, die nie Gift wuerfeln.
//
// Laeuft nicht mehr, wenn der Zug den Charakter bereits getoetet hat
// (Z. 5225 `K=4:GOTO13000` verlaesst die Schleife) oder wenn er den Dungeon
// verlassen hat.
void DungeonTurnProcessor::_apply_turn_head(
    Ref<DungeonMapData> map_data, Ref<CharacterData> character, Ref<DungeonTurnResult> result, Int poison_action) {
    if (character == nullptr || result->is_dead || result->exited_to_overworld) {
        return;
    }
    // Z. 240 springt mit `GOTO1000` in den Kampf, nicht nach Z. 100. Der
    // Rundenkopf kommt erst hinter dem Kampf, ueber Z. 99 (Nr. 456).
    if (result->encounter != nullptr) {
        return;
    }
    // Ebenso die Gruft: Z. 5618 laeuft nach Z. 5620 weiter, nicht nach Z. 100
    // (Nr. 461).
    if (result->crypt_combat_active) {
        return;
    }
    _world_turn_processor->poison_tick_enabled = POISON_TICK_ACTIONS().has(poison_action) && !result->forgets_last_key;
    _world_turn_processor->hunger_damage_points = _hunger_damage_points(map_data);
    _world_turn_processor->astral_regeneration_denominator = ASTRAL_REGENERATION_DENOMINATOR;
    _world_turn_processor->hunger_chance_denominator = HUNGER_CHANCE_DENOMINATOR;
    Ref<WorldTurnResult> world_tick = _world_turn_processor->process_turn(character, NEUTRAL_TERRAIN_ID);
    result->poison_damage_applied = world_tick->poison_damage_applied;
    result->hunger_damage_applied = world_tick->hunger_damage_applied;
    result->turn_head_messages.append_array(world_tick->messages());
    _append_tick_sounds(world_tick, result);
    if (world_tick->is_dead) {
        result->is_dead = true;
        result->death_cause = world_tick->death_cause;
    }
}

Int DungeonTurnProcessor::_hunger_damage_points(Ref<DungeonMapData> map_data) {
    if (map_data == nullptr) {
        return HUNGER_DAMAGE_DEFAULT;
    }
    return to_int(HUNGER_DAMAGE_BY_DUNGEON().get(map_data->id, HUNGER_DAMAGE_DEFAULT));
}

// Ein Zug, der nur aus dem Rundenkopf besteht -- fuer die Tasten, die im
// Original ein Unterprogramm aufrufen und danach mit `GOTO100` zurueckkehren,
// ohne selbst eine Zugaktion zu sein: `E` (Fackel, Z. 137/812), `I`
// (Inventur, Z. 142), `Z` (Zauber, Z. 140) und jede unbekannte Taste
// (Z. 199 "WIE BITTE..?"). Sie ziehen im Original genauso eine Runde wie ein
// Schritt, wuerfeln aber kein Gift (`U$` ist nicht "@").
// Ebenfalls der Rundenkopf-only-Zug hinter einem Kampfausgang (Nr. 94b):
// `twnm`/`twnp` Z. 1830 (Flucht) und Z. 3200/3230 (Sieg) springen nach
// `99`, und Z. 99 faellt auf Z. 100 durch. `poison_action` traegt dort die
// letzte Kampftaste -- die kann `"@"` sein (Z. 1130 laesst sie in die
// Schleife, Z. 1200 antwortet "ERST KAEMPFEN!"), und dann wuerfelt Z. 100
// Gift wie nach jedem anderen Vorwaertsbefehl.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_idle_turn(
    Ref<DungeonMapData> map_data, Ref<CharacterData> character, Int poison_action) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    _apply_turn_head(map_data, character, result, poison_action);
    return result;
}

Ref<DungeonTurnResult> DungeonTurnProcessor::process_action(
    Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Int action, Ref<RandomNumberGenerator> rng,
    Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    if (map_data == nullptr || state == nullptr) {
        result->messages.append(MSG_UNKNOWN_COMMAND);
        return result;
    }
    Ref<DungeonLevelData> level = map_data->get_level(state->level_index);
    if (level == nullptr) {
        result->messages.append(MSG_UNKNOWN_COMMAND);
        return result;
    }
    switch (action) {
        case Action::MOVE_FORWARD: {
            if (_claw_gate_blocks(map_data, level, state)) {
                // G64 `twnm` Z. 210 `IFP=7488ANDJJ=.ANDA=3THENSYS5681:GOTO199`
                // (Abweichung Nr. 175). `JJ` setzt einzig die Drachenklaue
                // (Z. 5420); der Passierschein aus dem SUCHEN reicht nicht.
                // Die Meldung ist die der unbekannten Taste, NICHT die der
                // verschlossenen Tuer -- Z. 210 kommt vor Z. 214.
                result->messages.append(MSG_FORWARD);
                result->messages.append(MSG_UNKNOWN_COMMAND);
                result->blocked = true;
            } else if (_stands_on_locked_cell(level, state)) {
                // Z. 120 `IFU$="@"ANDPEEK(P)<>5GOTO210` -- auf der Tuerkachel
                // springt die Zeile NICHT, und keine andere faengt "@" ab:
                // die Eingabe faellt bis Z. 199 durch.
                result->messages.append(MSG_UNKNOWN_COMMAND);
            } else {
                result->messages.append(MSG_FORWARD);
                _process_move_forward(map_data, level, state, character, result, rng, quest_item_state, flag_state);
            }
            break;
        }
        case Action::TURN_LEFT: {
            if (_stands_on_locked_cell(level, state)) {
                // Z. 126 traegt dieselbe Bedingung `ANDPEEK(P)<>5`.
                result->messages.append(MSG_UNKNOWN_COMMAND);
            } else {
                result->messages.append(MSG_TURN_LEFT);
                DungeonMovementService::turn(state, DungeonRuntimeState::turn_left(state->facing));
                result->turned = true;
                _process_encounter_only(state, character, result, rng, map_data);
            }
            break;
        }
        case Action::TURN_RIGHT: {
            if (_stands_on_locked_cell(level, state)) {
                // Z. 124 traegt dieselbe Bedingung `ANDPEEK(P)<>5`.
                result->messages.append(MSG_UNKNOWN_COMMAND);
            } else {
                result->messages.append(MSG_TURN_RIGHT);
                DungeonMovementService::turn(state, DungeonRuntimeState::turn_right(state->facing));
                result->turned = true;
                _process_encounter_only(state, character, result, rng, map_data);
            }
            break;
        }
        case Action::TURN_ABOUT: {
            if (_stands_on_locked_cell(level, state)) {
                // Z. 121 `IFU$="/"ANDPEEK(P)=5GOTO5700` steht VOR Z. 122 --
                // auf der Tuerkachel ist die Kehrtwendetaste das Verlassen
                // des Raums und meldet deshalb NICHT "UMDREHEN".
                DungeonMovementService::leave_special_room(state);
                result->moved = true;
                // `twnm` nennt den Raum, `twnp` die Gruft (Nr. 462).
                result->messages.append_array(
                    map_data->id == KrolocCryptCombatService::DUNGEON_ID ? KrolocCryptCombatService::leave_messages()
                                                                         : MSG_LEAVE_ROOM_LINES());
            } else {
                result->messages.append(MSG_TURN_ABOUT);
                DungeonMovementService::turn(state, DungeonRuntimeState::turn_about(state->facing));
                result->turned = true;
                _process_encounter_only(state, character, result, rng, map_data);
            }
            break;
        }
        case Action::WAIT: {
            result->messages.append(MSG_WAIT);
            break;
        }
        case Action::CLIMB: {
            _process_climb(map_data, state, result);
            break;
        }
        case Action::SEARCH: {
            _process_search(map_data, level, state, character, result);
            break;
        }
        default: {
            result->messages.append(MSG_UNKNOWN_COMMAND);
            break;
        }
    }
    _apply_turn_head(map_data, character, result, action);
    return result;
}

// BENUTZE-Befehl (Original Zeile 5300-5420/5500-5552, siehe
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3 und
// dungeon_item_use_service.gd). Eigene Methode statt Action-Enum-Wert, da
// ein Vierbuchstaben-Wort statt eines diskreten Bewegungsbefehls
// verarbeitet wird -- der Rundenkopf laeuft trotzdem identisch mit, weil das
// Original nach JEDER Aktion (inkl. BENUTZE, Z. 144 `GOTO5300`) zur selben
// Schleifenspitze zurueckkehrt. Gift wuerfelt dabei nicht: `U$` ist "B".
Ref<DungeonTurnResult> DungeonTurnProcessor::process_use_item(
    Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<QuestItemState> quest_item_state,
    String keyword, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    // Nr. 179.2: `BENUTZE` steht schon auf der Cursorzeile (Z. 5300), das
    // Ergebnis beginnt in Z. 5340-5360 mit `SYS5681`. Gilt fuer JEDEN Ausgang
    // dieser Methode, deshalb vor den Null-Waechtern.
    result->first_message_at_cursor = false;
    if (map_data == nullptr || state == nullptr) {
        result->messages.append(MSG_UNKNOWN_COMMAND);
        return result;
    }
    Ref<DungeonLevelData> level = map_data->get_level(state->level_index);
    if (level == nullptr) {
        result->messages.append(MSG_UNKNOWN_COMMAND);
        return result;
    }
    bool had_shard_before = quest_item_state != nullptr && quest_item_state->has_quest_item(CRYSTAL_SHARD_ITEM);
    Dictionary use_colors;
    result->merge_messages(
        DungeonItemUseService::use_word(level, state, quest_item_state, keyword, result->sound_event_ids, character, use_colors),
        use_colors);
    if (quest_item_state != nullptr && !had_shard_before && quest_item_state->has_quest_item(CRYSTAL_SHARD_ITEM)) {
        result->item_granted = CRYSTAL_SHARD_ITEM;
        // Genau dieser Vorher/Nachher-Vergleich IST der Pfad durch
        // Z. 5510-5552: `_use_glass_flute()` vergibt den Splitter nur,
        // wenn alle vier Bedingungen der Zeilen 5500/5505 halten, und
        // dieselben Zeilen tragen die Szene. Deshalb kein zweiter Kanal
        // aus dem Service -- er koennte von diesem hier abweichen.
        result->crystal_shard_sequence = true;
    }
    _apply_turn_head(map_data, character, result);
    return result;
}

// G64 `twnm` Z. 210 (Abweichung Nr. 175): der Schritt durch die
// Schatzkammertuer verlangt den Passierschein der DRACHENKLAUE, nicht
// irgendeinen.
//
// Der Unterschied ist kein Feinschliff. `T` entsteht an DREI Stellen, und
// eine davon ist das SUCHEN vor der magischen Tuer (Z. 6204). Z. 6206
// bricht dort mit `IFRS<6GOTO100` ab -- BEVOR Z. 6220 den Schein wieder
// loeschen kann. In der Referenzauflage kommt also, wer OHNE magische
// Ruestung sucht, mit dem naechsten Schritt in die Schatzkammer: ganz ohne
// Drachenklaue, an der halben Questkette vorbei. Der Port hat das
// nachgebildet.
//
// Nur die Schatzhoehle. Die Gruft des Grafen Kroloc kennt `JJ` nicht
// (`twnp` hat weder Z. 5420 noch die Pruefung in Z. 210) -- dort oeffnet
// das Suchen die Tuer weiterhin selbst.
bool DungeonTurnProcessor::_claw_gate_blocks(Ref<DungeonMapData> map_data, Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state) {
    if (map_data == nullptr || map_data->id == KrolocCryptCombatService::DUNGEON_ID) {
        return false;
    }
    if (level == nullptr || state == nullptr || state->door_pass_from_claw) {
        return false;
    }
    Int target_row = state->row + DungeonRuntimeState::row_offset(state->facing);
    Int target_col = state->col + DungeonRuntimeState::col_offset(state->facing);
    return level->get_tile_code(target_row, target_col) == DungeonCellData::LOCKED;
}

// Steht der Spieler auf der Tuerkachel (Tile 5)? Z. 120/124/126 haengen
// alle drei an `PEEK(P)<>5`, und keine spaetere Zeile faengt die drei
// Tasten ab -- sie fallen bis Z. 199 durch. Nur die Kehrtwendetaste hat
// dort eine eigene Bedeutung (Z. 121: den Raum verlassen).
bool DungeonTurnProcessor::_stands_on_locked_cell(Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state) {
    if (level == nullptr || state == nullptr) {
        return false;
    }
    return level->get_tile_code(state->row, state->col) == DungeonCellData::LOCKED;
}

void DungeonTurnProcessor::_process_move_forward(
    Ref<DungeonMapData> map_data, Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character,
    Ref<DungeonTurnResult> result, Ref<RandomNumberGenerator> rng, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state) {
    Ref<DungeonMoveResult> move = DungeonMovementService::try_move_forward(level, state);
    if (move->outcome != DungeonMoveResult::MOVED) {
        result->blocked = true;
        result->messages.append_array(move->message_lines);
        // Z. 212 klingt ("RUMMS!"), Z. 214/216 nicht -- die verschlossene Tuer
        // kehrt stumm zur Hauptschleife zurueck.
        if (move->outcome == DungeonMoveResult::BLOCKED_WALL) {
            result->sound_event_ids.append(DungeonMovementService::SOUND_BUMP_INTO_WALL);
        }
        return;
    }
    result->moved = true;
    // Z. 220: `P=J:GOSUB30000` -- der Schritt klingt, BEVOR die Zeile prueft,
    // ob genau er das Licht aufgebraucht hat.
    result->sound_event_ids.append(DungeonMovementService::SOUND_STEP);
    String light_message = DungeonLightService::consume_step(state);
    if (light_message != ""_s) {
        result->light_extinguished_message = light_message;
        result->messages.append(light_message);
    }
    if (level->get_tile_code(state->row, state->col) == DungeonCellData::LOCKED) {
        // Original Zeile 225 (`IFPEEK(P)=5GOTO5600`) springt beim Betreten
        // der Tile-5-Zelle direkt zum Raumtext und ueberspringt dabei
        // Fallen-/Begegnungscheck (Zeile 230/240) fuer diesen Schritt
        // vollstaendig -- kein GOTO100 dazwischen. Nachgebildet durch
        // fruehes Return statt der sonst folgenden Faellen-/Begegnungspruefung.
        _enter_special_room(map_data, character, result, quest_item_state, flag_state);
        return;
    }
    Int trap_denominator = map_data != nullptr ? map_data->trap_chance_denominator : DungeonTrapData::TRAP_CHANCE_DENOMINATOR;
    if (character != nullptr && DungeonTrapData::should_trigger(rng, trap_denominator)) {
        double trap_divisor = map_data != nullptr ? map_data->trap_type_level_divisor : DungeonTrapData::TYPE_LEVEL_DIVISOR;
        // `has_light` ist das `F` aus Zeile 5231 -- und weil Zeile 222 den
        // Zaehler VOR dem Fallencheck herunterzaehlt, wird hier bewusst der
        // Stand NACH consume_step() oben abgefragt.
        Ref<DungeonTrapResult> trap =
            DungeonTrapData::roll(character, state->level_index + 1, rng, DungeonLightService::is_lit(state), trap_divisor);
        if (trap->trap_type != DungeonTrapResult::Type::NONE) {
            result->trap_result = trap;
            for (Int index = 0, index_end = trap->messages.size(); index < index_end; ++index) {
                result->message_color_indices.set(result->messages.size(), trap->message_colors[index]);
                result->messages.append(trap->messages[index]);
            }
            _stage_trap_strikes(trap, result);
            if (trap->blank_line_after) {
                result->messages.append(""_s);
            }
            _apply_trap_effects(trap, state, character, result);
            // Z. 3230, 5224 und 5264 `GOSUB10000`.
            result->forgets_last_key = trap->gold_found > 0 || trap->damage > 0 || trap->astral_lost > 0;
            if (result->is_dead) {
                return;
            }
            // Original Zeile 5210-5292: JEDER Fallenzweig endet auf `GOTO100`
            // (der Goldfund ueber Zeile 3220/3230 auf `GOTO99`). Der
            // Begegnungswurf der Zeile 240 wird danach nicht mehr erreicht --
            // nur der Fall "kein Fallenereignis" (Zeile 5200 `GOTO240`) laeuft
            // dorthin weiter, und der kommt hier gar nicht erst in diesen Zweig.
            return;
        }
    }
    _process_encounter_only(state, character, result, rng, map_data);
}

void DungeonTurnProcessor::_enter_special_room(
    Ref<DungeonMapData> map_data, Ref<CharacterData> character, Ref<DungeonTurnResult> result, Ref<QuestItemState> quest_item_state,
    Ref<GameFlagState> flag_state) {
    result->entered_special_room = true;
    if (map_data != nullptr && map_data->id == KrolocCryptCombatService::DUNGEON_ID) {
        _process_kroloc_crypt_entry(result, flag_state);
    } else {
        _process_treasure_room_entry(character, result, quest_item_state, flag_state);
    }
}

// Nr. 394: ein geladener Spielstand steht schon auf der Kachel 5. Das Original
// kann im Verlies nicht speichern; der Port wiederholt deshalb Z. 5600 ff.,
// als waere der Raum gerade betreten worden -- ohne Schritt und ohne
// Lichtverbrauch. Sonst staende der Spieler in der Gruft, ohne dass der Graf
// angreift. `null`, wenn der Spieler nicht in einem solchen Raum steht.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_special_room_resume(
    Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<QuestItemState> quest_item_state,
    Ref<GameFlagState> flag_state) {
    Ref<DungeonLevelData> level = map_data != nullptr ? map_data->get_level(state->level_index) : Ref<DungeonLevelData>(nullptr);
    if (level == nullptr || !_stands_on_locked_cell(level, state)) {
        return nullptr;
    }
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    _enter_special_room(map_data, character, result, quest_item_state, flag_state);
    return result;
}

// Original Zeile 5610-5619: Betreten der Gruft-Zelle. Der Raumtext steht VOR
// der Pruefung in Z. 5612 und erscheint deshalb immer (Nr. 376); ist der Graf
// besiegt, folgt nur keine Kampfschleife. Sonst startet die Kampfschleife (siehe
// process_crypt_attack()/process_crypt_spell()/process_crypt_use_item()/
// process_crypt_flee(), vom Aufrufer anhand `result.crypt_combat_active`
// erkannt).
void DungeonTurnProcessor::_process_kroloc_crypt_entry(Ref<DungeonTurnResult> result, Ref<GameFlagState> flag_state) {
    if (KrolocCryptCombatService::has_defeated(flag_state)) {
        result->messages.append_array(KrolocCryptCombatService::enter_messages(flag_state));
        return;
    }
    // Nr. 324: Z. 5614 wartet nach `KROLOC!` auf eine Taste -- dieselbe
    // Wartemarke auf Spalte 15 wie im Schatzlager (Nr. 242.3).
    Int start = result->messages.size();
    result->messages.append_array(KrolocCryptCombatService::enter_messages(flag_state, result->sound_steps));
    result->key_pause_before_message.append(start + KrolocCryptCombatService::ENTER_KEY_PAUSE_INDEX);
    result->crypt_combat_active = true;
}

// Angriff waehrend der Grafenkampfschleife (Original Taste "A", Zeile
// 5640-5642) -- schlaegt nie durch, danach greift der Graf automatisch an
// (Zeile 5631-5637), ausser der Spieler ist bereits gestorben.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_attack(
    Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    result->crypt_combat_active = true;
    Dictionary attack_colors;
    result->merge_messages(
        KrolocCryptCombatService::resolve_player_attack(character, rng, result->sound_steps, attack_colors), attack_colors);
    _apply_count_counterattack(result, character, rng);
    return result;
}

// Zauberspruch waehrend der Grafenkampfschleife (Original Taste "Z", Zeile
// 5644-5645) -- wirkt nie, ebenfalls gefolgt vom Grafenangriff.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_spell(
    Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    result->crypt_combat_active = true;
    Dictionary spell_colors;
    result->merge_messages(KrolocCryptCombatService::resolve_player_spell(result->sound_steps, spell_colors), spell_colors);
    _apply_count_counterattack(result, character, rng);
    return result;
}

// BENUTZE waehrend der Grafenkampfschleife (Original Taste "B", Zeile
// 5300-5385) -- einziger Sieg-Pfad. Bei Fehlschlag (falsches Wort/kein
// Eichendolch) greift der Graf danach ebenfalls an (Original: beide
// Fehlerzweige springen zu 5631); bei Sieg endet der Kampf sofort ohne
// Gegenangriff (Original springt direkt zu Zeile 100).
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_use_item(
    Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state,
    String keyword, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    // Nr. 179.2: wie process_use_item -- Z. 5624 springt nach 5300, das
    // Aktionswort ist beim Ergebnis laengst gedruckt.
    result->first_message_at_cursor = false;
    Dictionary outcome = KrolocCryptCombatService::resolve_use_word(keyword, quest_item_state, flag_state);
    result->messages.append_array(outcome.get("messages"_s, Array()).to<Array>());
    for (Variant event_id : each<Variant>(outcome.get("sound_event_ids"_s, Array()))) {
        result->sound_event_ids.append(to_string(event_id));
    }
    if (truthy(outcome.get("victory"_s, false))) {
        // Nr. 325: Z. 5382 wartet vor `GRAF KROLOC / IST TOT!` auf eine Taste.
        result->key_pause_before_message.append(KrolocCryptCombatService::KILL_KEY_PAUSE_INDEX);
        // Z. 5384 `SYS5681:PRINT"{9F}GRAF KROLOC"` -- cyan (gemessen).
        result->message_color_indices.set(KrolocCryptCombatService::KILL_KEY_PAUSE_INDEX, DungeonTurnResult::COLOR_CYAN);
        result->crypt_combat_active = false;
        result->crypt_combat_ended = true;
        result->crypt_combat_victory = true;
        return result;
    }
    // Nr. 473: Z. 5360/5370 `{96}` -- beide Absagen sind hellrot.
    for (Int index = 0, index_end = result->messages.size(); index < index_end; ++index) {
        result->message_color_indices.set(index, DungeonTurnResult::COLOR_LIGHT_RED);
    }
    result->crypt_combat_active = true;
    _apply_count_counterattack(result, character, rng);
    return result;
}

// Waffenwechsel waehrend der Grafenkampfschleife (Original Taste "W", Zeile
// 5627 `GOSUB3000:GOTO5631`). Das Unterprogramm druckt seine eigenen
// Meldungen im Controller; hier bleibt nur der Gegenangriff, der im Original
// jeder Aktion folgt.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_counterattack_only(
    Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    // Nr. 179.2: Z. 5627/5628 kehren mit `GOTO5631` zurueck, und Z. 5631
    // beginnt mit `SYS5681` -- der Gegenangriff steht auf einer neuen Zeile,
    // unter den Zeilen, die das Untermenue selbst gedruckt hat.
    result->first_message_at_cursor = false;
    result->crypt_combat_active = true;
    _apply_count_counterattack(result, character, rng);
    return result;
}

// Leertaste waehrend der Grafenkampfschleife (Original Zeile 5622
// `IFU$=" "THENZ=666:U$=""`). Die geleerte Eingabe faellt durch alle
// Tastenzweige bis Z. 5629 `IFU$=""GOTO5621`, wo der hochgesetzte Zaehler
// sofort die Schwelle reisst: "WARTEN..." und danach der Grafenangriff.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_wait(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    result->crypt_combat_active = true;
    result->messages.append(KrolocCryptCombatService::MSG_WAIT);
    _apply_count_counterattack(result, character, rng);
    return result;
}

// Unbekannte Taste waehrend der Grafenkampfschleife (Original Zeile 5630).
// Die Zeile hat kein Sprungziel und laeuft in Z. 5631 weiter -- eine
// unbekannte Taste kostet den Spieler hier also einen Grafenangriff, anders
// als in der Erkundungsschleife (Z. 199 `GOTO100`), wo sie nur einen Zug
// kostet.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_unknown_command(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    result->crypt_combat_active = true;
    result->messages.append(KrolocCryptCombatService::MSG_UNKNOWN_COMMAND);
    _apply_count_counterattack(result, character, rng);
    return result;
}

// Flucht aus der Gruft (Original Taste "/", Zeile 5700) -- jederzeit
// moeglich, kein Fluchtabzug, kein Grafenangriff mehr in diesem Zug.
Ref<DungeonTurnResult> DungeonTurnProcessor::process_crypt_flee(Ref<DungeonRuntimeState> state) {
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    last_result = result;
    result->messages.append_array(KrolocCryptCombatService::leave_messages());
    DungeonMovementService::leave_special_room(state);
    result->moved = true;
    result->crypt_combat_active = false;
    result->crypt_combat_ended = true;
    return result;
}

void DungeonTurnProcessor::_apply_count_counterattack(
    Ref<DungeonTurnResult> result, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Dictionary outcome = KrolocCryptCombatService::resolve_count_attack(character, rng);
    result->messages.append_array(outcome.get("messages"_s, Array()).to<Array>());
    for (Variant step : each<Variant>(outcome.get("sound_steps"_s, Array()))) {
        result->sound_steps.append(step.to<Dictionary>());
    }
    if (truthy(outcome.get("is_dead"_s, false))) {
        result->is_dead = true;
        result->death_cause = DeathCauseData::Cause::MONSTER;
        result->crypt_combat_active = false;
    }
}

// Original Zeile 5610-5626 (siehe
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3, Punkte
// 4-6): Betreten der Tile-5-Zelle in Gewoelbe 9. Der Eintrittssatz (Z.
// 5610/5611) steht VOR der Pruefung in Z. 5612 und erscheint immer (Nr. 376);
// ist der Splitter genommen, entfaellt nur der Rest. Der 500-Gold-Fund ist unabhaengig
// davon strikt einmalig (Flag original_49357_treasure_room_gold_found).
void DungeonTurnProcessor::_process_treasure_room_entry(
    Ref<CharacterData> character, Ref<DungeonTurnResult> result, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state) {
    // Nr. 400: der Schrittklang (Z. 220) liegt vor dem Raumtext.
    result->stages.append(DungeonTurnResult::make_stage(result->messages.size(), result->sound_event_ids.size()));
    result->messages.append(MSG_TREASURE_ROOM_ENTER);
    if (quest_item_state != nullptr && quest_item_state->has_quest_item(CRYSTAL_SHARD_ITEM)) {
        return;
    }
    // Z. 5614: die Pause steht VOR der Goldmeldung, und Z. 5613
    // (`IFPEEK(49357)GOTO5618`) springt an ihr vorbei, sobald das Gold
    // geholt ist. Sie haengt also am Goldzweig, nicht am Raumtext
    // (Nr. 242.3).
    if (flag_state != nullptr && !flag_state->has_flag(TREASURE_ROOM_GOLD_FLAG)) {
        flag_state->set_flag(TREASURE_ROOM_GOLD_FLAG, true);
        // Z. 5616 `IFGP>5E4THENGP=5E4` (Nr. 376).
        if (character != nullptr) {
            GoldService::add_gold(character, TREASURE_ROOM_GOLD_AMOUNT);
        }
        result->gold_found += TREASURE_ROOM_GOLD_AMOUNT;
        result->forgets_last_key = true;  // Z. 5617 `GOSUB10000`
        result->key_pause_before_message.append(result->messages.size());
        result->messages.append(MSG_TREASURE_ROOM_GOLD);
        // Z. 5615: `FORI=1TO50:GOSUB30052:NEXT` -- der Goldfund des
        // Schatzlagers klingt FUENFZIGMAL, jeder Anschlag mit neu
        // gewuerfelter Tonhoehe. Als Klangfolge, sonst bliebe einer uebrig.
        for (Int repeat = 0; repeat < TREASURE_ROOM_GOLD_SOUND_REPEATS; ++repeat) {
            result->sound_event_ids.append(SOUND_TREASURE_ROOM_GOLD);
        }
        result->stages.append(DungeonTurnResult::make_stage(result->messages.size(), TREASURE_ROOM_GOLD_SOUND_REPEATS));
    }
    // Nr. 325: Z. 5618 `SYS5681:SYS5681:PRINT"{9F}DANN BEMERKST DU"` -- eine
    // Leerzeile, auch auf dem Weg ueber Z. 5613 (Gold schon geholt).
    result->messages.append(BLANK_LINE);
    result->messages.append(MSG_TREASURE_ROOM_SHARD_HINT_1);
    // Z. 5621 zeichnet den Splitter an der Decke, BEVOR sie den Satz "ES IST
    // DER KRISTALLSPLITTER" druckt -- der Text zeigt auf ein Bild, das der
    // Port bis 2026-09-01 nicht hatte (Nr. 242).
    result->crystal_shard_on_ceiling = true;
    // Z. 5620: die zweite Pause, anders als die erste ohne jeden Vorbehalt
    // (Nr. 242.3).
    // Nr. 325: Z. 5620 endet auf `SYS5681`, Z. 5621 setzt nach dem Bild ein
    // zweites davor -- die geraeumte Marke und eine Leerzeile, wie beim
    // Eintritt in die Gruft (Nr. 324, gemessen).
    result->key_pause_before_message.append(result->messages.size());
    result->messages.append(BLANK_LINE);
    result->messages.append(MSG_TREASURE_ROOM_SHARD_HINT_2);
}

// Nr. 400: Gold, Saeure und Magisches Feld schlagen in einer Schleife an und
// halten das Spiel so lange fest; die Schadenszeile der Saeure (Z. 5222)
// kommt erst dahinter. Der Schrittklang (Z. 220) liegt vor allen dreien.
void DungeonTurnProcessor::_stage_trap_strikes(Ref<DungeonTrapResult> trap, Ref<DungeonTurnResult> result) {
    if (trap->evaded || !DungeonTrapData::STRIKE_REPEATED_TYPES().has(trap->trap_type)) {
        return;
    }
    Int before = result->messages.size() - (trap->damage > 0 ? 1 : 0);
    result->stages.append(DungeonTurnResult::make_stage(before, result->sound_event_ids.size(), -1, true));
}

void DungeonTurnProcessor::_apply_trap_effects(
    Ref<DungeonTrapResult> trap, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<DungeonTurnResult> result) {
    if (trap->trap_type == DungeonTrapResult::Type::TREASURE) {
        // Abweichung Nr. 196: Z. 5208 springt nach Z. 3220
        // (`GP=GP+G:IFGP>5E4THENGP=5E4`) -- der Fallenfund ist gedeckelt.
        // Hier stand eine ungedeckelte Addition. Die MELDUNG nennt weiter
        // den vollen gewuerfelten Betrag: Z. 5206 druckt `G`, bevor Z. 3220
        // ueberhaupt erreicht wird.
        GoldService::add_gold(character, trap->gold_found);
        result->gold_found = trap->gold_found;
        return;
    }
    if (trap->light_extinguished) {
        state->light_remaining = 0;
    }
    if (trap->damage > 0) {
        character->vitality = maxi(character->vitality - trap->damage, 0);
    }
    if (trap->poison_added > 0) {
        // Z. 3404 `IFJ>9THENJ=9`. Bei der Nadelfalle laeuft das Original
        // zweimal durch (+1 in Z. 5282, +1 in 3404) -- das Endergebnis ist
        // dasselbe wie eine gedeckelte Addition um 2.
        character->poison_level = clampi(character->poison_level + trap->poison_added, 0, DungeonTrapData::POISON_LEVEL_MAX);
    }
    if (trap->astral_lost > 0) {
        character->astral_energy = maxi(character->astral_energy - trap->astral_lost, 0);
    }
    if (character->vitality <= 0) {
        result->is_dead = true;
        result->death_cause = TRAP_DEATH_CAUSE;
    }
}

void DungeonTurnProcessor::_process_encounter_only(
    Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<DungeonTurnResult> result, Ref<RandomNumberGenerator> rng,
    Ref<DungeonMapData> map_data) {
    if (character == nullptr || result->is_dead) {
        return;
    }
    Int encounter_denominator =
        map_data != nullptr ? map_data->encounter_chance_denominator : DungeonEncounterService::ENCOUNTER_CHANCE_DENOMINATOR;
    if (!DungeonEncounterService::should_trigger(rng, encounter_denominator)) {
        return;
    }
    Int level_divisor = map_data != nullptr ? map_data->encounter_level_divisor : DungeonEncounterService::ENCOUNTER_LEVEL_DIVISOR;
    Vector2i placeholder_position = Vector2i(state->col, state->row);
    Ref<WorldEncounterData> encounter =
        DungeonEncounterService::build_encounter(state->level_index + 1, character, placeholder_position, rng, level_divisor);
    if (encounter != nullptr) {
        result->encounter = encounter;
    }
}

void DungeonTurnProcessor::_process_climb(Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<DungeonTurnResult> result) {
    Ref<DungeonTransitionService> transition = make<DungeonTransitionService>();
    String outcome = transition->try_climb(map_data, state);
    Int offset = result->messages.size();
    result->messages.append_array(transition->last_messages);
    // Z. 910 setzt `{9E}`, erst Z. 930 stellt mit `{05}` Weiss wieder her:
    // alles hinter dem Aktionswort ist gelb (Nr. 375). Die Absage Z. 900
    // bringt ihr eigenes `{96}` mit.
    if (outcome != DungeonTransitionService::RESULT_NOT_A_LADDER) {
        for (Int index = offset + 1, index_end = result->messages.size(); index < index_end; ++index) {
            result->message_color_indices.set(index, DungeonTurnResult::COLOR_YELLOW);
        }
    }
    if (outcome == DungeonTransitionService::RESULT_EXITED) {
        result->exited_to_overworld = true;
    } else if (outcome == DungeonTransitionService::RESULT_MOVED) {
        result->moved = true;
    }
}

void DungeonTurnProcessor::_process_search(
    Ref<DungeonMapData> map_data, Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character,
    Ref<DungeonTurnResult> result) {
    bool has_light = DungeonLightService::is_lit(state);
    String dungeon_id = map_data != nullptr ? map_data->id : ""_s;
    Dictionary search_colors;
    TypedArray<Int> search_pauses;
    TypedArray<Dictionary> search_stages;
    Int offset = result->messages.size();
    result->merge_messages(
        DungeonDoorService::search(
            level, state, character, has_light, dungeon_id, result->sound_event_ids, search_colors, search_pauses, search_stages),
        search_colors);
    // Nr. 325: die Wartemarke der Tuerreaktion (Z. 6230).
    for (Dictionary stage : search_stages) {
        stage.set("before_message"_s, offset + to_int(stage["before_message"_s]));
        result->stages.append(stage);
    }
    for (Int index : search_pauses) {
        result->key_pause_before_message.append(offset + index);
    }
    // Z. 6000 haengt fuenf Punkte an das Wort "SUCHEN" -- der Controller malt
    // sie einzeln mit der gemessenen Wartezeit dazwischen (Nr. 239).
    result->search_dot_count = DungeonDoorService::SEARCH_DOT_COUNT;
}

static const ClassBinder<DungeonTurnProcessor> binder_DungeonTurnProcessor(
    "DungeonTurnProcessor", "res://scripts/dungeon3d/dungeon_turn_processor.gd", [](ClassInfo& c) {
        c.constant("MSG_UNKNOWN_COMMAND", [] { return Variant(DungeonTurnProcessor::MSG_UNKNOWN_COMMAND); });
        c.constant("MSG_WAIT", [] { return Variant(DungeonTurnProcessor::MSG_WAIT); });
        c.constant("MSG_FORWARD", [] { return Variant(DungeonTurnProcessor::MSG_FORWARD); });
        c.constant("MSG_TURN_LEFT", [] { return Variant(DungeonTurnProcessor::MSG_TURN_LEFT); });
        c.constant("MSG_TURN_RIGHT", [] { return Variant(DungeonTurnProcessor::MSG_TURN_RIGHT); });
        c.constant("MSG_TURN_ABOUT", [] { return Variant(DungeonTurnProcessor::MSG_TURN_ABOUT); });
        c.constant("MSG_TREASURE_ROOM_ENTER", [] { return Variant(DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER); });
        c.constant("MSG_TREASURE_ROOM_GOLD", [] { return Variant(DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD); });
        c.constant("MSG_TREASURE_ROOM_SHARD_HINT_1", [] { return Variant(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_1); });
        c.constant("MSG_TREASURE_ROOM_SHARD_HINT_2", [] { return Variant(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_2); });
        c.constant("MSG_LEAVE_ROOM_LINES", [] { return Variant(DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES()); });
        c.field("last_result", &DungeonTurnProcessor::last_result);
        c.field("_world_turn_processor", &DungeonTurnProcessor::_world_turn_processor);
        c.method("turn_count", &DungeonTurnProcessor::turn_count);
        c.method("process_action", &DungeonTurnProcessor::process_action, [] { return array({nullptr, nullptr}); });
    });

}  // namespace ddd
