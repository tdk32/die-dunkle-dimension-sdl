// Uebersetzt aus scripts/dragon_lair/dragon_lair_controller.gd
#pragma once

#include "engine/engine.h"
#include "game/turns/round_timer_service.h"

namespace ddd {

class DragonLairEncounterState;
class DragonLairSceneView;
class GameStateData;
class IngameScreen;
class RoundTimerService;
class SheilaRescueSequence;

// Drachenhort (Area 13/N, siehe
// docs/dragon_lair_existing_implementation_audit.md und
// docs/dragon_lair_map_and_graphics_reverse_engineering.md): Riesenlindwurm-
// Sonderkampf und Rettung von Prinzessin Sheila, Ursprung der
// Drachenkralle. KEIN first-person Dungeonraster wie die Schatzhoehle --
// `ddd.mapn.prg` ist keine Tile-Karte, sondern nur 3 Sprite-Bitmapframes
// + Kopierroutinen fuer die Kopf-Animation (siehe Grafik-RE-Dokument
// Abschnitt 1). Das Original zeichnet eine feste, aber pixelgenau
// illustrierte Zeichensatzgrafik (siehe
// docs/vice_dragon_lair_visual_validation.md) und prueft nur eine kleine,
// aus den Original-Ungleichungen abgeleitete X/Y-Grenzformel (siehe
// dragon_lair_movement_service.gd) -- keine begehbare Tile-Karte, daher
// bleibt die Bewegungslogik ein `IngameScreen`-Textbildschirm-Controller
// statt eines TileMapLayer. Die Kartenbox selbst zeigt aber die
// tatsaechliche Originalgrafik (siehe DragonLairSceneView), nicht nur
// Text -- siehe _build_scene_view().
//
// KEINE Questlogik/Savegamezugriffe direkt ausser den bereits zentralen
// GameStateData-Einstiegspunkten (request_death(), leave_location()),
// analog zu dungeon_3d_controller.gd/druid_cottage_controller.gd.
class DragonLairController : public Node2D {
    DDD_CLASS(DragonLairController, Node2D)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    inline static const String DRAGON_CLAW_ITEM = "dragon_claw"_s;
    inline static const String DRAGON_CLAW_FLAG = "original_49358_dragon_claw_obtained_from_princess"_s;
    static constexpr Int VICTORY_EXPERIENCE_REWARD = 300;
    static constexpr Int FLEE_EXPERIENCE_PENALTY = 200;
    inline static const String SOURCE_VERSION = "ddd.twnn.prg (Golden Disk 89-05)"_s;
    // Alle Meldungen stehen als ORIGINAL-PRINT-Zeilen (16 Zeichen), nicht als
    // Fliesstext: das Meldungsfenster bricht zeichenbasiert um und zerlegte
    // einen Satz sonst mitten im Wort (Abweichung Nr. 118). Die Trennstriche
    // sind die des Originals -- "FÜRCH-/TERLICHEN", nicht "FÜRCHT-/ERLICHEN".

    // Z. 5200-5222.
    static const TypedArray<String>& MSG_ALREADY_DONE_LINES();
    // Z. 5300-5330, in VIER Abschnitten. Zwischen ihnen steht je ein
    // Wartepunkt: `GOSUB901` in Z. 5319, `GOSUB900` in Z. 5323/5327/5330.
    //
    //     900 SYS5681
    //     901 POKE56295,1:POKE2023,71
    //     902 POKE198,0:WAIT198,1:POKE198,0:POKE2023,32:SYS5681:RETURN
    //
    // Das ist Zeichen 71 in Bildschirmzelle 2023 -- dieselbe Wartemarke wie
    // beim Croupier in Mubrak (`twnj` Z. 4405/4505), im Port
    // `IngameScreen.show_corner_wait_marker()`. `GOSUB901` ueberspringt nur den
    // ersten Zeilenwechsel, weil davor bereits einer stand.
    //
    // Bis zum 2026-08-23 zeigte der Port die Demo am Stueck.
    static const Array& MSG_INTRO_BLOCKS();
    // Z. 5331-5338, mit einem Wartepunkt nach "VERSENGT." (Z. 5335).
    static const Array& MSG_ARMOR_REJECTED_BLOCKS();
    // Original Zeile 5340-5350: Basistext immer, Zusatzzeile nur wenn die
    // Zauberschwinge beim Betreten bereits ausgeruestet ist (`IFWA<18` ueberspringt
    // die Zusatzzeile, siehe docs/dragon_lair_existing_implementation_audit.md
    // Abschnitt 3.2).
    // Z. 5340-5347. Die letzte Zeile endet auf `PRINT"LEIDLICH.";` -- MIT
    // Semikolon, also OHNE Zeilenumbruch. Ist die Zauberschwinge bereit,
    // haengt Z. 5348 sein `" DU UM-"` an genau diese Zeile an; sonst schliesst
    // der Wartepunkt in Z. 5347 sie ab.
    static const TypedArray<String>& MSG_WEAPON_HINT_BASE_LINES();
    // Z. 5348-5350, angehaengt an die offene Zeile "LEIDLICH.".
    inline static const String MSG_WEAPON_HINT_READY_APPEND = " DU UM-"_s;
    static const TypedArray<String>& MSG_WEAPON_HINT_READY_LINES();
    // Z. 1820.
    static const TypedArray<String>& MSG_FLEE_LINES();
    // Z. 6000/6001 und 13100.
    //
    // Nr. 309: Z. 6000 `PRINT"{05} --- SIEG! ---"` -- mit FUEHRENDEM
    // Leerzeichen (hier stand `"--- SIEG! ---"`). Die Schaedelfeste hat ihre
    // eigene, laengere Fassung (`---- SIEG! ----`, SkullKeepCombatService).
    static const TypedArray<String>& MSG_VICTORY_TITLE_LINES();
    static const TypedArray<String>& MSG_VICTORY_XP_LINES();
    // Original Zeile 200/199: Leertaste = bewusstes Abwarten, jede andere
    // unbekannte Taste = Rueckfrage -- beide loesen wie jede andere Aktion den
    // Feueratem-Hub aus (GOTO2000), siehe _wait().
    inline static const String MSG_WAIT = "WARTEN..."_s;
    // Der Leerlaufzaehler der Erkundungsschleife, `ddd.twnn.prg` Z. 100-112:
    //
    //   100 Z=0:SYS5440:SYS5681:PRINT"{05}@{C7}{9D}";
    //   110 Z=Z+1:IFZ>600GOTO200
    //   112 GETU$:IFU$=""GOTO110
    //   200 PRINT"WARTEN...{13}":GOTO2000
    //
    // Z. 112 springt auf die ZAEHLZEILE zurueck, der Zaehler laeuft also
    // wirklich hoch -- und sein Ausgang ist `GOTO2000`, derselbe wie bei der
    // Leertaste (Z. 130) und bei jeder unbekannten Taste: der Lindwurm zieht
    // danach. Wer hier stehen bleibt, wird angegriffen.
    //
    // 581 Jiffies = 9,68 s sind **am laufenden Original gemessen**
    // (2026-08-19, zwei Laeufe mit 0,03 % Abweichung), siehe
    // docs/idle_loop_measurement_method.md Abschnitt 7.
    static constexpr double IDLE_WAIT_SECONDS = RoundTimerService::DRAGON_LAIR_DURATION_SECONDS;
    inline static const String WAIT_ORIGIN_IDLE_TIMER = "idle_timer"_s;
    inline static const String WAIT_ORIGIN_ACTION = "action"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    // Z. 199 -- zwei Punkte, wie in fast allen Treibern (die Gruftschleife von
    // Burg Kroloc ist mit drei Punkten die Ausnahme).
    inline static const String MSG_UNKNOWN_KEY = "WIE BITTE..?"_s;
    // Original Zeile 3040-3052 (Taste `W`, siehe
    // docs/giant_lindworm_special_battle_analysis.md Abschnitt 0): Ausruesten
    // der Zauberschwinge waehrend des Kampfes -- nur moeglich, wenn der
    // Charakter sie bereits besitzt (`PEEK(49265)`, hier
    // `owned_weapon_ids.has(18)`); loest wie jede andere Aktion ebenfalls den
    // Feueratem-Hub aus (GOTO2000 nach GOSUB3000), unabhaengig vom Ergebnis.
    // Z. 3042 `PRINT"{9E}ZAUBERSCHWINGE{13}":SYS5681:PRINT"BEREIT!{13}"` --
    // zwei Zeilen, nicht eine. Gefunden am 2026-08-21 vom neuen Breitentest
    // (Abweichung Nr. 118); die Wortsuche des Werkzeugs hatte sie uebersehen,
    // weil 22 Zeichen fuer ihren Schwellwert zu kurz waren.
    static const TypedArray<String>& MSG_WEAPON_EQUIP_READY_LINES();
    // Z. 3050/3052.
    static const TypedArray<String>& MSG_WEAPON_EQUIP_NOT_OWNED_LINES();
    // Original Zeile 4000-4020 (Taste `Z`): jeder Zauberversuch wird
    // vollstaendig wirkungslos absorbiert -- keine Ausnahme, kein Schaden,
    // kein Sonderfall. Loest ebenfalls den Feueratem-Hub aus.
    // Z. 4000-4020.
    static const TypedArray<String>& MSG_SPELL_ABSORBED_LINES();
    // Die Befehlskoepfe der Erkundungsschleife (Nr. 309). Jeder steht ohne
    // `SYS5681` davor und haengt damit an der Cursorzeile aus Z. 100
    // (`PRINT"{05}@{C7}{9D}";`) -- am G64-Original gemessen: `▶ATTACKE`,
    // `▶WAFFE BENUTZEN`, `▶ZAUBERSPRUCH`, `▶NORDEN`, `▶WARTEN...`.
    inline static const String MSG_ATTACK_HEADER = "ATTACKE"_s;
    inline static const String MSG_WEAPON_HEADER = "WAFFE BENUTZEN"_s;
    inline static const String MSG_SPELL_HEADER = "ZAUBERSPRUCH"_s;
    // Z. 210/212/214/216.
    static const Dictionary& DIRECTION_NAMES();
    struct Phase {
        static constexpr Int INTRO = 0;
        static constexpr Int NARRATION = 1;
        static constexpr Int ARMOR_REJECTED = 2;
        static constexpr Int EXPLORATION = 3;
        static constexpr Int VICTORY_SEQUENCE = 4;
        static constexpr Int DONE = 5;
        static const Dictionary& dictionary();
    };
    // `ddd.twnn.prg` Z. 5100 -- der Abschied des Drachenhorts, und der einzige
    // der sechzehn, der **gelb** ist statt hellrot:
    //
    //     5100 POKE2,0:SYS5681:PRINT"{9E}DU VERLÄSST DIE{13}":SYS5681:PRINT"DRACHENHÖHLE.{13}
    //
    // Auch der Umbruch sitzt anders als bei den uebrigen: hier haengt "DIE"
    // noch an der ersten Zeile, nicht am Ortsnamen. `{9E}` ist Gelb, hier
    // IngameScreen.PROMPT_COLOR (Zuordnung ueber _LINE_COLOR_OVERRIDES).
    // Ergaenzt 2026-08-13 -- die Meldung fehlte im Port ganz.
    //
    // **KORRIGIERT 2026-12-23 (Nr. 315): Z. 5100 ist unerreichbar.** Davor
    // steht Z. 5090 `POKE53265,27:RETURN`, und keine Zeile des Treibers springt
    // nach 5100 -- weder `GOTO`/`GOSUB` noch `ON…` (in beiden Auflagen
    // gesucht). Das Original verlaesst den Drachenhort ueber Z. 1840 (Flucht)
    // und Z. 5224 (Rauswurf, schon erledigt) jeweils mit `GOTO6200`, und
    // Z. 6200 druckt nichts ins Meldungsfenster. Am G64-Original gemessen:
    // nach der Flucht kommt kein Abschiedssatz. Die Konstante bleibt als Beleg
    // stehen, gedruckt wird sie nicht mehr.
    static const TypedArray<String>& LEAVE_MESSAGE_LINES();

    Ref<IngameScreen> _ingame_screen;
    Ref<RandomNumberGenerator> _rng;
    Ref<DragonLairEncounterState> _state;
    Int _phase = Phase::INTRO;
    bool _is_transitioning = false;
    Ref<GameStateData> _editor_preview_state;
    Ref<SheilaRescueSequence> _sheila_sequence;
    Ref<Timer> _sheila_timer;
    // Nr. 340: die Vorlaufpause des aktuellen Blocks ist schon abgewartet.
    bool _sheila_lead_waited = false;
    bool _is_melody_playing = false;
    Callable _sheila_timer_callback;
    // Noch nicht gezeigte Textbloecke der laufenden Erzaehlung und was
    // danach geschieht -- siehe _play_narration().
    Array _narration_blocks;
    Callable _narration_finished;
    // Die Phase, in die nach dem letzten Block zurueckgekehrt wird.
    Int _narration_return_phase = Phase::INTRO;
    Dictionary _last_flame_result;
    String _last_battle_result;
    Ref<DragonLairSceneView> _scene_view;
    Ref<RoundTimerService> _round_timer;
    // Das Feuerbild wartet auf seinen Klang. Ein neuer Zug (`_flame_run`)
    // loest ein noch wartendes ab.
    Int _flame_run = 0;
    Int _flames_end_msec = 0;

    DragonLairController();
    void _ready() override;
    void _build_scene_view();
    Ref<RoundTimerService> get_round_timer();
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    Ref<IngameScreen> get_ingame_screen();
    Int get_phase();
    Ref<DragonLairEncounterState> get_state();
    void advance_sheila_sequence_for_test();
    void _start();
    void _hold_for_arrival_melody();
    void _on_arrival_melody_finished();
    void _after_arrival_demo();
    void _after_weapon_hint();
    void _play_narration(Array blocks, Callable on_finished, Int return_phase = Phase::NARRATION);
    void _show_next_narration_block();
    void _finish_narration();
    void _advance_narration();
    bool is_waiting_at_narration_point();
    Int advance_narration_for_test();
    void _unhandled_input(Ref<InputEvent> event) override;
    void _handle_victory_sequence_input();
    void _move(Int direction);
    void _use_weapon();
    void _cast_spell();
    void _wait_turn();
    void _unknown_key();
    void _attack();
    Array _attack_marker_phases(Array sounds);
    static double _chain_seconds(Array sounds);
    double seconds_until_turn_end();
    Task<void> _play_flames_with_their_sound(Array sounds_before);
    void _dragon_retaliate(Ref<GameStateData> game_state, Array sounds_before = Array());
    Dictionary prepare_death_viewport();
    void _advance_turn_counter(Ref<GameStateData> game_state);
    void _flee();
    void _begin_victory_sequence(Ref<GameStateData> game_state);
    void _award_victory();
    double _final_blow_seconds(Array sounds);
    static double _melody_seconds(String melody_id);
    void _display_current_sheila_step();
    void _play_sheila_tick(Int index);
    Int _first_sheila_tick();
    void _present_sheila_step();
    void _advance_sheila_step();
    void _schedule_sheila(double seconds, Callable callback);
    void _on_sheila_timer_timeout();
    void _finish_sheila_sequence();
    void _bind_status_panel(Ref<GameStateData> game_state);
    void _leave_through_the_cave_mouth();
    void _leave_to_overworld();
    void _perform_scene_transition(String scene_path);
    void _append_head(String text);
    void _append_lines(Array lines, Color color);
    void _show_cursor();
    Color _dragon_line_color(String line);
    Array _attack_result_lines(Array messages);
    void _show_lines(TypedArray<String> lines);
    void _consume_input();
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _update_debug_text();
    Ref<GameStateData> _get_game_state();
};

}  // namespace ddd
