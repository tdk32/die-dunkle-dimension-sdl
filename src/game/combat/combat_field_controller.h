// Uebersetzt aus scripts/combat/combat_field_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CombatAction;
class CombatActionResult;
class CombatActorState;
class CombatCompletionResult;
class CombatMapData;
class CombatState;
class GameStateData;
class IngameScreen;
class InventoryOverviewMenu;
class OriginalAudioController;
class PauseBannerView;
class RoundTimerService;
class SwampGasResult;
class TypedAheadKeys;
class WorldEncounterData;

// Kampffeld mit Rasterbewegung und unbewaffnetem Nahkampf (Aufgabenstufe
// 2/3, siehe docs/combat_turn_system_analysis.md). Uebersetzt Eingaben in
// CombatAction und delegiert alle Regeln an CombatState/
// CombatMovementRules -- veraendert selbst keine Kampfwerte, enthaelt
// keine Monsterwerte, keine Trefferformeln.
//
// Angriff ist -- wie im Original (Analyse Abschnitt 3.1) -- ein
// zweistufiger Ablauf: Angriffstaste druecken ("-RICHTUNG?"), danach eine
// der vier Kardinalrichtungen waehlen. Weiterhin KEINE Waffen/Ruestung/
// Zauber/Beute/Erfahrungs-UI (siehe Aufgabenstellung).
class CombatFieldController : public Node2D {
    DDD_CLASS(CombatFieldController, Node2D)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int WAIT_KEYCODE = KEY_SPACE;
    // Original-Taste "A" fuer ATTACKE (DDD-Quellcode.bas Z. 81 "IFU$="A"GOTO101").
    // Bewegung laeuft ausschliesslich ueber Pfeiltasten (siehe
    // _direction_from_input()) -- WASD wuerde mit dieser Originaltaste sowie mit
    // der Weltkarten-Taste W ("Waffe anlegen") kollidieren (Nutzerhinweis
    // 2026-08-05).
    static constexpr Int ATTACK_KEYCODE = KEY_A;
    // Angriffs-/Trefferanimation (Nutzerbeobachtung: "beim Schlag erscheint kurz
    // der Punkt-Tile, bei Treffer danach kurz ein roter Doppelkreis", siehe
    // docs/combat_tile_identity_analysis.md Abschnitt 4). Original-Mechanismus
    // gilt fuer BEIDE Angriffsrichtungen (Spieler->Gegner: Z. 111/133,
    // Gegner->Spieler: Z. 169/187, siehe CombatState.last_enemy_attack_animations).
    // Original-Tile-IDs, keine hart kodierten Atlaspositionen (siehe
    // CombatTilesetBuilder.get_atlas_x_for_original_tile_id()).
    static constexpr Int ATTACK_MARKER_TILE_ID = 21;
    static constexpr Int HIT_MARKER_TILE_ID = 23;
    // Kein Original-Zeitwert belegt (BASIC POKE+SYS4361 ohne expliziten Delay) --
    // eigene UX-Ergaenzung, an dragon_lair_scene_view.gd::MARKER_DISPLAY_SECONDS
    // orientiert. Nutzerhinweis (2026-08-05): urspruenglich kuerzere Werte waren
    // kaum wahrnehmbar, deshalb deutlich verlaengert.
    static constexpr double ATTACK_MARKER_DISPLAY_SECONDS = 0.4;
    static constexpr double HIT_MARKER_DISPLAY_SECONDS = 0.5;
    // Sumpfgas im Kampf (Z. 273 "H=PEEK(P):POKEP,23:POKE51223,13:SYS4361"):
    // dasselbe Markerzeichen wie der Treffer-Doppelkreis, aber auf dem Feld des
    // SPIELERS und in Hellgruen -- 51223 ist die Farbtabellenzelle der Kachel 23
    // ($C800+23), nicht eine Bildschirmzelle. Die Standzeit ist im Original kein
    // eigener Wert (der Marker steht, solange BASIC vier Anweisungen abarbeitet);
    // uebernommen wird deshalb die bereits etablierte Trefferdauer, siehe
    // docs/combat_swamp_gas_analysis.md Abschnitt 4.3.
    static constexpr Int POISON_MARKER_COLOR_INDEX = 13;
    // Zweite Meldung des Sumpfgasblocks (Z. 273), hellgruen wie "SUMPFGAS!"
    // selbst ({99} = C64-Farbe 13). Steht hier und nicht in
    // IngameScreen._LINE_COLOR_OVERRIDES, weil dasselbe Wort im Dungeon aus
    // einer anderen Originalzeile kommt (DungeonTrapData.MSG_POISONED) und dort
    // nicht mitgefaerbt werden darf.
    inline static const String POISON_MESSAGE_TEXT = "VERGIFTET!"_s;
    // Original-Zaubertaste (Aufgabenstufe 3, siehe docs/combat_magic_analysis.md
    // Abschnitt 2, Z. 83 "IFU$="Z"THEN..."). Zauberwahl ueber Buchstaben A-P
    // (Z. 293), identisch zum physischen KEY_A..KEY_P-Bereich in Godot.
    static constexpr Int SPELL_MENU_KEYCODE = KEY_Z;
    static constexpr Int SPELL_LETTER_MIN = KEY_A;
    static constexpr Int SPELL_LETTER_MAX = KEY_P;
    // Original-Taste "W" fuer WAFFE BENUTZEN (DDD-Quellcode.bas Z. 82
    // "IFU$="W"THENGOSUB232:GOTO153" -- identische Subroutine GOSUB232 wie auf
    // der Weltkarte, siehe _perform_weapon_change()-Klassendoku). Buchstaben
    // A-S (19 Eintraege) waehlen die Waffe ueber deren W$()-Tabellenindex 0-18
    // (Z. 232-234).
    static constexpr Int WEAPON_MENU_KEYCODE = KEY_W;
    static constexpr Int WEAPON_LETTER_MIN = KEY_A;
    static constexpr Int WEAPON_LETTER_MAX = KEY_S;
    // Original-Taste `I` fuer die Inventur (Z. 84
    // `IFU$="I"THENGOSUB540:GOTO153`) -- dasselbe Unterprogramm GOSUB540 wie in
    // der Erkundung (Z. 26). Die Kette endet nicht auf einem eigenen `RETURN`:
    // Z. 566 springt mit `GOTO475` in den Statuskastenaufbau, Z. 475 weiter mit
    // `GOTO466`, und erst Z. 470 kehrt zurueck -- auf das `GOTO153` der Zeile 84.
    // Der Kampfzug ist damit verbraucht (siehe
    // docs/combat_turn_head_analysis.md Abschnitt 4).
    static constexpr Int INVENTORY_KEYCODE = KEY_I;
    // Original-Taste `_` fuer die Pause (Z. 85 `IFU$="_"THENGOSUB457:GOTO153`) --
    // dieselbe Taste und dieselbe Anzeige wie auf der Weltkarte (Z. 31).
    static constexpr Int PAUSE_KEYCODE = KEY_MINUS;
    // Original-Eingabeaufforderungen mit trailing Space (DDD-Quellcode.bas
    // Z. 102 "PRINT"-RICHTUNG? ";", Z. 232 "PRINT"-WELCHE? (A-S) ";") -- der
    // Leerraum ist Teil der Originalzeile, direkt gefolgt vom eingegebenen
    // Buchstaben/Richtungsnamen (siehe append_movement_result()-Aufrufe unten).
    // Farbe (gelb) kommt aus IngameScreen._LINE_COLOR_OVERRIDES, Schluessel
    // muss exakt uebereinstimmen.
    inline static const String ATTACK_DIRECTION_PROMPT = "-RICHTUNG? "_s;
    inline static const String SPELL_DIRECTION_PROMPT = "-RICHTUNG? "_s;
    inline static const String SPELL_SELECTION_PROMPT = "-WELCHER? "_s;
    // Z. 314/315 `PRINT"{9E}-WIEVIEL? ";:PRINT"{1F}000{9D}{9D}{9D}";` --
    // dieselbe Abfrage wie auf der Weltkarte, denn `GOSUB291` ist EINE
    // Unterroutine fuer beide (Z. 25 `H=0`, Z. 83 `H=1`).
    inline static const String HEAL_AMOUNT_PROMPT = "-WIEVIEL? "_s;
    static constexpr Int HEAL_AMOUNT_DIGITS = 3;
    inline static const String WEAPON_LETTER_PROMPT = "-WELCHE? (A-S) "_s;
    // Z. 240 `PRINT"{9E}-SCHILD? (J/N) {05}{C7}{9D}";` (Abweichung Nr. 202).
    inline static const String SHIELD_PROMPT = "-SCHILD? (J/N) "_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    // Z. 103 bzw. Z. 294 -- die Meldungen der beiden abgelaufenen Zwischenabfragen.
    inline static const String DIRECTION_TIMEOUT_TEXT = "KEINE"_s;
    inline static const String SPELL_TIMEOUT_TEXT = "KEINER"_s;
    // Obergrenze fuer die Schleife. Das Original setzt in Z. 198
    // `POKE49279,FNR(6)+1`, also hoechstens 7 Runden; ein hoeherer Wert kaeme
    // nur aus einem Fehler, und eine Endlosschleife im Rundenkopf waere der
    // teuerste denkbare. Wird die Grenze erreicht, bricht die Schleife ab --
    // sichtbar im Debugoverlay, nicht stumm.
    static constexpr Int MAX_STUNNED_ROUNDS = 16;
    // Schrittklaenge halten den Zug nicht auf, weder eigene noch fremde.
    inline static const String ENEMY_STEP_SOUND = "world_combat_enemy_steps"_s;
    // **Vorgabe**, nicht Originalwert: 0,22 s (Auftraggeberentscheidung
    // 2026-08-06, bestaetigt am 2026-09-11 nach der Messung). Das gemessene
    // Original liegt bei **0,161 s** -- wer es will, traegt es in den
    // Projekteinstellungen unter `PROJECTILE_STEP_SETTING` ein.
    static constexpr double PROJECTILE_STEP_SECONDS = 0.22;
    // Der gemessene Originalwert, als benannte Zahl statt als Kommentar --
    // damit ein Prueffmass ihn gegen die Vorgabe halten kann und niemand ihn
    // fuer eine Schaetzung haelt (Nr. 518).
    static constexpr double PROJECTILE_STEP_SECONDS_ORIGINAL = 0.161;
    // Aenderbar ueber die Projekteinstellungen, analog zum Textaufbau
    // (`ddd/text_output/speed_factor`). Fehlt der Eintrag, bleibt es bei
    // `PROJECTILE_STEP_SECONDS` -- das Spiel laeuft also ohne Eintrag in
    // `project.godot`, und Tests setzen `projectile_step_seconds` direkt.
    //
    // Godot verwirft Kommentare in eigenen Abschnitten von `project.godot`,
    // sobald der Editor die Datei neu schreibt (Nr. 219.1). Die Zahlen stehen
    // deshalb hier und nicht dort.
    inline static const String PROJECTILE_STEP_SETTING = "ddd/combat/projectile_step_seconds"_s;

    Ref<IngameScreen> _ingame_screen;
    // Pausetaste (Z. 85 -> 457-459). Solange die Anzeige blinkt, nimmt der
    // Kampf keine andere Eingabe an.
    Ref<PauseBannerView> _pause_banner;
    Ref<TileMapLayer> _map_layer;
    Ref<TileMapLayer> _actor_layer;
    Ref<TileMapLayer> _effect_layer;
    Ref<GameStateData> _editor_preview_state;
    bool _is_transitioning = false;
    Ref<RandomNumberGenerator> _rng;
    // true zwischen Angriffstaste und Richtungswahl (Analyse Abschnitt 3.1:
    // "ATTACKE" / "-RICHTUNG? "-Zwischenschritt).
    bool _awaiting_attack_direction = false;
    // true zwischen Zaubertaste und Buchstabenwahl, bzw. zwischen gewaehltem
    // Richtungszauber und Richtungswahl (Aufgabenstufe 3, siehe
    // docs/combat_magic_analysis.md Abschnitt 2: "ZAUBERSPRUCH"/"-WELCHER? "
    // bzw. "-RICHTUNG? "-Zwischenschritt, identisch zum Angriffsablauf).
    bool _awaiting_spell_selection = false;
    bool _awaiting_spell_direction = false;
    // true zwischen Waffentaste "W" und Buchstabenwahl (Original GOSUB232, siehe
    // _perform_weapon_change()-Klassendoku).
    bool _awaiting_weapon_letter = false;
    // Z. 241-243: die Schildrueckfrage steht offen (Abweichung Nr. 202). Eigenes
    // Feld statt eines Zustands in `_awaiting_weapon_letter`, weil die beiden
    // verschieden ticken: die Buchstabenabfrage laeuft in eine Zeitgrenze
    // (Z. 233 `IFZ<600`), die Schildfrage nicht.
    bool _awaiting_shield_answer = false;
    // Leerlaufzaehler der Kampfschleife. Das Original fuehrt in JEDER
    // Eingabeschleife ein eigenes `Z`, und die drei Schleifen des Taktikkampfs
    // zaehlen nicht gleich schnell (Herkunft der Werte siehe
    // RoundTimerService-Klassendoku):
    //
    //   Z.  74/75   Befehlseingabe      753 Jiffies  gemessen  -> "WARTEN..."
    //   Z. 103/104  Richtungsabfrage    753 Jiffies  Naeherung -> "KEINE"
    //   Z. 233/292  Buchstabenabfrage  1233 Jiffies  gemessen  -> Vorgabewaffe/"KEINER"
    //
    // Die Richtungsabfrage traegt den Wert der Befehlseingabe, weil sie
    // dieselbe zweizeilige Bauform hat und nur 29 Zeilen entfernt steht; die
    // Buchstabenabfrage ist einzeilig, steht 160 Zeilen weiter hinten und ist
    // deshalb eigens gemessen worden.
    //
    // Ein Timer genuegt: das Original benutzt dieselbe Variable, und es kann
    // immer nur eine der drei Schleifen aktiv sein. Die Dauer wird deshalb bei
    // jedem Fortschritt aus dem aktuellen Eingabezustand nachgezogen.
    Ref<RoundTimerService> _round_timer;
    // Schreibgeschuetzte Inventuranzeige (Taste `I`, Original GOSUB540). Wird
    // erst bei der ersten Nutzung erzeugt, wie in Dungeon3DController und
    // WorldMapView -- dieselbe Klasse, dieselben sechs Seiten, nur ein anderer
    // Ruecksprung.
    Ref<InventoryOverviewMenu> _inventory_overview_menu;
    // true zwischen gelungener WUNDERHEILUNG und der dritten Ziffer
    // (Original Z. 314-318). Der Gegnerzug haengt so lange fest -- siehe
    // CombatState.complete_variable_heal().
    bool _awaiting_heal_amount = false;
    String _heal_amount_buffer;
    // Das Ergebnis des letzten Kampfabschlusses (Testzugriff ueber
    // get_pending_completion_result()).
    //
    // Hier stand bis zum 2026-09-06 zusaetzlich `_awaiting_completion_confirmation`
    // -- ein Wartezustand nach Sieg/Niederlage ohne Originalvorbild. Er ist mit
    // Abweichung Nr. 262 entfallen: `twna` Z. 258 kehrt ohne Tastendruck in die
    // Weltkartenschleife zurueck.
    Ref<CombatCompletionResult> _pending_completion_result;
    // Szenenpfad fuer die Rueckkehr nach Sieg/erfolgreicher Flucht, aus
    // CombatState.return_scene uebernommen (siehe dortige Klassendoku) --
    // Weltkarte ODER die urspruengliche Dungeonszene, je nach Ausloeser. Default
    // bleibt die Weltkarte fuer den Fall, dass _handle_combat_completion() aus
    // irgendeinem Grund nicht vorher aufgerufen wurde.
    String _pending_return_scene;
    Ref<OriginalAudioController> _audio_controller;
    // Verhindert, dass `resolve_stunned_turns()` sich selbst wieder aufruft --
    // `_perform_player_action()` ruft es am Ende auf, und das steckt mitten in
    // der Schleife.
    bool _resolving_stunned_turns = false;
    // Zwischen zwei betaeubten Runden laufen Bahnen und Klaenge der vorigen erst
    // zu Ende (Nr. 390) -- im Original geschieht alles nacheinander. Tests, die
    // nur den Zustand pruefen, schalten das Warten ab.
    bool stunned_rounds_wait = true;
    // Der Spieler ist betaeubt und die naechste Runde kommt gleich von selbst:
    // solange nimmt der Kampf keine Taste an.
    bool _awaiting_stunned_round = false;
    // Richtung oder Heilmenge, schon waehrend Pause und Zauberklang getippt.
    Ref<TypedAheadKeys> _typed_answer;
    // Bis wann der laufende Zug Bahnen zeigt oder klingt (Nr. 386), in
    // Millisekunden der Laufzeituhr. Bis dahin gibt es weder Cursor noch Taste
    // noch Szenenwechsel.
    Int _turn_ends_at_msec = 0;
    // Ein getoeteter Gegner bleibt stehen, bis das Geschoss bei ihm ist
    // (Nr. 386): der Zustand kennt ihn schon nicht mehr, das Bild raeumt ihn
    // erst nach der Bahn -- im Original steht er bis Z. 133 auf seinem Feld.
    TypedArray<Vector2i> _falling_cells;
    // Ein einzelnes Zwischenfeld der Geschossbahn (Analyse
    // docs/combat_message_flow_analysis.md Abschnitt 10, Z. 179-181): kurz den
    // Markerpunkt zeigen, danach das Feld wieder freigeben. Kuerzer als
    // ATTACK_MARKER_DISPLAY_SECONDS -- ein Flug ueber mehrere Felder soll sich
    // wie eine Bewegung anfuehlen, nicht wie mehrere Einzelangriffe. Original
    // nutzt je Gegnertyp unterschiedliche Markerzeichen/-farben (Z. 169-177);
    // hier bewusst durchgehend das bereits etablierte ATTACK_MARKER_TILE_ID,
    // solange die Zeichenzuordnung nicht aufgeloest ist (siehe Analyse
    // Abschnitt 10, "Bekannte Ungenauigkeiten").
    //
    // Nutzerkorrektur 2026-08-06: 0.08 s war zu schnell -- der gelbe Punkt war
    // als Bewegung von Feld zu Feld nicht mehr zu verfolgen. Das Original hat
    // fuer den Spielerschuss eine echte Verzoegerungsschleife
    // (`ddd.twna.prg` Z. 282: `POKEH,21:SYS4361:POKEH,HQ:FORJ=0TO20:NEXT`),
    // die gegnerische Bahn (Z. 116-119) laeuft **ohne** Warteschleife allein im
    // Takt von `SYS4361`.
    //
    // **Gemessen** (Nr. 518, zyklengenau im laufenden `twna`): ein Feld Hinflug
    // (Z. 116-119) dauert 0,161 s, ein Feld Rueckflug (Z. 282/283) 0,12 s. Nr. 260.6
    // nannte 0,09 s, dort fehlten Z. 118/119 und der Ruecksprung.
    //
    // **Der Wert selbst bleibt eine bewusste Abweichung** (Auftraggeber,
    // 2026-08-06 und 2026-09-11).
    // Abweichung Nr. 288: laeuft gerade ein Geschoss-/Zauberflug, nimmt der
    // Kampfbildschirm KEINE Taste an.
    //
    // Das Original kann das gar nicht anders: die Bahnschleife Z. 110-121 (und
    // die Nachschleife Z. 281-283) enthaelt **kein einziges `GET`** -- waehrend
    // der Marker Feld fuer Feld weiterwandert, wird nicht gelesen. Und Z. 153
    // raeumt am Zugende mit `POKE198,0` den Tastaturpuffer, sodass auch
    // waehrenddessen gedrueckte Tasten verfallen.
    //
    // Am Geraet gemeldet (2026-09-08): "ich kann mich schneller als die
    // Geschosse und Zauber bewegen ... das ist ein rundenbasiertes Spiel und
    // kein Jump and Run." Am laufenden Port nachgemessen: zehn Frames nach dem
    // Angriff -- mitten im 0,4-s-Marker -- brachte eine Richtungstaste die Figur
    // von (5|9) nach (5|8).
    bool _attack_animation_running = false;
    // Die tatsaechlich gefahrene Schrittdauer. **Nicht durch die Konstante
    // ersetzen** -- sie ist nur noch die Vorgabe.
    double projectile_step_seconds = PROJECTILE_STEP_SECONDS;

    CombatFieldController();
    void _ready() override;
    bool _encounter_sound_already_played();
    void _process(double delta) override;
    double _current_timeout_seconds();
    void _advance_round_timer(double delta);
    void _resolve_round_timeout();
    Ref<RoundTimerService> get_round_timer();
    void _ensure_audio_controller();
    void _play_sound_event(String event_id);
    void _play_turn_sound_events(
        Ref<CombatActionResult> result, Ref<CombatState> combat, TypedArray<String> extra_events = TypedArray<String>(),
        double player_delay_seconds = 0.0, double enemy_delay_seconds = 0.0);
    Task<void> _play_delayed_sound_chain(TypedArray<String> events, double delay_seconds);
    void _play_sound_events(TypedArray<String> events);
    Ref<SwampGasResult> _roll_turn_start_swamp_gas();
    TypedArray<String> _swamp_gas_sound_events(Ref<SwampGasResult> gas);
    void _show_turn_start_swamp_gas(Ref<SwampGasResult> gas, double marker_delay_seconds = 0.0);
    Task<void> _play_poison_marker(Vector2i position, double delay_seconds = 0.0);
    void set_rng(Ref<RandomNumberGenerator> rng);
    bool is_transitioning_to_overworld();
    Ref<IngameScreen> get_ingame_screen();
    Ref<TileMapLayer> get_map_layer();
    Ref<TileMapLayer> get_actor_layer();
    Dictionary prepare_death_viewport();
    void _bind_status_panel();
    void _ensure_active_combat();
    void _draw_combat_field();
    void _configure_layers();
    void _leave_field_to(TypedArray<Ref<CombatActorState>> standing);
    void _draw_terrain(Ref<CombatMapData> map_data);
    void _draw_actor(Ref<CombatActorState> actor);
    void _show_encounter_message();
    TypedArray<String> _build_equipment_lines(Ref<CharacterData> character);
    TypedArray<String> _build_encounter_attack_lines(Ref<WorldEncounterData> encounter);
    void _unhandled_input(Ref<InputEvent> event) override;
    bool _is_fresh_key_press(Ref<InputEvent> event);
    bool _must_reload(Ref<CombatState> combat);
    void _give_up_direction();
    void _complete_spell_direction(Vector2i direction);
    Ref<CombatState> _get_active_combat();
    Vector2i _direction_from_input(Ref<InputEvent> event);
    bool _is_wait_input(Ref<InputEvent> event);
    bool _is_attack_input(Ref<InputEvent> event);
    bool _is_spell_menu_input(Ref<InputEvent> event);
    bool _is_inventory_input(Ref<InputEvent> event);
    void _open_inventory_overview();
    void _on_inventory_overview_closed();
    Int _spell_id_from_input(Ref<InputEvent> event);
    bool _is_weapon_menu_input(Ref<InputEvent> event);
    void _handle_shield_prompt_input(Ref<InputEvent> event);
    bool is_shield_prompt_open();
    Int _weapon_index_from_input(Ref<InputEvent> event);
    void _perform_weapon_change(Int weapon_index);
    Ref<CombatAction> _build_attack_action(Ref<CombatState> combat, Vector2i direction);
    Int _attack_action_type(Ref<CombatState> combat);
    Ref<CombatAction> _build_move_action(Ref<CombatState> combat, Vector2i direction);
    void _begin_heal_amount_input_if_pending(Ref<CombatState> combat);
    String _format_heal_amount(String buffer);
    void _handle_heal_amount_input(Ref<InputEvent> event);
    void _redraw_heal_amount();
    void _complete_heal(Int amount);
    Ref<CombatAction> _build_cast_spell_action(Ref<CombatState> combat, Int spell_id, Vector2i direction);
    Ref<CombatAction> _build_wait_action(Ref<CombatState> combat);
    Int resolve_stunned_turns();
    Task<void> _run_stunned_turns();
    bool _has_stunned_round();
    bool _is_stunned(Ref<CombatState> combat);
    Ref<CombatAction> _build_pass_action(Ref<CombatState> combat);
    void _consume_turn_without_action(bool show_result_messages = false);
    void _perform_player_action(Ref<CombatAction> action, bool skip_result_messages = false, Callable resolver = Callable());
    void _show_action_messages(Ref<CombatActionResult> result, TypedArray<String> enemy_turn_messages, bool skip_result_messages = false);
    void _pause_reveal_until(double moment_seconds);
    void _append_with_color_spans(TypedArray<String> lines, Array spans);
    void _show_escape_messages(Ref<CombatActionResult> result);
    String _direction_name(Vector2i direction);
    String _attack_direction_name(Vector2i direction);
    double _player_animation_seconds(Ref<CombatAction> action, Ref<CombatActionResult> result);
    double _player_sound_delay_seconds(Ref<CombatAction> action, Ref<CombatActionResult> result);
    double _area_strike_seconds(Ref<CombatActionResult> result, Int index);
    double _concentration_seconds(Ref<CombatActionResult> result);
    double _seconds_before_flight(Ref<CombatActionResult> result);
    double _cast_sound_seconds(Ref<CombatActionResult> result);
    double _enemy_animation_seconds(Ref<CombatState> combat);
    double _enemy_impact_seconds(Ref<CombatState> combat);
    Task<void> _play_turn_animations(Ref<CombatAction> action, Ref<CombatActionResult> result, Ref<CombatState> combat);
    Int _leading_poison_ticks(Ref<CombatState> combat);
    Task<void> _play_enemy_only_animations(Ref<CombatState> combat);
    void _replay_typed_answer();
    void _hold_turn_for(double seconds);
    double _remaining_turn_seconds();
    double seconds_until_turn_end();
    Task<void> _wait_for_turn_end();
    double _turn_seconds(
        Ref<CombatAction> action, Ref<CombatActionResult> result, Ref<CombatState> combat,
        TypedArray<String> extra_events = TypedArray<String>());
    double _enemy_turn_seconds(Ref<CombatState> combat, TypedArray<String> extra_events = TypedArray<String>());
    double _sound_seconds(TypedArray<String> events);
    TypedArray<Ref<CombatActorState>> _visible_enemies(Ref<CombatState> combat);
    void _keep_falling_enemies(TypedArray<Ref<CombatActorState>> standing, Ref<CombatState> combat);
    void _clear_fallen_enemy(Vector2i cell);
    void _clear_fallen_enemies();
    Task<void> _run_player_attack_animation(Ref<CombatAction> action, Ref<CombatActionResult> result, Ref<CombatState> combat);
    Task<void> _run_area_strikes(Ref<CombatActionResult> result, Int color_index, Int tile_id);
    Task<void> _run_enemy_attack_animations(Ref<CombatState> combat, Int first = 0, Int last = -1);
    void _load_projectile_settings();
    Task<bool> _play_projectile_step(Vector2i cell, Int color_index = -1, Int tile_id = ATTACK_MARKER_TILE_ID);
    Task<bool> _play_marker_animation(Vector2i target, bool will_hit, Int color_index = -1, Int tile_id = ATTACK_MARKER_TILE_ID);
    bool _attack_result_was_hit(Ref<CombatActionResult> result);
    void _show_effect_tile(Vector2i position, Int original_tile_id, Int color_index = -1);
    void _clear_effect_tile(Vector2i position);
    Task<bool> _wait_seconds(double seconds);
    void _handle_combat_completion(Ref<CombatState> combat);
    Ref<CombatCompletionResult> get_pending_completion_result();
    String get_pending_return_scene();
    Task<void> _confirm_combat_completion();
    bool _is_pause_input(Ref<InputEvent> event);
    bool is_paused();
    Ref<InventoryOverviewMenu> get_inventory_overview_menu();
    Ref<PauseBannerView> get_pause_banner();
    void _begin_pause();
    void _resume_from_pause(Ref<InputEvent> event);
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _update_debug_text();
    TypedArray<String> _describe_equipment(Ref<CharacterData> character);
    TypedArray<String> _describe_ranged_state(Ref<CombatState> combat);
    TypedArray<String> _describe_magic_state(Ref<CombatState> combat);
    String _phase_name(Int phase);
    String _describe_last_action(Ref<CombatActionResult> result);
    bool _is_debug_return_input(Ref<InputEvent> event);
    void perform_debug_return();
    void _perform_debug_return();
    void _perform_scene_transition(String scene_path);
    void _consume_input();
    Ref<GameStateData> _get_game_state();
};

}  // namespace ddd
