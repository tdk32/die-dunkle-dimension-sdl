// Uebersetzt aus scripts/map/world_map_view.gd
#pragma once

#include "engine/engine.h"
#include "game/locations/location_farewell_pause.h"
#include "game/world/world_search_dot_cadence.h"

namespace ddd {

class CharacterData;
class GameStateData;
class HeldStepPacer;
class IngameScreen;
class InventoryOverviewMenu;
class MapData;
class PauseBannerView;
class RoundTimerService;
class SaveLoadController;
class TypedAheadKeys;
class WorldCatapultResult;
class WorldEncounterData;
class WorldEncounterRoller;
class WorldLavaResult;
class WorldMonsterSlot;
class WorldMonsterState;
class WorldPlayer;
class WorldTurnProcessor;
class WorldTurnResult;
class WorldViewportRenderer;

// Normale Aussenweltansicht fuer den technischen Kartenprototyp.
// Laedt die Projekt-Worldmap, rendert den originalen 11x11-Viewport und
// synchronisiert erfolgreiche Rasterbewegung mit GameState. Nutzt
// IngameScreen als zentrale Layoutkomponente (siehe
// docs/ingame_screen_implementation.md); kennt selbst keine konkreten
// Pixelpositionen. WorldMapDebugView (Vollkartenansicht) nutzt weiterhin
// die alte flache Knotenstruktur ohne IngameScreen -- beide Pfade bleiben
// nebeneinander bestehen (siehe _ready()).
class WorldMapView : public Node2D {
    DDD_CLASS(WorldMapView, Node2D)
public:
    // Ergebnis-Codes fuer den Versuch, den aktuellen Weltort zu betreten.
    // Original-Taste: B (docs/location_entry_analysis.md Abschnitt 1 und 3).
    inline static const String ENTER_RESULT_ENTERED = "entered"_s;
    // Dieselbe Taste bedient auch den Fahrzeugwechsel (Z. 389-423, siehe
    // docs/ship_system_analysis.md Abschnitt 1.1): wer auf etwas sitzt, steigt
    // ab; wer auf einem abgestellten Fahrzeug steht, steigt auf; erst danach
    // kommt der Ortszugang.
    inline static const String ENTER_RESULT_BOARDED = "boarded"_s;
    inline static const String ENTER_RESULT_DISEMBARKED = "disembarked"_s;
    inline static const String ENTER_RESULT_NOT_A_LOCATION = "not_a_location"_s;
    inline static const String ENTER_RESULT_NOT_IMPLEMENTED = "not_implemented"_s;
    inline static const String ENTER_RESULT_WRONG_TRAVEL_MODE = "wrong_travel_mode"_s;
    inline static const String ENTER_RESULT_ALREADY_TRANSITIONING = "already_transitioning"_s;
    inline static const String ENTER_RESULT_ENCOUNTER_IN_PROGRESS = "encounter_in_progress"_s;
    inline static const String ENTER_RESULT_PLAYER_DEAD = "player_dead"_s;
    // Zielszene fuer eine ausgeloeste Zufallsbegegnung (Aufgabenstufe 3, siehe
    // docs/combat_field_implementation.md). Statisches Kampffeld -- keine
    // Kampfmechanik.
    inline static const String COMBAT_FIELD_SCENE_PATH = "res://scenes/combat/combat_field.tscn"_s;
    // Inventarmenue (Auftrag "Inventar- und Ausruestungssystem", siehe
    // docs/inventory_system_analysis.md Abschnitt 2: Original-Taste `I`).
    // Z. 232/247: die Ueberschrift haengt sich OHNE Zeilenumbruch an die
    // stehende Cursorzeile ("▶WAFFE BENUTZEN"), die Eingabeaufforderung darunter
    // traegt den Cursor selbst (`{05}{C7}{9D}`). Wortgleich mit `twnm`/`twnp`
    // Z. 3000/3100, siehe Dungeon3DController.
    inline static const String MSG_WEAPON_HEADER = "WAFFE BENUTZEN"_s;
    inline static const String MSG_ARMOR_HEADER = "RÜSTUNG ANLEGEN"_s;
    inline static const String WEAPON_LETTER_PROMPT = "-WELCHE? (A-S) "_s;
    // Z. 240 `PRINT"{9E}-SCHILD? (J/N) {05}{C7}{9D}";` (Abweichung Nr. 202).
    inline static const String SHIELD_PROMPT = "-SCHILD? (J/N) "_s;
    inline static const String ARMOR_LETTER_PROMPT = "-WELCHE? (A-G) "_s;
    // Z. 234 `IFU$<"A"ORU$>"S"`, Z. 249 `IFU$<"A"ORU$>"G"`.
    static constexpr Int WEAPON_LETTER_MIN = KEY_A;
    static constexpr Int WEAPON_LETTER_MAX = KEY_S;
    static constexpr Int ARMOR_LETTER_MIN = KEY_A;
    static constexpr Int ARMOR_LETTER_MAX = KEY_G;
    // `SHIELD` ist die Rueckfrage aus Z. 240 (Abweichung Nr. 202), am ENDE des
    // Enums, damit die Zahlenwerte von WEAPON/ARMOR gleich bleiben. Sie zaehlt
    // bewusst NICHT als `is_equipment_prompt_open()`: Z. 241/243 fuehren keinen
    // `Z`-Zaehler, die Frage hat also weder Zeitablauf noch die langsamere
    // Buchstaben-Taktung der Z. 233/248.
    struct EquipmentPrompt {
        static constexpr Int NONE = 0;
        static constexpr Int WEAPON = 1;
        static constexpr Int ARMOR = 2;
        static constexpr Int SHIELD = 3;
        static const Dictionary& dictionary();
    };
    // Z. 33 `PRINT"WIE BITTE..?{13}":GOTO4` -- die Sammelantwort der
    // Hauptschleife auf jede unbekannte Taste und zugleich das Ziel der
    // Voraussetzungspruefungen von `L` (Z. 43) und `H` (Z. 40). Ohne `SYS5681`
    // davor, haengt sich also wie "WARTEN..." an die Cursorzeile an.
    // `WorldFlightService.UNKNOWN_COMMAND_TEXT` ist derselbe Text.
    static const String& UNKNOWN_COMMAND_TEXT();
    // Speicherdialog, `ddd.twna.prg` Z. 460/462. Wortlaut aus dem Detokenisat;
    // zum Umfang siehe die Klassendoku von _save_current_game().
    inline static const String SAVE_PROMPT_HEADLINE = "ABSPEICHERN"_s;
    inline static const String SAVE_PROMPT_TURNS_PREFIX = "BISHER"_s;
    inline static const String SAVE_PROMPT_TURNS_SUFFIX = "ZÜGE GESPIELT."_s;
    // G64 Z. 614: `SYS5681:SYS5681:PRINT"   SPEICHERE":SYS5681:PRINT"  SPIEL NR. "U$`
    //
    // **KORRIGIERT 2026-08-26 (Abweichung Nr. 194).** Hier stand
    // `"OK, SPEICHERE..."` -- der Text UNSERER Auflage (Z. 462), obwohl die
    // Speicherplatzabfrage daneben längst der G64 folgte. Die G64 meldet
    // anders, eingerückt und in Weiß, und setzt eine Leerzeile davor. Der
    // Kommentar an der Druckstelle behauptete schon die G64-Fassung; nur der
    // Text war stehengeblieben.
    //
    // Die führenden Leerzeichen stehen so im Original -- das Textfenster ist
    // ein Zeichenraster, sie rücken die Meldung ein.
    inline static const String SAVE_IN_PROGRESS_MESSAGE = "   SPEICHERE"_s;
    // **Porterfindung, kein Originaltext** (Abweichung Nr. 133). Das Original
    // kennt diese Meldung nicht: `ABSPEICHERN` haengt in `twna` Z. 389 am
    // Tastenverteiler, und die Zustaende, gegen die hier gesperrt wird
    // (laufender Szenenwechsel, offene Ausruest-/Inventarabfrage, laufende
    // Begegnung, toter Spieler), gibt es dort so nicht -- die Eingabeschleife
    // des Originals ist linear. Ein Grep ueber alle achtzehn Treiber findet
    // `MÖGLICH` nur zweimal, beide Male in Stadtgespraechen (`twnc` Z. 2016,
    // `twnj` Z. 4021).
    //
    // Sie steht trotzdem, weil der Port die Zustaende hat und der Spieler sonst
    // keine Rueckmeldung auf seinen Tastendruck bekaeme. Zwei Dinge macht sie
    // deshalb wie jede echte Meldung: sie ist an den 16 Zeichen des
    // Meldungsfensters vorgebrochen (als ein Stueck von 30 Zeichen zerschnitt
    // `IngameScreen._wrap_to_width()` sie zeichenweise zu
    // `SPEICHERN HIER N` / `ICHT MOEGLICH.`), und sie schreibt das Ö als Ö --
    // bis zum 2026-08-21 stand hier die ASCII-Umschrift `MOEGLICH`, dieselbe
    // Falle wie bei den Gegnernamen (Nr. 106) und den Raengen (Nr. 131).
    inline static const String SAVE_BLOCKED_MESSAGE = "SPEICHERN HIER\nNICHT MÖGLICH."_s;
    // Ebenfalls Porterfindung, ebenfalls Nr. 133. Das Original hat keinen
    // Fehlerpfad: `twna` Z. 462 schreibt mit `OPEN`/`PRINT#`/`CLOSE` und prueft
    // nichts. Als ein Stueck von 25 Zeichen erschien der Satz als
    // `SPEICHERSTAND FE` / `HLERHAFT.`.
    inline static const String SAVE_FAILED_MESSAGE = "SPEICHERSTAND\nFEHLERHAFT."_s;
    // Speicherplatzabfrage, aus der G64-Auflage uebernommen (Nutzerentscheidung
    // 2026-08-19, siehe docs/original_edition_comparison.md Abschnitt 3.1):
    //
    //   twna 612 PRINT"WÄHLE EINE NR.":…PRINT"VON 0 BIS 9   "
    //   twna 613 GETU$:IFU$<"0"ORU$>"9"GOTO613
    //   twna 614 …PRINT"   SPEICHERE":…PRINT"  SPIEL NR. "U$
    //
    // Unsere Auflage fragt statt dessen nur nach RETURN und kennt einen
    // einzigen Speicherstand. Die beiden Diskettenwechselzeilen der G64
    // (Z. 610/611) entfallen hier weiter -- sie waren schon 2026-08-16 als
    // nicht befolgbar gestrichen, siehe die Klassendoku von
    // _save_current_game().
    inline static const String SAVE_PROMPT_SLOT_QUESTION = "WÄHLE EINE NR."_s;
    inline static const String SAVE_PROMPT_SLOT_RANGE = "VON 0 BIS 9"_s;
    // G64 Z. 614 zweiter Teil: `PRINT"  SPIEL NR. "U$` -- zwei führende
    // Leerzeichen, damit die Zahl unter dem "SPEICHERE" steht.
    inline static const String SAVE_SLOT_MESSAGE_PREFIX = "  SPIEL NR. "_s;
    // Z. 441 `PRINT"{9E}-RICHTUNG? {05}{C7}{9D}";` -- die Katapultabfrage,
    // gelb, mit einem abschliessenden Leerzeichen vor dem Cursor (Nr. 308c).
    inline static const String CATAPULT_PROMPT = "-RICHTUNG? "_s;
    // Z. 391 `PRINT"BETRETE ";`. Byte-genau aus `ddd.twna.prg`:
    // `42 45 54 52 45 54 45 20` -- das abschliessende Leerzeichen gehoert zum
    // Literal, die Ortsart haengt sich unmittelbar daran. Vor der Ausgabe steht
    // KEIN `SYS5681`, die Ansage haengt sich also wie "WARTEN..." an die
    // stehende Cursorzeile aus Z. 9.
    inline static const String ENTER_ANNOUNCEMENT_PREFIX = "BETRETE "_s;
    // Z. 402 `FORI=0TO2E3:NEXT`, **im laufenden Treiber gemessen 2026-08-30**:
    // 1262 Jiffies auf 10 Laeufe = 126,2 (Herleitung siehe
    // `location_entry_delay_seconds`).
    //
    // **Korrigierter Rahmenabzug 2026-09-04 (Abweichung Nr. 245).** Hier standen
    // 125,88 -- der Messrahmen war mit 0,32 Jiffies je Wiederholung abgezogen,
    // und der Wert enthielt die INNERE Schleife des Rahmens mit. Nachgemessen ist
    // das aeussere `NEXT` allein (`FORQ=1TO2000:NEXT` = 126 Jiffies in `twnp`)
    // und kostet 0,063: 126,2 - 0,063 = **126,137** Jiffies bei 60 Hz.
    //
    // **Bewusst kuerzer** (Abweichung Nr. 403, Auftraggeberentscheidung
    // 2026-12-25): der Port wartet 0,5 s, genauso lange wie beim Verlassen.
    static constexpr double ENTER_ANNOUNCEMENT_DELAY_SECONDS = LocationFarewellPause::SECONDS;
    // Anzeigedauer des Ereignismarkers. Das Original hat hier **keine**
    // Warteschleife: `GOSUB591`/`592` setzen nur SID-Register und kehren
    // sofort zurueck (`twna` Z. 591/592), der Marker steht also nur so lange,
    // wie die beiden PRINT-Zeilen bis zum `POKE892,H:SYS4361` brauchen.
    //
    // **Wie lange das ist, ist seit 2026-08-29 gemessen** (Abweichung Nr. 232,
    // im Programmmodus nachgemessen mit Nr. 233), im laufenden `twna` per `TI`
    // ueber 100 Wiederholungen der Folge aus Z. 266 (`SYS5681` +
    // `PRINT"VERGIFTET!"` + `SYS4361`):
    //
    //   317 Jiffies / 100 = 3,17 Jiffies = **0,053 s**
    //
    // Die Einzelteile stuetzen das: `SYS5681` = 1,510 Jiffies (0,0252 s),
    // `SYS4361` = 1,440 Jiffies (0,0240 s), je ueber 200 Wiederholungen.
    // Anders als die BASIC-Schleifen sind diese drei Werte im Direkt- und im
    // Programmmodus gleich (319/299/288 gegen 317/302/288).
    //
    // Der Port zeigt den Marker also rund **zehnmal so lange** wie das
    // Original. Das ist eine bewusste UX-Ergaenzung -- bei 0,053 s waeren es
    // drei Bilder, im Port praktisch unsichtbar --, dieselbe wie
    // CombatFieldController.HIT_MARKER_DISPLAY_SECONDS, von dort uebernommen.
    // Neu ist nur, dass der Originalwert jetzt danebensteht statt zu fehlen.
    static constexpr double EVENT_MARKER_DISPLAY_SECONDS = 0.5;
    // Die Markerfarbe unterscheidet das Ereignis -- dieselben Werte wie die
    // PETSCII-Steuerbytes der Meldungen (siehe _turn_message_color()):
    //
    //   259  POKE51223,13  "DAS GIFT WIRKT!"   hellgruen
    //   263  POKE51223, 3  "DU HUNGERST!"      cyan
    //   266  POKE51223,13  "VERGIFTET!"        hellgruen
    //   285  POKE51223,10  "LAVA VERBRENNT"    hellrot
    //
    // `SUMPFGAS!` (Z. 265) bekommt **keinen** Marker: die Zeile druckt nur
    // und prueft die Gewandtheit; erst Z. 266 -- also der tatsaechliche
    // Giftschaden -- setzt das Zeichen auf das Feld des Spielers.
    static constexpr Int POISON_MARKER_COLOR_INDEX = 13;
    static constexpr Int HUNGER_MARKER_COLOR_INDEX = 3;
    static constexpr Int LAVA_MARKER_COLOR_INDEX = 10;
    // Rundentimer/Auto-Wait (siehe
    // docs/original_round_timer_and_auto_wait_analysis.md).
    //
    // KORRIGIERT 2026-08-12: hier stand "Laeuft nur auf der Weltkarte
    // (originalgetreu)". Der Zaehler ist kein Weltkartenmerkmal -- dieselbe
    // Schleife steht in beiden Kampfsystemen, in der Dungeonerkundung und mit
    // den Grenzwerten 299/499 in jedem Ortstreiber (Analyse Abschnitt 4). Was
    // stimmt: die Schleifen zaehlen unabhaengig voneinander, ein Weltkartentimer
    // gehoert also beim Verlassen der Weltkarte pausiert -- und im Kampf durch
    // einen eigenen ersetzt.
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 124): hier stand "Der Kampftimer
    // fehlt im Port bislang ganz". Er ist gebaut, und nicht nur er: der Timer
    // laeuft in NEUN Controllern. Die Suite
    // `round_timer_reaches_every_game_loop` haelt die Liste vollstaendig.
    //
    // Dieser Timer pausiert automatisch, sobald ein Modus mit eigener Eingabeschleife aktiv ist
    // (Kampf/Tod/Szenenwechsel/Inventar/Zauberdialog), und wird beim
    // Rueckkehren aus einem solchen Modus sowie nach jeder verarbeiteten
    // Aussenwelt-Eingabe zurueckgesetzt (Original: `Z=0` bei jedem
    // Hauptschleifendurchlauf, `ddd.twna.prg` Z. 9).
    inline static const String WAIT_ORIGIN_MANUAL = "manual_wait"_s;
    inline static const String WAIT_ORIGIN_ROUND_TIMER = "round_timer_wait"_s;
    inline static const String WAIT_ORIGIN_MOVEMENT = "movement"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_ORIGIN_TRAVEL_MODE_CHANGE = "travel_mode_change"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    // Z. 426: `PRINT"SUCHEN";:FORI=1TO5:PRINT".";:WAIT2568,48:WAIT2568,12:NEXT`.
    // Punktzahl und Wartezeit sind beide belegt: die beiden WAIT auf `2568`
    // (= `$0A08`, Reihe 0 des animierten Wasserzeichens `$41`) haengen am
    // Wasser-Animations-IRQ, die Punkte kommen deshalb ABWECHSELND nach 1,0 s
    // und 2,2 s statt gleichmaessig. Herleitung und Messung:
    // docs/search_dot_delay_analysis.md, Umsetzung in WorldSearchDotCadence.
    // Bis 2026-08-09 stand hier eine geschaetzte, gleichmaessige Konstante von
    // 0,3 s.
    static constexpr Int SEARCH_DOT_COUNT = WorldSearchDotCadence::DOT_COUNT;
    // Zeit je Flugfeld. Wie bei der SUCHEN-Animation setzbar, damit Tests den
    // Ablauf ohne `await` durchlaufen koennen (bei `0.0` kein Timer).
    static constexpr double CATAPULT_STEP_DELAY_SECONDS = 0.12;
    // Zugverarbeitung (Nahrung/Hunger/Gift/Astralregeneration/Zaubereffekte,
    // Analyse Abschnitt 1) und anschliessende Begegnungspruefung (Analyse
    // Abschnitt 2) nach jeder erfolgreichen Bewegung. Loest eine Begegnung aus,
    // wird der Szenenwechsel zur Kampfvorbereitung angestossen und weitere
    // Eingabe gesperrt (siehe is_encounter_in_progress()).
    // Anteil der Schiffsschritte, die klingen: `twna` Z. 586
    // `IF(PEEK(49208)AND7)=.THEN…` -- nur jeder achte Schritt gibt einen Ton.
    static constexpr Int SHIP_STEP_SOUND_MASK = 7;
    // Die Wartezeit zwischen Ansage und Kampfbildschirm (Nr. 292). Kein
    // Naeherungswert: `twna` Z. 58 haengt in `FORI=5TO80:POKES+1,I:POKES+8,90-I:
    // NEXT`, und genau diese Schleife ist der Begegnungsklang. Ihre Dauer
    // rechnet `SidEffectRenderer` aus den am Original gemessenen
    // Schleifenlaengen aus -- im laufenden Treiber gemessen (Nr. 406):
    // `twna_l58.sweep_seconds = 0,8976 s`.
    //
    // Der Wert steht hier als Konstante und nicht als Aufruf des Renderers,
    // weil die Weltkarte sonst bei jeder Begegnung den ganzen Klang neu
    // aufbauen muesste, nur um seine Laenge zu erfahren; ein Pruefmass haelt
    // beide Zahlen zusammen.
    static constexpr double ENCOUNTER_ANNOUNCE_SECONDS = 0.8976;
    inline static const String ENCOUNTER_SOUND_EVENT = "world_combat_encounter_starts"_s;

    String map_path = "res://data/maps/world_map.json"_s;
    Int tile_size = 16;
    Int tileset_mode = 0;
    bool use_original_viewport = true;
    Ref<IngameScreen> _ingame_screen;
    // Dieselbe Rolle wie `DruidCottageController.flash_step_seconds` und
    // `CityController.search_dot_delay_seconds`: bei `0.0` setzt
    // `_play_event_marker()` den Marker und kehrt **ohne jedes `await`**
    // zurueck. Sonst bleibt nach jedem Test eine Coroutine haengen, die der
    // naechste `CACHE_MODE_IGNORE_DEEP`-Ladevorgang mit "Canceling suspended
    // execution … due to a script reload" abbricht -- und der Marker haengt
    // dann an der Uhr statt am Zug.
    double event_marker_display_seconds = EVENT_MARKER_DISPLAY_SECONDS;
    Ref<TileMapLayer> _tile_layer;
    Ref<TileMapLayer> _actor_layer;
    // Der Ereignismarker liegt auf einer eigenen Ebene ueber Terrain und
    // Spielerfigur -- dieselbe Bauform wie CombatEffectLayer im Kampf.
    Ref<TileMapLayer> _effect_layer;
    Ref<Node2D> _player_marker;
    Ref<Camera2D> _camera;
    Ref<Label> _status_label;
    Int _tiles_drawn = 0;
    String _last_error;
    Ref<MapData> _map_data;
    Ref<WorldPlayer> _player;
    Ref<GameStateData> _editor_preview_state;
    Ref<WorldViewportRenderer> _viewport_renderer;
    TypedArray<PackedInt32Array> _last_viewport_cells;
    bool _is_transitioning = false;
    String last_enter_result;
    // Die drei Bestandteile der Ortsansage aus `twna` Z. 391-416, beim letzten
    // `B` aus LocationRegistry uebernommen (siehe LookupResult.entry_kind /
    // entry_kind_on_own_line / entry_sign und _show_enter_announcement()).
    String _last_enter_kind;
    bool _last_enter_kind_on_own_line = false;
    String _last_enter_sign;
    // Wartezeit zwischen der Ortsansage und dem Szenenwechsel. Original
    // `twna` Z. 402 `FORI=0TO2E3:NEXT`, unmittelbar vor dem Nachladen von
    // DDD.KONJ -- ohne sie waere die Ansage im Port unsichtbar, weil der
    // Szenenwechsel sonst im selben Frame stattfindet.
    //
    // Live gemessen 2026-08-14 im VICE (`T=TI:FORI=0TO2E3:NEXT:PRINTTI-T`,
    // Direktmodus, C64SC/PAL): 124 Jiffies = 2,067 s, dreimal identisch und
    // unveraendert, nachdem 40 zusaetzliche Variablen angelegt waren. Diese
    // Schleife ist -- anders als die Leerlaufzaehler (siehe
    // [[reference_idle_loop_is_seven_seconds]]) -- unabhaengig vom
    // Programmumfeld: `NEXT` ohne Variablenname nimmt den Zeiger aus dem
    // FOR-Rahmen auf dem Stack, es findet je Durchlauf keine Variablensuche und
    // keine Zeilensuche statt.
    //
    // **Die Unabhaengigkeit vom Programmumfeld ist am 2026-08-30 bestaetigt
    // worden** (Abweichung Nr. 238): dieselbe Kontrollzeile ergab mit und ohne
    // 40 vorgelagerte Variablen 646 gegen 647 Jiffies. Fuer Schleifen mit
    // `NEXT<name>` gilt das ausdruecklich NICHT -- dort kostet jede
    // Variablenposition rund 0,9 Jiffies je 401 Iterationen (siehe
    // CityController.SEARCH_DOT_MEASURED_JIFFIES_TOTAL).
    //
    // **Nachgemessen 2026-08-30 im laufenden Treiber** (`twnp`, Programmmodus,
    // Kontrollzeile `FORI=0TO500:NEXT` x20 = 653 Jiffies): 1262 Jiffies ueber
    // 10 Laeufe, um den Schleifenrahmen bereinigt **125,88 Jiffies = 2,098 s**.
    // Die Direktmodus-Messung lag 1,5 % zu niedrig -- der Treiber-IRQ, der in
    // der damaligen Umgebung fehlte.
    //
    // Wie die Galopp-/Flugschleife setzbar, damit Tests ohne Timer durchlaufen.
    double location_entry_delay_seconds = ENTER_ANNOUNCEMENT_DELAY_SECONDS;
    // Der Timer, an dem der Szenenwechsel nach der Ortsansage haengt (siehe
    // _begin_location_entry()). Bleibt `null`, solange keine Wartezeit laeuft.
    Ref<SceneTreeTimer> _pending_entry_timer;
    // Der Slot (TravelState.Mode), der beim letzten Auf-/Absteigen betroffen
    // war -- entscheidet ueber den Meldungstext (Schiff meldet anders als ein
    // Reittier, Z. 417-422).
    Int _last_travel_slot = 0;
    // `last_enter_result` bleibt als Diagnosewert stehen (Debug-Overlay, Tests);
    // die zugehoerige MELDUNG darf dagegen nur einmal erscheinen. Ohne dieses
    // Flag zeigte jede spaetere Bewegung erneut das Ergebnis des letzten
    // `B`-Drucks, statt der Richtung -- im Original steht jede Meldung genau
    // einmal im Textfenster.
    bool _enter_result_pending = false;
    // Dasselbe Muster wie `_enter_result_pending`, nur fuer die Richtungszeile:
    // `WorldPlayer.last_move_result` bleibt als Diagnosewert stehen (Tests und
    // Debug-Overlay lesen ihn), die MELDUNG darf aber nur einmal erscheinen.
    //
    // Ohne dieses Flag druckte jeder Zug OHNE Bewegung -- "WARTEN..." (Z. 34)
    // oder ein Zauber -- zusaetzlich noch einmal die Richtung des letzten
    // Schrittes, weil `last_move_result` seit `try_move()` unveraendert auf
    // `RESULT_MOVED` stand und nur `WorldPlayer.configure()` ihn zuruecksetzt.
    // Im Original druckt die Richtung ausschliesslich Z. 15-18, also nur die
    // Bewegungstaste selbst.
    bool _move_result_pending = false;
    // Eine Aktion OHNE Schritt, die trotzdem eine Runde zieht: "WARTEN..."
    // (Z. 20 -> 34) und der abgeschlossene Zauber (Z. 25 -> 291ff), beide mit
    // `GOTO4` am Ende. Sie brauchen genau wie ein Schritt die frische
    // Cursorzeile aus Z. 9 -- aber erst NACH den Zugmeldungen, sonst steht eine
    // leere "▶"-Zeile zwischen "WARTEN..." und "DAS GIFT WIRKT!".
    bool _non_movement_action_pending = false;
    // Aufgabenstufe 3 (Begegnungen/Kampfvorbereitung): Zugverarbeitung und
    // Begegnungspruefung nach jeder erfolgreichen Bewegung (siehe
    // docs/turn_and_encounter_system_analysis.md Abschnitt 1/2). Beide Instanzen
    // bleiben ueber die Lebensdauer dieser Szene bestehen, damit turn_count und
    // der RNG-Zustand konsistent fortgeschrieben werden (kein Neubau je Zug).
    Ref<WorldTurnProcessor> _turn_processor;
    Ref<WorldEncounterRoller> _encounter_roller;
    // Wandernde Weltkarten-Gegner (docs/world_map_monster_pursuit_analysis.md).
    // Der ZUSTAND liegt im GameState (ueberlebt Szenenwechsel und Speichern),
    // hier stehen nur Wuerfel und Zeichenebene. Eigener RNG, damit Tests ihn
    // unabhaengig vom Begegnungswuerfel und vom Zugprozessor festlegen koennen
    // (siehe set_monster_rng()).
    Ref<RandomNumberGenerator> _monster_rng;
    Ref<TileMapLayer> _monster_layer;
    Ref<WorldMonsterState> _fallback_monster_state;
    Ref<WorldEncounterData> _last_triggered_encounter;
    // `PEEK(2)` der laufenden Runde (Nr. 422): das Gelaende unter dem Spieler --
    // ausser in Zuegen, in denen ein Gegner zu erscheinen versuchte. Dann steht
    // dort dessen Bewegungsart (0-2), und Sumpfgas, Lava und Ueberfall fallen aus.
    // -1 vor der ersten Runde.
    Int _round_terrain_id = -1;
    // Tod-Pruefung (siehe docs/turn_and_encounter_system_analysis.md Abschnitt
    // 1.7 und Aufgabenstufe 3 "WorldTurnProcessor verarbeiten -> Tod pruefen").
    // Es wird ausdruecklich KEIN Death-Screen/Game-Over-UI erfunden -- nur die
    // Bewegungssperre und eine Meldung im bestehenden Meldungsbereich.
    bool _player_is_dead = false;
    Ref<WorldTurnResult> _last_death_result;
    // Letztes WorldTurnResult eines erfolgreichen Zuges (nur fuer
    // swamp_gas_triggered ausgewertet, siehe _update_status_ingame_screen())
    // -- bei jedem Zug frisch gesetzt/verworfen, kein Zustand ueber mehrere
    // Zuege hinweg.
    Ref<WorldTurnResult> _last_turn_result;
    // Welche Buchstabenabfrage gerade offen steht (Z. 232-234 bzw. 247-249).
    // `NONE` heisst: die Hauptschleife ist am Zug.
    //
    // Hier stand bis zum 2026-08-21 das interaktive Inventarmenue
    // (`_inventory_menu`). Das Original kennt an dieser Stelle kein Menue,
    // sondern eine Buchstabenabfrage mit Zeitablauf und Vorgabe -- siehe
    // Abweichung Nr. 101. Getrennt von _inventory_overview_menu (Taste `I`,
    // reine Anzeige), das unveraendert bleibt.
    Int _equipment_prompt = EquipmentPrompt::NONE;
    // Originalgetreue, schreibgeschuetzte Inventuranzeige (Taste `I`, siehe
    // docs/inventory_system_analysis.md Abschnitt 2, scripts/items/
    // inventory_overview_menu.gd). Plain RefCounted -- braucht keine eigene
    // Szene, rendert ausschliesslich ueber IngameScreen.
    Variant _inventory_overview_menu;
    Variant _non_combat_spell_conversation;
    Ref<SaveLoadController> _save_load_controller;
    Ref<RoundTimerService> _round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;
    // Waehrend Galopp, SUCHEN und Katapultflug getippte Tasten (Nr. 537).
    Ref<TypedAheadKeys> _typed_keys;
    // Nur fuer den Alraune-Fund der SUCHEN-Mechanik gebraucht (Original FNR(12),
    // siehe WorldSearchService-Klassendoku).
    Ref<RandomNumberGenerator> _search_rng;
    // Skalierung der Original-Kadenz: bei `0.0` laeuft _perform_search() ohne
    // jedes `await` synchron durch. Tests brauchen das, weil der Testrunner
    // Testmethoden mit `call()` startet und eine Coroutine nicht abwartet --
    // eine Meldung hinter einem `await` waere zum Pruefzeitpunkt noch nicht
    // geschrieben. Im Spiel bleibt es bei `1.0`, also der Originaldauer.
    double search_dot_delay_scale = 1.0;
    // Animationsphase (0..15), mit der die Punktkadenz gewuerfelt wird. `-1`
    // leitet sie wie im Original aus der laufenden Zeit ab (der IRQ laeuft,
    // seit die Karte geladen wurde); ein Wert >= 0 pinnt sie fuer Tests.
    Int search_animation_phase_override = -1;
    // Waehrend die Punkte laufen, nimmt die Weltkarte keine Eingaben an -- das
    // Original haengt in derselben Zeit in der WAIT-Schleife fest.
    bool _is_searching = false;
    // Nr. 558: zwischen `DU KONZENTRIERST DICH...` und der Wirkung.
    bool _is_concentrating = false;
    // Schiffskatapult (Taste `K`, Z. 440-456, siehe WorldCatapultService).
    // Nach `K` wartet das Original in einer eigenen Schleife auf eine
    // Richtungstaste (Z. 442-448); jede andere Taste setzt den Zaehler auf 666
    // und beendet die Abfrage im naechsten Durchlauf mit "KEINE".
    bool _awaiting_catapult_direction = false;
    // Z. 460-461: der Speicherdialog wartet auf RETURN, bevor geschrieben wird.
    // Solange das laeuft, nimmt das Original keine andere Taste an und keine Uhr
    // laeuft mit (siehe _advance_round_timer()).
    bool _awaiting_save_confirmation = false;
    bool _is_firing_catapult = false;
    // Pausetaste (Z. 31 -> 457-459). Solange die Anzeige steht, haengt das
    // Original in der Zaehlschleife von Z. 458 -- es zieht keine Runde weiter
    // und nimmt keine andere Eingabe an; die naechste Taste beendet sie.
    Ref<PauseBannerView> _pause_banner;
    double catapult_step_delay_seconds = CATAPULT_STEP_DELAY_SECONDS;
    // Feuerechsenflug (Taste `L`, Z. 22 -> 43-56, siehe WorldFlightService und
    // docs/world_flight_analysis.md). Der Flug ersetzt die Hauptschleife
    // vollstaendig: er laeuft von selbst weiter, eine Richtungstaste aendert nur
    // die Richtung, `L` landet. Solange er laeuft, gibt es keine Begegnungen,
    // keine Rundenverarbeitung und keinen Leerlauftimer.
    bool _is_flying = false;
    Vector2i _flight_direction;
    // Wird von der Landetaste gesetzt und beim naechsten Schleifendurchlauf
    // ausgewertet -- im Original steht `GETU$` am Schleifenkopf (Z. 45), die
    // Antwort auf `L` faellt also zwischen zwei Flugschritte.
    bool _flight_landing_requested = false;
    // Zeit je Flugfeld, live am Original gemessen (WorldFlightService.
    // STEP_INTERVAL_SECONDS). Wie die Katapultbahn setzbar, damit Tests ohne
    // `await` durchlaufen.
    double flight_step_delay_seconds = 0.0;
    // Galopp von Pferd und Einhorn (Taste `H`, Z. 21 -> 40-42, Wirkung in
    // Z. 582, siehe WorldGallopService und docs/world_gallop_key_analysis.md).
    // Der Merker selbst steht in `TravelState.gallop_active` -- hier steht nur,
    // dass die Schrittfolge gerade laeuft: Z. 583 springt auf Z. 15 zurueck,
    // ohne noch einmal `GETU$` zu rufen, also nimmt der Zug in dieser Zeit keine
    // Taste an.
    bool _is_galloping = false;
    // Zeit je Galoppschritt, live am Original gemessen
    // (WorldGallopService.STEP_INTERVAL_SECONDS). Wie die Flugschleife setzbar,
    // damit Tests ohne `await` durchlaufen.
    double gallop_step_delay_seconds = 0.0;
    // Wuerfelt den Trefferwurf `FNR(20)` (Z. 450) -- eigener RNG, damit Tests
    // ihn unabhaengig von Begegnungen und Gegnerzuegen festlegen koennen.
    Ref<RandomNumberGenerator> _catapult_rng;
    Ref<WorldCatapultResult> last_catapult_result;
    // Letzter Lava-Schritt auf der Weltkarte (Z. 284-290, siehe
    // WorldLavaService). Bleibt als Diagnosewert stehen; ob die Meldung noch
    // aussteht, entscheidet `_lava_message_pending` (gleiches Muster wie
    // `_enter_result_pending`).
    Ref<WorldLavaResult> last_lava_result;
    bool _lava_message_pending = false;

    WorldMapView();
    void _ready() override;
    void _show_carried_screen_messages();
    void _process_world_entry_turn();
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    void _perform_wait(String origin);
    Ref<RoundTimerService> get_round_timer();
    Int get_tiles_drawn_count();
    String get_last_error();
    Ref<WorldPlayer> get_player();
    Ref<MapData> get_map_data();
    Ref<WorldViewportRenderer> get_viewport_renderer();
    TypedArray<PackedInt32Array> get_last_viewport_cells();
    Ref<TileMapLayer> get_tile_layer();
    Ref<TileMapLayer> get_actor_layer();
    Ref<IngameScreen> get_ingame_screen();
    Dictionary prepare_death_viewport();
    Ref<WorldEncounterRoller> get_encounter_roller();
    void set_encounter_roller(Ref<WorldEncounterRoller> roller);
    Ref<WorldMonsterState> get_monster_state();
    void set_monster_rng(Ref<RandomNumberGenerator> rng);
    void set_catapult_rng(Ref<RandomNumberGenerator> rng);
    Ref<WorldTurnProcessor> get_turn_processor();
    void set_turn_processor(Ref<WorldTurnProcessor> processor);
    void set_search_rng(Ref<RandomNumberGenerator> rng);
    bool is_player_dead();
    bool is_transitioning_to_location();
    bool is_encounter_in_progress();
    Int get_equipment_prompt();
    bool is_equipment_prompt_open();
    bool is_shield_prompt_open();
    Ref<InventoryOverviewMenu> get_inventory_overview_menu();
    bool is_inventory_overview_open();
    void _unhandled_input(Ref<InputEvent> event) override;
    Task<void> _perform_move(Vector2i direction);
    bool _is_busy_with_a_loop();
    void _replay_typed_keys();
    void _show_direction_line(bool is_first_step, String result);
    void _consume_input();
    bool _is_enter_location_input(Ref<InputEvent> event);
    bool _is_wait_input(Ref<InputEvent> event);
    bool _is_spell_input(Ref<InputEvent> event);
    Task<void> _handle_non_combat_spell_input(Ref<InputEvent> event);
    Task<bool> _hold_for_concentration(TypedArray<String> messages);
    void _mark_heal_amount_digit_field();
    bool _spell_letter_prompt_open();
    void _resolve_spell_letter_timeout();
    void _start_non_combat_spell_conversation(String usage_context, String special_location_id);
    void _show_spell_menu_head(TypedArray<String> messages);
    void _show_non_combat_spell_messages(TypedArray<String> messages);
    void _show_non_combat_spell_answer(String echo, TypedArray<String> messages, bool continues_prompt_line = false);
    bool _is_inventory_toggle_input(Ref<InputEvent> event);
    bool _is_save_input(Ref<InputEvent> event);
    void _save_current_game();
    void _handle_save_confirmation_input(Ref<InputEvent> event);
    void _write_save_game(Int slot = -1);
    bool _is_equip_weapon_input(Ref<InputEvent> event);
    bool _is_search_input(Ref<InputEvent> event);
    Task<void> _perform_search();
    Int _search_animation_phase();
    bool _is_gallop_input(Ref<InputEvent> event);
    void _toggle_gallop();
    Int _travel_mode();
    bool _is_pause_input(Ref<InputEvent> event);
    bool is_paused();
    Ref<PauseBannerView> get_pause_banner();
    void _begin_pause();
    void _resume_from_pause(Ref<InputEvent> event);
    bool _is_takeoff_input(Ref<InputEvent> event);
    bool is_flying();
    Vector2i get_flight_direction();
    void _begin_flight();
    void _handle_flight_input(Ref<InputEvent> event);
    Task<void> _run_flight_loop();
    void _advance_flight_step();
    bool _try_land();
    String _quoted(String text);
    void _show_flight_message(String text);
    bool _is_position_input(Ref<InputEvent> event);
    void _show_position_reading();
    bool _is_catapult_input(Ref<InputEvent> event);
    void _begin_catapult();
    void _handle_catapult_direction_input(Ref<InputEvent> event);
    void _abort_catapult_prompt();
    String _catapult_direction_name(Vector2i direction);
    Task<void> _fire_catapult(Vector2i direction);
    bool _is_equip_armor_input(Ref<InputEvent> event);
    void _open_inventory_overview();
    void _on_inventory_overview_closed();
    void _start_equipment_prompt(Int kind);
    void _handle_equipment_letter_input(Ref<InputEvent> event);
    void _resolve_equipment_timeout();
    void _resolve_equipment_prompt(Int keycode);
    void _open_shield_prompt(Ref<CharacterData> character, TypedArray<String> lines);
    void _handle_shield_prompt_input(Ref<InputEvent> event);
    void _echo_equipment_letter(Int letter_min, Int index);
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    String _handle_travel_or_enter_input();
    void _process_enter_result_turn();
    bool _enter_result_costs_turn();
    void _append_enter_result_lines();
    void _after_travel_mode_change(Ref<GameStateData> game_state);
    String _try_enter_current_location();
    void _begin_location_entry(String scene_path);
    Ref<SceneTreeTimer> get_pending_entry_timer();
    void _perform_scene_transition(String scene_path);
    String _enter_result_message();
    String _disembark_message();
    String _enter_announcement_text();
    void _show_enter_announcement();
    String _board_message();
    void _load_and_render();
    void _bind_status_panel(Ref<GameStateData> game_state);
    virtual void _after_map_loaded();
    bool _draw_all_tiles(Ref<MapData> map_data);
    bool _configure_actor_layer();
    bool _configure_effect_layer();
    Task<void> _play_event_marker(Int color_index);
    bool _set_event_marker(Int color_index);
    bool _draw_original_viewport(bool between_steps = false);
    TypedArray<Vector2i> _vehicle_positions();
    void _draw_parked_vehicles(Ref<GameStateData> game_state);
    bool _is_viewport_cell_in_sight(Vector2i local_position);
    void _draw_world_monsters();
    void _draw_encounter_enemy_on_player_cell(Ref<WorldEncounterData> encounter);
    bool _ensure_monster_layer();
    Vector2i _direction_from_input(Ref<InputEvent> event);
    void _configure_camera(Int map_width, Int map_height);
    void _update_game_state_after_move();
    void _play_step_sound();
    void _play_sound_events(Array event_ids);
    void _process_turn_and_encounter();
    void _begin_round_after_lava();
    bool _process_world_lava(Ref<GameStateData> game_state, Int terrain_id);
    void _finish_turn();
    Task<void> _begin_encounter_transition(Ref<WorldEncounterData> encounter);
    Task<void> _wait_encounter_announcement();
    Ref<WorldEncounterData> _advance_world_monsters();
    Ref<WorldEncounterData> _build_monster_encounter(Ref<WorldMonsterSlot> slot, Ref<CharacterData> character);
    Ref<GameStateData> _get_game_state();
    void _update_player_marker();
    void _follow_player();
    virtual void _update_status();
    void _update_status_ingame_screen();
    bool _enter_result_shown_without_turn();
    bool _show_blocked_result();
    bool _show_turn_messages();
    Int _event_marker_color_index(String line);
    Task<void> _play_event_markers(TypedArray<Int> color_indices);
    Color _turn_message_color(String line);
    String _encounter_message(Ref<WorldEncounterData> encounter);
    String _direction_name(Vector2i direction);
    void _update_debug_text();
    void _update_status_label_legacy();
    void _show_error(String message);
};

}  // namespace ddd
