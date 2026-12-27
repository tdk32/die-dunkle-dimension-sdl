#include "game/dragon_lair/dragon_lair_controller.h"

#include "game/audio/dragon_lair_melody_renderer.h"
#include "game/audio/original_audio_controller.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/core/keyboard_layout.h"
#include "game/death/death_cause_data.h"
#include "game/dragon_lair/dragon_lair_combat_service.h"
#include "game/dragon_lair/dragon_lair_encounter_state.h"
#include "game/dragon_lair/dragon_lair_movement_service.h"
#include "game/dragon_lair/dragon_lair_scene_view.h"
#include "game/dragon_lair/sheila_rescue_sequence.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/items/equipment_catalog.h"
#include "game/kings/king_dragon_claw_reward_service.h"
#include "game/progression/progression_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/turns/round_timer_result.h"
#include "game/turns/round_timer_state.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

const Dictionary& DragonLairController::Phase::dictionary() {
    static const Dictionary value = dict(
        {{"INTRO"_s, INTRO},
         {"NARRATION"_s, NARRATION},
         {"ARMOR_REJECTED"_s, ARMOR_REJECTED},
         {"EXPLORATION"_s, EXPLORATION},
         {"VICTORY_SEQUENCE"_s, VICTORY_SEQUENCE},
         {"DONE"_s, DONE}});
    return value;
}

DragonLairController::DragonLairController() {
    _rng = make<RandomNumberGenerator>();
    _state = make<DragonLairEncounterState>();
    _round_timer = make<RoundTimerService>(IDLE_WAIT_SECONDS);
}

const TypedArray<String>& DragonLairController::MSG_ALREADY_DONE_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"HIER GIBT ES FÜR"_s, "DICH NICHTS MEHR"_s, "ZU TUN. AUSSER-"_s, "DEM STINKT DER"_s, "KADAVER DES"_s, "RIESENLINDWURMS"_s,
         "ENTSETZLICH."_s, "EILIG GEHST DU"_s, "WIEDER HINAUS."_s});
    return value;
}

const Array& DragonLairController::MSG_INTRO_BLOCKS() {
    static const Array value = array_of<TypedArray<String>>(
        {array_of<String>({"DU BETRITTST DIE"_s, "HÖHLE DES FÜRCH-"_s, "TERLICHEN RIE-"_s, "SENLINDWURMS."_s}),
         array_of<String>(
             {"DAS SCHRECKLICHE"_s, "UNGEHEUER BE-"_s, "WACHT DIE PRIN-"_s, "ZESSIN, DIE"_s, "ZWISCHEN ZWEI"_s, "PFOSTEN ANGEKET-"_s,
              "TET IST."_s}),
         array_of<String>(
             {"SIE BLICKT DIR"_s, "ENTGEGEN, RÜT-"_s, "TELT AN IHREN"_s, "KETTEN UND RUFT"_s, "FLEHEND:"_s, "\"BITTE HILF MIR."_s,
              "TÖTE DEN DRACHEN"_s, "UND RETTE MICH!\""_s}),
         array_of<String>({"DER RIESENLIND-"_s, "WURM HEBT SEINE"_s, "DREI KÖPFE UND"_s, "FAUCHT DICH BÖSE"_s, "AN..."_s})});
    return value;
}

const Array& DragonLairController::MSG_ARMOR_REJECTED_BLOCKS() {
    static const Array value = array_of<TypedArray<String>>(
        {array_of<String>(
             {"MIT DEM FEUER-"_s, "ATEM DES DRACHEN"_s, "SCHLÄGT DIR EINE"_s, "UNGEHEURE HITZE"_s, "ENTGEGEN, DIE"_s, "DIR DEINE KLEI-"_s,
              "DUNG, DEINE HAUT"_s, "UND DEINE HAARE"_s, "VERSENGT."_s}),
         array_of<String>(
             {"DIE RÜSTUNG, DIE"_s, "DU TRÄGST, KANN"_s, "DICH NICHT DAGE-"_s, "GEN SCHÜTZEN. DU"_s, "WIRST WIEDER"_s,
              "ZURÜCKGETRIEBEN."_s})});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_WEAPON_HINT_BASE_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DER DRACHE BE-"_s, "NUTZT IM KAMPF"_s, "NUR SEINE FLAM-"_s, "MEN. DEINE MAGI-"_s, "SCHE RÜSTUNG"_s, "SCHÜTZT DICH NUR"_s,
         "LEIDLICH."_s});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_WEAPON_HINT_READY_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"FASST DEN GRIFF"_s, "DEINER SCHWINGE"_s, "FEST MIT BEIDEN"_s, "HÄNDEN..."_s});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_FLEE_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"-- DU FLIEHST --"_s, "FÜR DEINE"_s, "FEIGHEIT WERDEN"_s, "DIR %d PUNKTE"_s % FLEE_EXPERIENCE_PENALTY, "ABGEZOGEN!"_s});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_VICTORY_TITLE_LINES() {
    static const TypedArray<String> value = array_of<String>({" --- SIEG! ---"_s, "DER DRACHE IST"_s, "GETÖTET!"_s});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_VICTORY_XP_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU ERHÄLST"_s, "%d PUNKTE."_s % VICTORY_EXPERIENCE_REWARD});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_WEAPON_EQUIP_READY_LINES() {
    static const TypedArray<String> value = array_of<String>({"ZAUBERSCHWINGE"_s, "BEREIT!"_s});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_WEAPON_EQUIP_NOT_OWNED_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"DIE EINZIGE"_s, "WAFFE, DIE DIR"_s, "JETZT HELFEN"_s, "KÖNNTE, HAST DU"_s, "NOCH NICHT!"_s});
    return value;
}

const TypedArray<String>& DragonLairController::MSG_SPELL_ABSORBED_LINES() {
    static const TypedArray<String> value = array_of<String>({"DIE MAGIE DES"_s, "RIESENLINDWURMS"_s, "ABSORBIERT JEDEN"_s, "ZAUBER!"_s});
    return value;
}

const Dictionary& DragonLairController::DIRECTION_NAMES() {
    static const Dictionary value = dict(
        {{DragonLairMovementService::Direction::NORTH, "NORDEN"_s},
         {DragonLairMovementService::Direction::SOUTH, "SÜDEN"_s},
         {DragonLairMovementService::Direction::WEST, "WESTEN"_s},
         {DragonLairMovementService::Direction::EAST, "OSTEN"_s}});
    return value;
}

void DragonLairController::_ready() {
    _ingame_screen = cast<IngameScreen>(get_node_or_null("IngameScreen"_s));
    if (Engine::is_editor_hint()) {
        return;
    }
    _build_scene_view();
    _rng->randomize();
    _start();
    _round_timer->start();
}

// Haengt die pixelgenaue Originalgrafik (siehe DragonLairSceneView-
// Klassendoku) in dieselbe Kartenbox ein, die jeder andere Ort verwendet.
// Ersetzt die bisherige reine Textmeldung ohne Hintergrundgrafik.
void DragonLairController::_build_scene_view() {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<Node2D> container = _ingame_screen->get_game_viewport_container();
    if (container == nullptr) {
        return;
    }
    _scene_view = make<DragonLairSceneView>();
    container->add_child(_scene_view);
}

Ref<RoundTimerService> DragonLairController::get_round_timer() {
    return _round_timer;
}

// Wie in FireCastleController/SkullKeepController steht hier nur der
// Editor-Hint-Schutz; die Logik liegt in _advance_round_timer(), damit
// Tests sie ohne echten Engine-Frame aufrufen koennen.
void DragonLairController::_process(double delta) {
    if (Engine::is_editor_hint()) {
        return;
    }
    _advance_round_timer(delta);
}

// Der Zaehler laeuft NUR in der Erkundungsschleife. Die Ankunftsdemo
// (Z. 5300-5350) und die Rettungssequenz haben eigene Wartepunkte
// (`GOSUB900`: `POKE198,0:WAIT198,1`), die ohne Zaehler auf eine Taste
// warten -- dort laeuft `Z` nicht.
void DragonLairController::_advance_round_timer(double delta) {
    bool counting = !_is_transitioning && _phase == Phase::EXPLORATION;
    if (!counting) {
        _round_timer->pause(WAIT_PAUSE_MODAL);
        return;
    }
    if (_round_timer->pause_reasons.has(WAIT_PAUSE_MODAL)) {
        _round_timer->resume(WAIT_PAUSE_MODAL);
        _round_timer->reset(WAIT_ORIGIN_RESUMED_FROM_MODAL);
        return;
    }
    _round_timer->duration_seconds = IDLE_WAIT_SECONDS;
    if (_round_timer->state == RoundTimerState::State::IDLE) {
        _round_timer->start();
        return;
    }
    Ref<RoundTimerResult> result = _round_timer->advance(delta);
    if (!result->auto_wait_requested) {
        return;
    }
    _round_timer->acknowledge_auto_wait();
    _wait_turn();
    _round_timer->reset(WAIT_ORIGIN_IDLE_TIMER);
}

// Nur fuer Tests: das Meldungsfenster der Szene.
Ref<IngameScreen> DragonLairController::get_ingame_screen() {
    return _ingame_screen;
}

Int DragonLairController::get_phase() {
    return _phase;
}

Ref<DragonLairEncounterState> DragonLairController::get_state() {
    return _state;
}

// Oeffentlich testbar (bewusst KEIN SceneTree-Timer -- siehe
// _display_current_sheila_step() vs. _present_sheila_step()): treibt die
// Sheila-Sequenz um genau einen Schritt voran, unabhaengig vom
// ANIMATION/TEXT-Unterschied (siehe SheilaRescueSequence). Loest keinen
// echten Auto-Advance-Timer aus, damit Tests deterministisch bleiben.
void DragonLairController::advance_sheila_sequence_for_test() {
    if (_sheila_sequence == nullptr) {
        return;
    }
    _sheila_sequence->advance();
    _display_current_sheila_step();
}

void DragonLairController::_start() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    _bind_status_panel(game_state);
    // Nr. 402: `twnn` druckt vor Z. 100 keinen Cursor; das "▶" des leeren
    // Fensters stand bis dahin ueber "DU BETRITTST DIE".
    if (_ingame_screen != nullptr) {
        _ingame_screen->clear_start_cursor();
    }
    // Z. 20 `Y=10:X=5` steht vor der Ankunftsdemo: die Figur wartet waehrend
    // der ganzen Erzaehlung am Eingang (Abweichung Nr. 374).
    if (_scene_view != nullptr) {
        _scene_view->update_player_position(_state->column, _state->row);
    }
    Ref<QuestItemState> quest_item_state = game_state->quest_item_state;
    if (quest_item_state != nullptr && quest_item_state->has_quest_item(DRAGON_CLAW_ITEM)) {
        if (_scene_view != nullptr) {
            _scene_view->show_defeated_scene();
        }
        // Nr. 321: Z. 5200-5222, dann Z. 5224 -- erst der Wartepunkt
        // (`GOSUB900`), dann Klang und Ausgang. Hier ging es sofort hinaus.
        _play_narration(
            array({MSG_ALREADY_DONE_LINES()}),
            method(this, &DragonLairController::_leave_through_the_cave_mouth, "_leave_through_the_cave_mouth"_s), Phase::DONE);
        return;
    }
    // Z. 5300-5330: vier Abschnitte, dazwischen je ein Wartepunkt. Alles
    // Weitere haengt am letzten Tastendruck.
    _play_narration(MSG_INTRO_BLOCKS(), method(this, &DragonLairController::_after_arrival_demo, "_after_arrival_demo"_s));
    _hold_for_arrival_melody();
}

// Nr. 402: Z. 5310-5319 spielt hinter dem ersten Abschnitt die
// Eintrittsmelodie; erst Z. 5319 `GOSUB901` setzt die Eckmarke und liest
// die Taste (`POKE198,0` verwirft, was waehrenddessen gedrueckt wurde).
void DragonLairController::_hold_for_arrival_melody() {
    OriginalAudioController::play_shared_lair_melody(DragonLairMelodyRenderer::ARRIVAL);
    if (_ingame_screen == nullptr) {
        return;
    }
    _ingame_screen->clear_corner_wait_marker();
    _is_melody_playing = true;
    _schedule_sheila(
        _melody_seconds(DragonLairMelodyRenderer::ARRIVAL),
        method(this, &DragonLairController::_on_arrival_melody_finished, "_on_arrival_melody_finished"_s));
}

void DragonLairController::_on_arrival_melody_finished() {
    _is_melody_playing = false;
    _ingame_screen->show_corner_wait_marker();
}

// Was Z. 5330 nach dem letzten Wartepunkt entscheidet: `IFRS=6GOTO5340`
// verzweigt zur Waffenerklaerung, sonst faellt das Programm auf Z. 5331
// durch -- die Rueckweisung wegen fehlender magischer Ruestung.
void DragonLairController::_after_arrival_demo() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    if (character == nullptr || character->equipped_armor_id != DungeonDoorService::MAGIC_ARMOR_ID) {
        _phase = Phase::ARMOR_REJECTED;
        // Bewusst NICHT awaited (siehe DragonLairSceneView.play_flame_breath_effect()-
        // Klassendoku): der Rauswurf darf nicht auf den rein dekorativen
        // Blitzeffekt warten -- sonst haengt _leave_to_overworld() (und damit
        // jeder Test, der synchron auf ARMOR_REJECTED prueft) am Sekunden-
        // Timer der Animation.
        if (_scene_view != nullptr) {
            _scene_view->play_flame_breath_effect(_ingame_screen, _state->heads);
        }
        // Z. 5335 setzt zwischen die beiden Absaetze einen Wartepunkt; erst
        // Z. 5338 (`X=5:GOTO5224`) wirft den Spieler hinaus.
        _play_narration(
            MSG_ARMOR_REJECTED_BLOCKS(),
            method(this, &DragonLairController::_leave_through_the_cave_mouth, "_leave_through_the_cave_mouth"_s), Phase::ARMOR_REJECTED);
        return;
    }
    // Z. 5347: `PRINT"LEIDLICH.";:IFWA<18THENGOSUB900:GOTO100` -- ist die
    // Zauberschwinge ausgeruestet, faellt das Programm auf Z. 5348 durch und
    // haengt " DU UM-" an die noch OFFENE Zeile "LEIDLICH." an. Sonst
    // schliesst der Wartepunkt sie ab.
    TypedArray<String> hint = MSG_WEAPON_HINT_BASE_LINES().duplicate();
    if (character->equipped_weapon_id == DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID) {
        hint.set(hint.size() - 1, hint[hint.size() - 1] + MSG_WEAPON_HINT_READY_APPEND);
        hint.append_array(MSG_WEAPON_HINT_READY_LINES());
    }
    // Beide Zweige von Z. 5347/5350 enden auf `GOSUB900:GOTO100` -- auch der
    // Waffenhinweis schliesst mit einem Wartepunkt.
    _play_narration(array({hint}), method(this, &DragonLairController::_after_weapon_hint, "_after_weapon_hint"_s));
}

void DragonLairController::_after_weapon_hint() {
    Ref<GameStateData> game_state = _get_game_state();
    _phase = Phase::EXPLORATION;
    if (_scene_view != nullptr) {
        _scene_view->update_player_position(_state->column, _state->row);
    }
    // Z. 5347/5350 beenden die Ankunftsdemo mit `GOTO100`, und `twnn` Z. 100
    // ist `Z=0:SYS5440:...` -- das Betreten kostet einen Zug. Anders als in
    // den Staedten steht hier kein NPC-Zyklus in der Zeile; der Drache zieht
    // erst nach der ersten Aktion (`GOTO2000`).
    if (game_state != nullptr) {
        _advance_turn_counter(game_state);
    }
    // Nr. 309: `GOSUB900` endet mit `SYS5681:RETURN` (Z. 902), und Z. 100
    // druckt danach den Cursor -- gemessen: `LEIDLICH.` / leer / leer / `▶`.
    // Die erste Leerzeile steht schon am Wartepunkt, die zweite kommt mit der
    // Taste (_advance_narration()).
    _show_cursor();
    _update_debug_text();
}

// Zeigt `blocks` Abschnitt fuer Abschnitt und wartet zwischen ihnen auf
// einen Tastendruck -- das `GOSUB900` des Originals. Nach dem letzten
// Wartepunkt laeuft `on_finished`.
//
// `return_phase` ist die Phase, die waehrend der Erzaehlung nach aussen
// sichtbar bleiben soll; sie wird beim ersten Block gesetzt, damit
// bestehende Pruefungen (z.B. auf ARMOR_REJECTED) waehrend der Ausgabe
// bereits stimmen. Ohne Angabe gilt Phase.NARRATION.
void DragonLairController::_play_narration(Array blocks, Callable on_finished, Int return_phase) {
    _narration_blocks = blocks.duplicate();
    _narration_finished = on_finished;
    _narration_return_phase = return_phase;
    if (_narration_return_phase != Phase::NARRATION) {
        _phase = _narration_return_phase;
    } else {
        _phase = Phase::NARRATION;
    }
    _show_next_narration_block();
}

void DragonLairController::_show_next_narration_block() {
    if (_narration_blocks.is_empty()) {
        _finish_narration();
        return;
    }
    Array block = _narration_blocks.pop_front().to<Array>();
    TypedArray<String> lines;
    for (Variant line : block) {
        lines.append(to_string(line));
    }
    if (_ingame_screen != nullptr) {
        // Alle Abschnitte stehen im Hellgruen des ersten (`{99}`, Z. 5200/5300).
        // Dahinter `GOSUB900` = `SYS5681` plus Eckmarke (Abweichung Nr. 374).
        _append_lines(lines, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
        _ingame_screen->append_message_line(""_s);
        _ingame_screen->show_corner_wait_marker();
    }
}

void DragonLairController::_finish_narration() {
    Callable callback = _narration_finished;
    _narration_finished = Callable();
    if (_phase == Phase::NARRATION) {
        _phase = Phase::INTRO;
    }
    if (callback.is_valid()) {
        callback.call();
    }
}

// Ein Tastendruck am Wartepunkt: Z. 902 loescht die Marke mit einem
// LEERZEICHEN (`POKE2023,32`) und beginnt mit `SYS5681` eine neue Zeile.
void DragonLairController::_advance_narration() {
    if (_ingame_screen != nullptr) {
        _ingame_screen->clear_corner_wait_marker();
        _ingame_screen->push_blank_line();
    }
    if (_narration_blocks.is_empty()) {
        _finish_narration();
        return;
    }
    _show_next_narration_block();
}

// Ob gerade an einem Wartepunkt gewartet wird.
bool DragonLairController::is_waiting_at_narration_point() {
    return _narration_finished.is_valid();
}

// Nur fuer Tests: klickt die laufende Erzaehlung bis zum Ende durch und
// liefert die Zahl der dafuer noetigen Tastendruecke.
Int DragonLairController::advance_narration_for_test() {
    Int presses = 0;
    while (is_waiting_at_narration_point() && presses < 32) {
        _advance_narration();
        presses += 1;
    }
    return presses;
}

void DragonLairController::_unhandled_input(Ref<InputEvent> event) {
    if (_is_transitioning) {
        return;
    }
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Der Wartepunkt nimmt JEDE Taste (Z. 902 `WAIT198,1`) und geht allen
    // anderen Zweigen vor.
    if (is_waiting_at_narration_point()) {
        if (!_is_melody_playing) {
            _advance_narration();
        }
        _consume_input();
        return;
    }
    if (_phase == Phase::VICTORY_SEQUENCE) {
        _handle_victory_sequence_input();
        _consume_input();
        return;
    }
    if (_phase != Phase::EXPLORATION) {
        return;
    }
    // Z. 112 hat eine Taste gelesen und verlaesst damit die Zaehlschleife;
    // Z. 100 setzt beim naechsten Durchlauf `Z=0`. Das gilt fuer JEDE
    // Taste, auch fuer die unbekannten -- Z. 199 endet auf `GOTO2000` und
    // damit ebenfalls im Rundenkopf.
    _round_timer->reset(WAIT_ORIGIN_ACTION);
    // Originalgetreue Tastenbelegung (siehe MSG_WAIT-Klassendoku und
    // docs/giant_lindworm_special_battle_analysis.md Abschnitt 0, Original-
    // Zeilen 120-140): Bewegung war im Original @/;/:/  (PETSCII-
    // Sondertasten), hier auf die im gesamten Projekt uebliche Pfeiltasten-
    // Konvention abgebildet (siehe world_map_view.gd/druid_cottage_controller.gd)
    // -- WASD-Buchstaben bleiben bewusst NICHT als Bewegungs-Alias belegt,
    // da `A`/`W` im Original echte, eigene Aktionen sind (Angriff/
    // Waffe-ausruesten), keine Bewegung.
    // Nr. 264: die Befehlstaste nach dem Zeichen auf der Taste, nicht nach
    // ihrer US-QWERTY-Position (auf einem deutschen Layout sind `Y` und `Z`
    // vertauscht).
    switch (KeyboardLayout::command_keycode(key_event)) {
        case KEY_UP: {
            _move(DragonLairMovementService::Direction::NORTH);
            break;
        }
        case KEY_DOWN: {
            _move(DragonLairMovementService::Direction::SOUTH);
            break;
        }
        case KEY_LEFT: {
            _move(DragonLairMovementService::Direction::WEST);
            break;
        }
        case KEY_RIGHT: {
            _move(DragonLairMovementService::Direction::EAST);
            break;
        }
        case KEY_A: {
            _attack();
            break;
        }
        case KEY_W: {
            _use_weapon();
            break;
        }
        case KEY_Z: {
            _cast_spell();
            break;
        }
        case KEY_SPACE: {
            _wait_turn();
            break;
        }
        default: {
            _unknown_key();
            break;
        }
    }
    _consume_input();
}

void DragonLairController::_handle_victory_sequence_input() {
    if (_sheila_sequence == nullptr) {
        return;
    }
    if (!_sheila_sequence->current_waits_for_key()) {
        return;
    }
    // Z. 902: Marke loeschen. Die Leerzeile aus `GOSUB900` steht schon.
    if (_ingame_screen != nullptr) {
        _ingame_screen->clear_corner_wait_marker();
    }
    _advance_sheila_step();
}

// Original Zeile 210-218: jede erfolgreiche Bewegung (Norden/Sueden/
// Westen/Osten) laeuft ueber denselben `GOTO218:GOSUB30010:GOTO2000`-Pfad
// wie ein Angriff -- der Feueratem-Hub wird also bei JEDEM Zug erneut
// gewuerfelt, nicht nur beim Angreifen (siehe
// docs/giant_lindworm_flame_mechanics.md). Blockierte Bewegung (`GOTO100`)
// und der tatsaechlich fluchtausloesende Schritt (`GOTO1800`) sind die
// einzigen Ausnahmen ohne Feueratem-Wurf.
void DragonLairController::_move(Int direction) {
    Ref<GameStateData> game_state = _get_game_state();
    // Nr. 309: Z. 210-216 drucken den Richtungsnamen an die Cursorzeile,
    // BEVOR sie pruefen (gemessen `▶NORDEN`); auch der blockierte und der
    // fluchtausloesende Schritt tragen ihn.
    _append_head(to_string(DIRECTION_NAMES().get(direction, ""_s)));
    String result = DragonLairMovementService::try_move(_state, direction);
    if (result == DragonLairMovementService::RESULT_BLOCKED) {
        // Z. 220 `SYS5681:PRINT"{96}BLOCKIERT!":SYS5681:GOTO100` -- die Meldung
        // auf eigener Zeile, eine Leerzeile, dann der Cursor.
        // `append_new_lines()` setzt die Leerzeile nach BLOCKIERT! selbst.
        _show_lines(array_of<String>({DragonLairMovementService::MSG_BLOCKED}));
        // Z. 220 endet auf `GOTO100` -- kein Feueratemwurf, aber `SYS5440`
        // laeuft trotzdem durch.
        _advance_turn_counter(game_state);
        _show_cursor();
        return;
    }
    if (result == DragonLairMovementService::RESULT_LEFT) {
        _flee();
        return;
    }
    // Der Schrittklang des Drachenlagers. Er steht NICHT auf Z. 6100 wie in
    // den zwoelf uebrigen Ortstreibern, sondern als Unterroutine:
    //
    //   218   PRINT"<Spielergrafik>":GOSUB30010:GOTO2000
    //   30010 SYS6041:POKES+5,16:POKES+1,12:POKES+4,129:RETURN
    //
    // Register und Klang sind dieselben wie ueberall. Z. 218 wird nur aus den
    // vier Bewegungszeilen erreicht, und die springen bei blockierter Richtung
    // vorher nach Z. 220 ("BLOCKIERT!") -- ein blockierter Schritt ist also
    // auch hier stumm, ein flucht-ausloesender geht ueber Z. 1800 und kommt
    // gar nicht erst hierher.
    OriginalAudioController::play_shared_event("dragon_lair_step"_s);
    if (_scene_view != nullptr) {
        _scene_view->update_player_position(_state->column, _state->row);
    }
    if (game_state != nullptr) {
        _dragon_retaliate(game_state);
    }
    _update_debug_text();
}

// Original Zeile 3000-3052 (Taste `W`): siehe MSG_WEAPON_EQUIP_READY/
// MSG_WEAPON_EQUIP_NOT_OWNED_LINES-Klassendoku.
void DragonLairController::_use_weapon() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    if (character->owned_weapon_ids.has(DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID)) {
        character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
        // Z. 3044 `SH=0:POKE49167,0` -- beide Haende, kein Schild (Nr. 402).
        character->equipped_shield_id = EquipmentCatalog::NO_SHIELD_INDEX;
        game_state->character_updated.emit(character);
    }
    // Nr. 309, gemessen: `▶WAFFE BENUTZEN`, dann die Antwort -- gelb
    // (`{9E}ZAUBERSCHWINGE` / `BEREIT!`) oder hellrot (`{96}DIE EINZIGE`...).
    _append_head(MSG_WEAPON_HEADER);
    if (character->owned_weapon_ids.has(DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID)) {
        _append_lines(MSG_WEAPON_EQUIP_READY_LINES(), IngameScreen::YELLOW_MESSAGE_COLOR());
    } else {
        _append_lines(MSG_WEAPON_EQUIP_NOT_OWNED_LINES(), IngameScreen::BLOCKED_MESSAGE_COLOR());
    }
    _dragon_retaliate(game_state);
    _update_debug_text();
}

// Original Zeile 4000-4020 (Taste `Z`): siehe MSG_SPELL_ABSORBED_LINES.
void DragonLairController::_cast_spell() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    // Nr. 309, gemessen: `▶ZAUBERSPRUCH`, vier Zeilen hellrot (`{96}`).
    _append_head(MSG_SPELL_HEADER);
    _append_lines(MSG_SPELL_ABSORBED_LINES(), IngameScreen::BLOCKED_MESSAGE_COLOR());
    _dragon_retaliate(game_state);
    _update_debug_text();
}

// Original Zeile 200 (Leertaste): bewusstes Abwarten, loest wie jede
// andere Aktion den Feueratem-Hub aus.
void DragonLairController::_wait_turn() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    // Nr. 309: an der Cursorzeile (gemessen `▶WARTEN...`) -- hier stand
    // `show_message()`, und weil der Port keinen Cursor setzte, ersetzte es
    // die letzte MELDUNGSZEILE.
    _append_head(MSG_WAIT);
    _dragon_retaliate(game_state);
    _update_debug_text();
}

// Original Zeile 199 `PRINT"WIE BITTE..?{13}":GOTO2000` -- die Sammelantwort
// endet auf demselben Sprungziel wie jede echte Aktion, der Drache ist also
// danach am Zug. Das unterscheidet sie von einer blockierten Bewegung
// (Z. 220 `GOTO100`), die folgenlos bleibt. Der Port hat die Taste bis
// 2026-08-16 stillschweigend verworfen.
void DragonLairController::_unknown_key() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    _append_head(MSG_UNKNOWN_KEY);
    _dragon_retaliate(game_state);
    _update_debug_text();
}

void DragonLairController::_attack() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr || game_state->character == nullptr) {
        return;
    }
    Dictionary result = DragonLairCombatService::attack_head(game_state->character, _state->heads, _state, _rng);
    Array messages = result["messages"_s].to<Array>();
    // Nr. 309: `▶ATTACKE` an der Cursorzeile, dann das Ergebnis in der
    // Zeilenfolge des Originals (siehe _attack_result_lines()).
    _append_head(MSG_ATTACK_HEADER);
    if (_ingame_screen != nullptr) {
        for (Variant entry : _attack_result_lines(messages)) {
            _ingame_screen->append_message_line(to_string(entry[0]), entry[1].to<Color>());
        }
    }
    // Ein Angriff schlaegt bis zu drei Klaenge nacheinander an: Hieb
    // (Z. 314), Ergebnis (Z. 326/330) und der abgeschlagene Kopf (Z. 350).
    // Als Folge, sonst bliebe nur der letzte hoerbar. Folgt der Drachenzug,
    // haengt er seinen Klang HINTEN an (Nr. 353): er startete sonst im selben
    // Augenblick eine neue Kette, und vom eigenen Angriff war nichts zu hoeren.
    Array sounds = result.get("sound_event_ids"_s, Array()).to<Array>();
    OriginalAudioController::play_shared_event_chain(sounds);
    _last_battle_result = !messages.is_empty() ? to_string(messages[0]) : ""_s;
    if (!truthy(result["consumes_turn"_s])) {
        // Z. 302 endet auf `GOTO100`, nicht auf `GOTO2000`: der Waffenabweis
        // spart dem Spieler den Drachenzug, den Zaehler aber nicht.
        _advance_turn_counter(game_state);
        _show_cursor();
        _update_debug_text();
        return;
    }
    if (_scene_view != nullptr) {
        _scene_view->play_attack_markers(_state->column, _state->row, _attack_marker_phases(sounds), _state->heads.duplicate());
    }
    if (DragonLairCombatService::is_all_heads_defeated(_state->heads)) {
        // Z. 350 -> 352 -> 2000 -> 6000: der Titel folgt auf den
        // Abschlagklang und seine Schleife (Nr. 402).
        _phase = Phase::VICTORY_SEQUENCE;
        _last_battle_result = "victory"_s;
        [&] {
            const double part1 = _final_blow_seconds(sounds);
            const Callable part2 =
                method(this, &DragonLairController::_begin_victory_sequence, "_begin_victory_sequence"_s).bind(game_state);
            return _schedule_sheila(part1, part2);
        }();
        return;
    }
    _dragon_retaliate(game_state, sounds);
    _update_debug_text();
}

// Die Zeichenfolge eines Angriffs (Abweichung Nr. 402, am Original
// abgetastet): erst Weiss, dann je nach Ausgang Violett, Hellrot oder
// Hellrot und Rot. Der Port wechselt die Zeichen mit den Klaengen.
Array DragonLairController::_attack_marker_phases(Array sounds) {
    Array phases = array({array(
        {DragonLairSceneView::MARKER_SWING(), _chain_seconds(array({DragonLairCombatService::SOUND_PLAYER_ATTACKS})), Color::WHITE})});
    if (sounds.has(DragonLairCombatService::SOUND_DRAGON_PARRIES)) {
        phases.append(array({DragonLairSceneView::MARKER_PARRY(), DragonLairSceneView::PARRY_MARKER_SECONDS, Color::WHITE}));
    }
    if (!sounds.has(DragonLairCombatService::SOUND_PLAYER_HITS)) {
        return phases;
    }
    if (!sounds.has(DragonLairCombatService::SOUND_HEAD_SEVERED)) {
        phases.append(array({DragonLairSceneView::MARKER_HIT(), DragonLairSceneView::HIT_MARKER_SECONDS, Color::WHITE}));
        return phases;
    }
    phases.append(
        array({DragonLairSceneView::MARKER_HIT(), _chain_seconds(array({DragonLairCombatService::SOUND_PLAYER_HITS})), Color::WHITE}));
    phases.append(array(
        {DragonLairSceneView::MARKER_HIT(), DragonLairSceneView::SEVERED_MARKER_SECONDS, DragonLairSceneView::SEVERED_MARKER_MODULATE}));
    return phases;
}

double DragonLairController::_chain_seconds(Array sounds) {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    return audio != nullptr ? audio->get_event_chain_seconds(sounds) : 0.0;
}

// Nr. 505: Z. 2036 prueft den Tod erst hinter dem Feuer.
double DragonLairController::seconds_until_turn_end() {
    return maxf(0.0, double(_flames_end_msec - Time::get_ticks_msec()) / 1000.0);
}

Task<void> DragonLairController::_play_flames_with_their_sound(Array sounds_before) {
    Int run = _flame_run;
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    double wait = audio != nullptr ? audio->get_event_chain_seconds(sounds_before) : 0.0;
    _flames_end_msec = Time::get_ticks_msec() + Int((wait + DragonLairSceneView::FLAME_SECONDS) * 1000.0);
    if (wait > 0.0 && is_inside_tree()) {
        co_await get_tree()->create_timer(wait)->timeout;
        if (!is_instance_valid(Ref<DragonLairController>(this)) || run != _flame_run || _scene_view == nullptr) {
            co_return;
        }
    }
    _scene_view->play_flame_breath_effect(_ingame_screen, _state->heads);
}

// `sounds_before` sind die Klaenge der Spieleraktion desselben Zuges
// (Nr. 353). Die Meldungen stehen sofort vollstaendig da; Klang und
// Feuerbild des Drachen folgen gemeinsam, sobald der eigene Angriff
// ausgeklungen ist.
void DragonLairController::_dragon_retaliate(Ref<GameStateData> game_state, Array sounds_before) {
    _flame_run += 1;
    Dictionary breath = DragonLairCombatService::dragon_breath(_state->heads, _rng);
    _last_flame_result = breath;
    Array messages = breath["messages"_s].to<Array>();
    // Nr. 309: Z. 2000 `SYS5681:SYS5681` -- eine Leerzeile vor dem Drachenzug,
    // dann seine Zeilen in ihren Farben (gemessen: `DER DRACHE HOLT`/
    // `TIEF LUFT...` cyan, `DER DRACHE SPEIT`/`FEUER!` hellrot,
    // `DU ERLEIDEST n`/`SCHADENSPUNKTE!` hellgruen). Hier stand
    // `show_message()`, das die letzte Zeile der Spieleraktion ueberschrieb.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_message_line(""_s);
        for (Variant line : messages) {
            _ingame_screen->append_message_line(to_string(line), _dragon_line_color(to_string(line)));
        }
    }
    // Z. 2012 (Luftholen) bzw. Z. 2028 (Feueratem) -- je Zug genau einer.
    OriginalAudioController::play_shared_event_chain(sounds_before + breath.get("sound_event_ids"_s, Array()).to<Array>());
    // Bewusst NICHT awaited: der Feueratem-Blitzeffekt ist rein dekorativ
    // (siehe DragonLairSceneView.play_flame_breath_effect()-Klassendoku).
    // Ein await hier wuerde die anschliessende Schadens-/Todespruefung um
    // die Animationsdauer verzoegern -- Original ist zugbasiert, der
    // Schaden muss noch im selben Zug feststehen (siehe
    // test_dragon_lair_controller.gd::test_lethal_dragon_breath_...).
    if (!messages.is_empty() && to_string(messages[0]) == DragonLairCombatService::MSG_DRAGON_BREATHES_FIRE && _scene_view != nullptr) {
        _play_flames_with_their_sound(sounds_before);
    }
    Int damage = to_int(breath["damage"_s]);
    if (damage > 0) {
        Ref<CharacterData> character = game_state->character;
        character->vitality = maxi(character->vitality - damage, 0);
        game_state->character_updated.emit(character);
        if (character->vitality <= 0) {
            _is_transitioning = true;
            // Original Zeile 13022: "TODESURSACHE: DRACHENFEUER" -- eigener
            // Ursachentext, NICHT Cause.MONSTER/Cause.BURNED (siehe
            // docs/giant_lindworm_escape_and_regeneration.md Abschnitt 7).
            game_state->request_death(DeathCauseData::Cause::DRAGON_FIRE, ""_s, "dragon_lair"_s, game_state->turn_counter_state->turns);
            return;
        }
    }
    _advance_turn_counter(game_state);
    // Z. 2012/2054 `GOTO100` -- die naechste Runde beginnt mit dem Cursor.
    _show_cursor();
}

// Nr. 504: der Drache bleibt hinter der Todesmeldung stehen, siehe
// DeathFlowController.capture_death_viewport().
Dictionary DragonLairController::prepare_death_viewport() {
    if (_scene_view == nullptr) {
        return Dictionary();
    }
    _scene_view->lay_player_down();
    return dict({{"pictures"_s, _scene_view->visible_pictures()}});
}

// `twnn` Z. 100 lautet `Z=0:SYS5440:SYS5681:PRINT"..."`. `SYS5440` (`$1540`,
// "inc $C038") ist der eine Zugzaehler des Spiels -- derselbe, den der
// Todesbildschirm des Drachenlagers in Z. 12920 ausgibt. Erhoeht hat ihn
// hier bis 2026-08-17 niemand: Nr. 69 hatte die Schreibstelle nur dort
// gesucht, wo `PEEK(49208)` GELESEN wird, und `twnn` liest sie nur beim Tod.
//
// Ein toedlicher Feueratem erreicht Z. 100 nicht mehr (Z. 2036 springt nach
// 13000), die Flucht ueber Z. 1800 auch nicht -- an beiden Stellen bleibt
// der Zaehler deshalb stehen.
void DragonLairController::_advance_turn_counter(Ref<GameStateData> game_state) {
    if (game_state == nullptr) {
        return;
    }
    game_state->turn_counter_state->advance();
}

void DragonLairController::_flee() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    if (_scene_view != nullptr) {
        _scene_view->remove_player();
    }
    // Nr. 309: Z. 1802 `SYS5681:SYS5681:PRINT"-- DU FLIEHST --":SYS5681:SYS5681`,
    // Z. 1820/1822 `{9E}FÜR DEINE` ... gelb -- je eine Leerzeile davor und
    // dahinter. Die Richtung (`▶SÜDEN`) steht schon an der Cursorzeile.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_message_line(""_s);
        // Nr. 315: mittelgrau -- die Farbe der Spielerfigur aus Z. 1800
        // (`{98}`) gilt weiter, Z. 1802 setzt keine eigene. Gemessen.
        _ingame_screen->append_message_line(MSG_FLEE_LINES()[0], IngameScreen::MEDIUM_GREY_MESSAGE_COLOR());
        _ingame_screen->append_message_line(""_s);
        _append_lines(MSG_FLEE_LINES().slice(1), IngameScreen::YELLOW_MESSAGE_COLOR());
    }
    // Nr. 315: Z. 1830 `SYS5681` (eine Leerzeile), Z. 1840 `GOSUB901`
    // (Wartemarke in der Ecke der naechsten Zeile) -- erst nach dem
    // Tastendruck geht es mit `GOTO6200` hinaus. Gemessen:
    // `ABGEZOGEN!` / leer / Zeile mit Eckmarke. Die Leerzeile setzt
    // _show_next_narration_block().
    // Z. 1801: der Klang steht VOR "-- DU FLIEHST --" (Z. 1802).
    OriginalAudioController::play_shared_event(DragonLairCombatService::SOUND_PLAYER_FLEES);
    _last_battle_result = "flee"_s;
    if (game_state->character != nullptr) {
        game_state->character->experience = maxi(game_state->character->experience - FLEE_EXPERIENCE_PENALTY, 0);
        game_state->character_updated.emit(game_state->character);
    }
    _phase = Phase::DONE;
    // Nr. 315: der Wartepunkt aus Z. 1840 (`GOSUB901`) -- eine leere Zeile
    // mit der Eckmarke, der Ausgang haengt am Tastendruck.
    _play_narration(array({Array()}), method(this, &DragonLairController::_leave_to_overworld, "_leave_to_overworld"_s), Phase::DONE);
}

// Original Zeile 6000-6020: Siegtitel + Sound, XP-Vergabe (Subroutine
// 13100-13160), DANN Start der Sheila-Rettungsdemo (Zeile 6020ff., siehe
// SheilaRescueSequence). Kralle/Flag werden bewusst erst am ENDE der
// Demo vergeben (siehe _finish_sheila_sequence(), Original Zeile 6144
// `POKE49358,1` liegt hinter der gesamten Demo).
void DragonLairController::_begin_victory_sequence(Ref<GameStateData> game_state) {
    _phase = Phase::VICTORY_SEQUENCE;
    _last_battle_result = "victory"_s;
    // Nr. 309: Z. 2000 `SYS5681:SYS5681` (leer), Z. 6000 Titel weiss,
    // `SYS5681:SYS5681` (leer), `{9E}DER DRACHE IST` / `GETÖTET!` gelb.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_message_line(""_s);
        _ingame_screen->append_message_line(MSG_VICTORY_TITLE_LINES()[0]);
        _ingame_screen->append_message_line(""_s);
        _append_lines(MSG_VICTORY_TITLE_LINES().slice(1), IngameScreen::YELLOW_MESSAGE_COLOR());
    }
    // Nr. 402: Z. 6002-6018, die Siegmelodie. Erst danach kommen die
    // Punkte (Z. 6020 `GOSUB13100`).
    OriginalAudioController::play_shared_lair_melody(DragonLairMelodyRenderer::VICTORY);
    _schedule_sheila(
        _melody_seconds(DragonLairMelodyRenderer::VICTORY), method(this, &DragonLairController::_award_victory, "_award_victory"_s));
}

// Z. 13100-13160, danach Z. 6020 ff.
void DragonLairController::_award_victory() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    Ref<CharacterData> character = game_state->character;
    if (character != nullptr) {
        // Z. 13140 deckelt bei 999999 (Nr. 481).
        ProgressionService::grant_experience(character, VICTORY_EXPERIENCE_REWARD);
        game_state->character_updated.emit(character);
    }
    // Z. 13100 `SYS5681:SYS5681:PRINT"DU ERHÄLST"` -- eine Leerzeile davor;
    // ohne eigenes Farbbyte, also gelb wie `GETÖTET!`.
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_message_line(""_s);
        _append_lines(MSG_VICTORY_XP_LINES(), IngameScreen::YELLOW_MESSAGE_COLOR());
    }
    _sheila_sequence = make<SheilaRescueSequence>();
    _sheila_sequence->start();
    // Nr. 329: Z. 6020 `FORI=0TO2E3:NEXT` vor dem ersten Block.
    _schedule_sheila(
        SheilaRescueSequence::FIRST_TEXT_PAUSE_SECONDS,
        method(this, &DragonLairController::_present_sheila_step, "_present_sheila_step"_s));
    _update_debug_text();
}

// Bis zum Siegtitel: die Klaenge vor dem letzten, dann das rote Zeichen.
double DragonLairController::_final_blow_seconds(Array sounds) {
    return _chain_seconds(sounds.slice(0, -1)) + DragonLairSceneView::SEVERED_MARKER_SECONDS;
}

double DragonLairController::_melody_seconds(String melody_id) {
    Ref<DragonLairMelodyRenderer> renderer = make<DragonLairMelodyRenderer>();
    return renderer->load_melodies() ? renderer->melody_seconds(melody_id) : 0.0;
}

// Zeigt den aktuellen Schritt an (oder beendet die Sequenz), OHNE einen
// Auto-Advance-Timer fuer ANIMATION-Schritte zu starten -- Basisfunktion
// fuer sowohl den Testpfad (advance_sheila_sequence_for_test()) als auch
// _present_sheila_step() (Produktionspfad mit echtem Timer).
//
// Abweichung Nr. 329, am Original gemessen: die Bloecke stehen als neue
// Zeilen in Hellgruen (`{99}`, Z. 6020/6050/6103/6110/6134) -- bis dahin
// ueberschrieb `show_message()` mit der ersten Zeile jedes Blocks die
// letzte Zeile davor, beim ersten Block "300 PUNKTE.". Wo das Original mit
// `SYS5681` neu ansetzt, steht die Leerzeile davor; am Wartepunkt steht
// die Eckmarke wie in der Erzaehlung (`GOSUB900`).
void DragonLairController::_display_current_sheila_step() {
    if (_sheila_sequence == nullptr) {
        return;
    }
    if (_sheila_sequence->is_finished()) {
        _finish_sheila_sequence();
        return;
    }
    TypedArray<String> lines = _sheila_sequence->current_lines();
    if (!lines.is_empty() && _ingame_screen != nullptr) {
        if (_sheila_sequence->current_starts_with_blank_line()) {
            _ingame_screen->append_message_line(""_s);
        }
        _append_lines(lines, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
        if (_sheila_sequence->current_waits_for_key()) {
            _ingame_screen->append_message_line(""_s);
            _ingame_screen->show_corner_wait_marker();
        }
    }
}

// Ein Schritt der Animationsbloecke (Nr. 402): Bild, Klang, Warteschleife --
// dann der naechste. Jeder PRINT des Originals hat genau einen `GOSUB30010`
// bzw. `GOSUB30052` und eine Schleife dahinter.
void DragonLairController::_play_sheila_tick(Int index) {
    TypedArray<String> sounds = _sheila_sequence->current_sound_event_ids();
    if (index >= sounds.size()) {
        _advance_sheila_step();
        return;
    }
    if (_scene_view != nullptr) {
        _scene_view->show_rescue_frame(_sheila_sequence->current_frame_block(), index);
    }
    OriginalAudioController::play_shared_event(sounds[index]);
    _schedule_sheila(
        _sheila_sequence->current_tick_seconds(index),
        method(this, &DragonLairController::_play_sheila_tick, "_play_sheila_tick"_s).bind(index + 1));
}

// Z. 6024 laeuft nur `IFX<7`: von Kopf 2 oder 3 aus ist der Weg kuerzer.
Int DragonLairController::_first_sheila_tick() {
    if (_sheila_sequence->current_frame_block() != "free"_s) {
        return 0;
    }
    return clampi(_state->column - 2, 0, 5);
}

void DragonLairController::_present_sheila_step() {
    if (_sheila_sequence == nullptr) {
        return;
    }
    // Abweichung Nr. 340: Z. 6096/6106/6126 warten nach der Taste noch
    // eine Schleife lang, BEVOR das erste Bild des Blocks kommt.
    if (!_sheila_lead_waited && _sheila_sequence->current_lead_seconds() > 0.0) {
        _sheila_lead_waited = true;
        _schedule_sheila(
            _sheila_sequence->current_lead_seconds(), method(this, &DragonLairController::_present_sheila_step, "_present_sheila_step"_s));
        return;
    }
    _sheila_lead_waited = false;
    _display_current_sheila_step();
    if (_sheila_sequence == nullptr || _sheila_sequence->is_finished()) {
        return;
    }
    if (_sheila_sequence->current_step_kind() == SheilaRescueSequence::StepKind::ANIMATION) {
        _play_sheila_tick(_first_sheila_tick());
    } else if (!_sheila_sequence->current_waits_for_key()) {
        // Nr. 329: Z. 6021 -> 6022, der erste Block laeuft ohne Taste weiter.
        _advance_sheila_step();
    }
}

void DragonLairController::_advance_sheila_step() {
    if (_sheila_sequence == nullptr) {
        return;
    }
    _sheila_sequence->advance();
    _present_sheila_step();
}

// Die Zeitsteuerung der Rettungsdemo. Ein `Timer` als Kindknoten statt
// `await get_tree().create_timer()`: er verschwindet mit dem Controller,
// eine haengende Fortsetzung auf einer freigegebenen Instanz gibt es damit
// nicht. Ohne SceneTree laeuft er nicht an -- Tests loesen ihn dann ueber
// _on_sheila_timer_timeout() selbst aus.
void DragonLairController::_schedule_sheila(double seconds, Callable callback) {
    if (_sheila_timer == nullptr) {
        _sheila_timer = make<Timer>();
        _sheila_timer->one_shot = true;
        add_child(_sheila_timer);
        _sheila_timer->timeout.connect(method(this, &DragonLairController::_on_sheila_timer_timeout, "_on_sheila_timer_timeout"_s));
    }
    _sheila_timer_callback = callback;
    _sheila_timer->wait_time = maxf(seconds, 0.001);
    if (is_inside_tree()) {
        _sheila_timer->start();
    }
}

void DragonLairController::_on_sheila_timer_timeout() {
    Callable callback = _sheila_timer_callback;
    _sheila_timer_callback = Callable();
    if (callback.is_valid()) {
        callback.call();
    }
}

void DragonLairController::_finish_sheila_sequence() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state == nullptr) {
        return;
    }
    if (game_state->quest_item_state != nullptr) {
        game_state->quest_item_state->grant_quest_item(DRAGON_CLAW_ITEM);
    }
    if (game_state->game_flag_state != nullptr) {
        game_state->game_flag_state->set_flag(DRAGON_CLAW_FLAG, true);
    }
    game_state->character_updated.emit(game_state->character);
    _sheila_sequence = nullptr;
    _phase = Phase::DONE;
    _leave_to_overworld();
}

void DragonLairController::_bind_status_panel(Ref<GameStateData> game_state) {
    if (_ingame_screen == nullptr) {
        return;
    }
    Ref<DddPlayerStatusPanel> status_panel = _ingame_screen->get_status_panel();
    if (status_panel != nullptr) {
        status_panel->bind_game_state(game_state);
    }
}

const TypedArray<String>& DragonLairController::LEAVE_MESSAGE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU VERLÄSST DIE"_s, "DRACHENHÖHLE."_s});
    return value;
}

// Z. 5224 `GOSUB900:PRINT…:GOSUB30010:POKE2,0:GOTO6200` -- der Ausgang
// beider Rauswuerfe (schon erledigt, Z. 5222; ohne Ruestung, Z. 5338
// `X=5:GOTO5224`). Der Wartepunkt davor ist der letzte Block der Erzaehlung;
// `GOSUB30010` ist der Schrittklang, und er steht HINTER dem Tastendruck.
// Nr. 321: der Rauswurf ohne Ruestung ging bisher stumm hinaus.
void DragonLairController::_leave_through_the_cave_mouth() {
    OriginalAudioController::play_shared_event("dragon_lair_leaves_cave"_s);
    _leave_to_overworld();
}

void DragonLairController::_leave_to_overworld() {
    if (_is_transitioning) {
        return;
    }
    _is_transitioning = true;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->leave_location();
    }
    _perform_scene_transition(WORLD_MAP_SCENE_PATH);
}

void DragonLairController::_perform_scene_transition(String scene_path) {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr || tree->current_scene != Ref<DragonLairController>(this)) {
        return;
    }
    tree->change_scene_to_file(scene_path);
}

// Nr. 309: ein Befehlskopf ohne `SYS5681` davor haengt an der Cursorzeile
// (am G64-Original gemessen).
void DragonLairController::_append_head(String text) {
    if (_ingame_screen != nullptr && !text.is_empty()) {
        _ingame_screen->append_movement_result(text);
    }
}

// Nr. 309: Zeilen, die je mit `SYS5681:PRINT` beginnen, in einer Farbe --
// die Farbbytes des Originals stehen vor der ersten und vererben sich.
void DragonLairController::_append_lines(Array lines, Color color) {
    if (_ingame_screen == nullptr) {
        return;
    }
    for (Variant line : lines) {
        _ingame_screen->append_message_line(to_string(line), color);
    }
}

// Nr. 309: `twnn` Z. 100 `SYS5681:PRINT"{05}@{C7}{9D}";` -- jede Runde
// beginnt mit dem Cursor auf einer neuen Zeile. Der Port setzte ihn im
// Drachenlager nie.
void DragonLairController::_show_cursor() {
    if (_ingame_screen != nullptr && !_is_transitioning && _phase == Phase::EXPLORATION) {
        _ingame_screen->show_idle_cursor();
    }
}

// Nr. 309, die Farben des Drachenzugs (gemessen): Z. 2010 `{9F}` cyan,
// Z. 2026 `{96}` hellrot, Z. 2044 `{99}` hellgruen.
Color DragonLairController::_dragon_line_color(String line) {
    if (DragonLairCombatService::MSG_DRAGON_INHALES_LINES().has(line)) {
        return IngameScreen::CYAN_MESSAGE_COLOR();
    }
    if (DragonLairCombatService::MSG_DRAGON_BREATHES_FIRE_LINES().has(line)) {
        return IngameScreen::BLOCKED_MESSAGE_COLOR();
    }
    return IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
}

// Nr. 309: die Zeilenfolge eines Angriffs (Z. 300-352), am G64-Original
// gemessen. Liefert Paare [Text, Farbe].
//
// Die Ergebniszeilen von Z. 315/316/322/326/330 lauten
// `SYS5681:PRINT"{91}..."`: das `SYS5681` beginnt eine Zeile, das `{91}`
// (CRSR UP) springt sofort in die Zeile darueber zurueck, die nach
// `ATTACKE` mit `SYS5681` angelegt wurde. Die uebersprungene Zeile bleibt
// leer -- gemessen `VERFEHLT!` / leer / leer / Drachenzug und
// `GETROFFEN!` / leer / `DRACHENKOPF IST` / `KAUM ANGEKRATZT.`.
//
// Farben: `{9E}` gelb (VERFEHLT!/DANEBEN!/DANEBEN), `{9C}` lila (DRACHE
// PARIERT), `{99}` hellgruen (GETROFFEN!, DRACHENKOPF IST und der Zustand),
// `{9F}` cyan (GUTER TREFFER!/GLÜCKSTREFFER!), `{96}` hellrot
// (ABGESCHLAGEN!). Der Waffenabweis (Z. 301/302) ist hellrot und kennt die
// Leerzeile nicht -- er druckt ohne `{91}`.
Array DragonLairController::_attack_result_lines(Array messages) {
    Array out;
    if (messages.is_empty()) {
        return out;
    }
    String first = to_string(messages[0]);
    if (DragonLairCombatService::MSG_WRONG_WEAPON_LINES().has(first)) {
        for (Variant line : messages) {
            out.append(array({to_string(line), IngameScreen::BLOCKED_MESSAGE_COLOR()}));
        }
        return out;
    }
    Color head_color = IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
    Array yellow_results =
        array({DragonLairCombatService::MSG_MISS, DragonLairCombatService::MSG_OFF_TARGET, DragonLairCombatService::MSG_HEAD_ALREADY_DEAD});
    if (yellow_results.has(first)) {
        head_color = IngameScreen::YELLOW_MESSAGE_COLOR();
    } else if (first == DragonLairCombatService::MSG_PARRIED) {
        head_color = IngameScreen::PARRY_MESSAGE_COLOR();
    } else if (first == DragonLairCombatService::MSG_GOOD_HIT || first == DragonLairCombatService::MSG_LUCKY_HIT) {
        head_color = IngameScreen::CYAN_MESSAGE_COLOR();
    }
    out.append(array({first, head_color}));
    out.append(array({""_s, IngameScreen::DEFAULT_MESSAGE_COLOR}));
    for (Int i = 1, i_end = messages.size(); i < i_end; ++i) {
        String line = to_string(messages[i]);
        Color color = IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
        if (line == DragonLairCombatService::MSG_HEAD_SEVERED) {
            color = IngameScreen::BLOCKED_MESSAGE_COLOR();
        }
        out.append(array({line, color}));
    }
    return out;
}

// Meldungen, die als ORIGINAL-PRINT-Zeilen vorliegen: jede Zeile geht
// unveraendert ins Fenster, ohne den zeichenbasierten Umbruch von
// show_message() (Abweichung Nr. 118).
void DragonLairController::_show_lines(TypedArray<String> lines) {
    if (_ingame_screen != nullptr) {
        _ingame_screen->append_new_lines(lines);
    }
}

void DragonLairController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

bool DragonLairController::_is_debug_toggle_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    return key_event->physical_keycode == KEY_F3;
}

// Stufe 22 des Drachenhort-Auftrags: vollstaendige Debug-Feldliste.
// `sheila_rescued`/`dragon_claw_state` sind bewusst ABGELEITETE Werte aus
// demselben Quest-Item (siehe docs/dragon_claw_and_king_reward_flow.md
// Abschnitt 3, "ein und dasselbe Flag im Original") -- kein eigenes
// Speicherfeld.
void DragonLairController::_update_debug_text() {
    if (_ingame_screen == nullptr || !_ingame_screen->is_debug_visible()) {
        return;
    }
    Ref<GameStateData> game_state = _get_game_state();
    Ref<CharacterData> character = game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
    Ref<GameFlagState> flag_state = game_state != nullptr ? game_state->game_flag_state : Ref<GameFlagState>(nullptr);
    Ref<QuestItemState> quest_item_state = game_state != nullptr ? game_state->quest_item_state : Ref<QuestItemState>(nullptr);
    bool dragon_claw_owned = quest_item_state != nullptr && quest_item_state->has_quest_item(DRAGON_CLAW_ITEM);
    Int living_heads = 0;
    for (Int hp : _state->heads) {
        if (hp > 0) {
            living_heads += 1;
        }
    }
    String flame_phase = "n/a"_s;
    if (_last_flame_result.has("messages"_s)) {
        Array flame_messages = _last_flame_result["messages"_s].to<Array>();
        if (!flame_messages.is_empty()) {
            flame_phase = to_string(flame_messages[0]) == DragonLairCombatService::MSG_DRAGON_BREATHES_FIRE ? "FIRE"_s : "INHALE"_s;
        }
    }
    _ingame_screen->set_debug_text("\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s,
             "location_id: dragon_lair"_s,
             "dragon_lair_state: %s"_s % DragonLairController::Phase::dictionary().keys()[_phase],
             "flight_mount_available: %s"_s % (flag_state != nullptr && flag_state->has_flag("flight_mount_available"_s)),
             "entry_armor_valid: %s"_s % (character != nullptr && character->equipped_armor_id == DungeonDoorService::MAGIC_ARMOR_ID),
             "equipped_weapon: %s"_s % (character != nullptr ? character->equipped_weapon_id : -1),
             "battle_active: %s"_s % (_phase == Phase::EXPLORATION),
             "player_tile: (%d,%d)"_s % array({_state->column, _state->row}),
             "left_head_vitality: %d"_s % _state->heads[0],
             "center_head_vitality: %d"_s % _state->heads[1],
             "right_head_vitality: %d"_s % _state->heads[2],
             "living_head_count: %d"_s % living_heads,
             "flame_probability: %d%%"_s % DragonLairCombatService::FIRE_BREATH_CHANCE_PERCENT,
             "flame_phase: %s"_s % flame_phase,
             "heat_damage: %d"_s % to_int(_last_flame_result.get("damage"_s, 0)),
             "direct_flame_damage: %d"_s % to_int(_last_flame_result.get("damage"_s, 0)),
             "escape_state: %s"_s % (_last_battle_result == "flee"_s),
             "sheila_state: %s"_s % (!dragon_claw_owned ? "captive"_s : "rescued"_s),
             "sheila_rescued: %s"_s % dragon_claw_owned,
             "dragon_claw_state: %s"_s % dragon_claw_owned,
             "king_reward_state: %s"_s % (flag_state != nullptr && flag_state->has_flag(KingDragonClawRewardService::REWARD_CLAIMED_FLAG)),
             "last_special_battle_result: %s"_s % _last_battle_result,
             "source_version: %s"_s % SOURCE_VERSION})));
}

Ref<GameStateData> DragonLairController::_get_game_state() {
    Ref<SceneTree> scene_tree = cast<SceneTree>(Engine::get_main_loop());
    if (scene_tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> autoload_state = cast<GameStateData>(scene_tree->root->get_node_or_null("GameState"_s));
    if (autoload_state != nullptr) {
        return autoload_state;
    }
    if (Engine::is_editor_hint()) {
        if (_editor_preview_state == nullptr) {
            _editor_preview_state = make<GameStateData>();
            _editor_preview_state->begin_new_game();
        }
        return _editor_preview_state;
    }
    return nullptr;
}

static const ClassBinder<DragonLairController> binder_DragonLairController(
    "DragonLairController", "res://scripts/dragon_lair/dragon_lair_controller.gd", [](ClassInfo& c) {
        c.constant("MSG_ALREADY_DONE_LINES", [] { return Variant(DragonLairController::MSG_ALREADY_DONE_LINES()); });
        c.constant("MSG_INTRO_BLOCKS", [] { return Variant(DragonLairController::MSG_INTRO_BLOCKS()); });
        c.constant("MSG_ARMOR_REJECTED_BLOCKS", [] { return Variant(DragonLairController::MSG_ARMOR_REJECTED_BLOCKS()); });
        c.constant("MSG_WEAPON_HINT_BASE_LINES", [] { return Variant(DragonLairController::MSG_WEAPON_HINT_BASE_LINES()); });
        c.constant("MSG_WEAPON_HINT_READY_APPEND", [] { return Variant(DragonLairController::MSG_WEAPON_HINT_READY_APPEND); });
        c.constant("MSG_WEAPON_HINT_READY_LINES", [] { return Variant(DragonLairController::MSG_WEAPON_HINT_READY_LINES()); });
        c.constant("MSG_FLEE_LINES", [] { return Variant(DragonLairController::MSG_FLEE_LINES()); });
        c.constant("MSG_VICTORY_TITLE_LINES", [] { return Variant(DragonLairController::MSG_VICTORY_TITLE_LINES()); });
        c.constant("MSG_VICTORY_XP_LINES", [] { return Variant(DragonLairController::MSG_VICTORY_XP_LINES()); });
        c.constant("MSG_WAIT", [] { return Variant(DragonLairController::MSG_WAIT); });
        c.constant("MSG_UNKNOWN_KEY", [] { return Variant(DragonLairController::MSG_UNKNOWN_KEY); });
        c.constant("MSG_WEAPON_EQUIP_READY_LINES", [] { return Variant(DragonLairController::MSG_WEAPON_EQUIP_READY_LINES()); });
        c.constant("MSG_WEAPON_EQUIP_NOT_OWNED_LINES", [] { return Variant(DragonLairController::MSG_WEAPON_EQUIP_NOT_OWNED_LINES()); });
        c.constant("MSG_SPELL_ABSORBED_LINES", [] { return Variant(DragonLairController::MSG_SPELL_ABSORBED_LINES()); });
        c.constant("MSG_ATTACK_HEADER", [] { return Variant(DragonLairController::MSG_ATTACK_HEADER); });
        c.constant("MSG_WEAPON_HEADER", [] { return Variant(DragonLairController::MSG_WEAPON_HEADER); });
        c.constant("MSG_SPELL_HEADER", [] { return Variant(DragonLairController::MSG_SPELL_HEADER); });
        c.constant("Phase", [] { return Variant(DragonLairController::Phase::dictionary()); });
        c.field("_ingame_screen", &DragonLairController::_ingame_screen);
        c.field("_rng", &DragonLairController::_rng);
        c.field("_state", &DragonLairController::_state);
        c.field("_is_transitioning", &DragonLairController::_is_transitioning);
        c.field("_sheila_sequence", &DragonLairController::_sheila_sequence);
        c.field("_sheila_timer", &DragonLairController::_sheila_timer);
        c.field("_scene_view", &DragonLairController::_scene_view);
        c.method("get_round_timer", &DragonLairController::get_round_timer);
        c.method("_advance_round_timer", &DragonLairController::_advance_round_timer);
        c.method("get_ingame_screen", &DragonLairController::get_ingame_screen);
        c.method("get_phase", &DragonLairController::get_phase);
        c.method("get_state", &DragonLairController::get_state);
        c.method("advance_sheila_sequence_for_test", &DragonLairController::advance_sheila_sequence_for_test);
        c.method("_start", &DragonLairController::_start);
        c.method("_hold_for_arrival_melody", &DragonLairController::_hold_for_arrival_melody);
        c.method("_play_narration", &DragonLairController::_play_narration, [] { return array({DragonLairController::Phase::NARRATION}); });
        c.method("_advance_narration", &DragonLairController::_advance_narration);
        c.method("is_waiting_at_narration_point", &DragonLairController::is_waiting_at_narration_point);
        c.method("advance_narration_for_test", &DragonLairController::advance_narration_for_test);
        c.method("_handle_victory_sequence_input", &DragonLairController::_handle_victory_sequence_input);
        c.method("_move", &DragonLairController::_move);
        c.method("_use_weapon", &DragonLairController::_use_weapon);
        c.method("_cast_spell", &DragonLairController::_cast_spell);
        c.method("_wait_turn", &DragonLairController::_wait_turn);
        c.method("_unknown_key", &DragonLairController::_unknown_key);
        c.method("_attack", &DragonLairController::_attack);
        c.method("_attack_marker_phases", &DragonLairController::_attack_marker_phases);
        c.method("seconds_until_turn_end", &DragonLairController::seconds_until_turn_end);
        c.method("_play_flames_with_their_sound", &DragonLairController::_play_flames_with_their_sound);
        c.method("_dragon_retaliate", &DragonLairController::_dragon_retaliate, [] { return array({Array()}); });
        c.method("prepare_death_viewport", &DragonLairController::prepare_death_viewport);
        c.method("_begin_victory_sequence", &DragonLairController::_begin_victory_sequence);
        c.method("_on_sheila_timer_timeout", &DragonLairController::_on_sheila_timer_timeout);
        c.constant("LEAVE_MESSAGE_LINES", [] { return Variant(DragonLairController::LEAVE_MESSAGE_LINES()); });
        c.method("_leave_to_overworld", &DragonLairController::_leave_to_overworld);
        c.method("_dragon_line_color", &DragonLairController::_dragon_line_color);
        c.method("_attack_result_lines", &DragonLairController::_attack_result_lines);
        c.method("_update_debug_text", &DragonLairController::_update_debug_text);
        c.method("_get_game_state", &DragonLairController::_get_game_state);
    });

}  // namespace ddd
