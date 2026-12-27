// Uebersetzt aus scripts/cities/city_controller.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

class CityGateConversation;
class CityGateData;
class CityKeywordAbort;
class CityMapData;
class CityMapRenderer;
class CityNPCMovementService;
class CityNPCRuntimeState;
class CityPlayerController;
class CityTileCatalog;
class CityTurnProcessor;
class CityTurnResult;
class GamblingConversation;
class GamblingTableView;
class GameStateData;
class HealingConversation;
class HeldStepPacer;
class HerbalistConversation;
class IngameScreen;
class InnkeeperConversation;
class KingConversation;
class LocationDialogueRenderer;
class LocationDialogueStep;
class NonCombatSpellConversation;
class NpcKeywordConversation;
class OldSailorConversation;
class PeepShowConversation;
class RoundTimerService;
class TrainingConversation;
class TypedAheadKeys;

class CityController : public Node2D {
    DDD_CLASS(CityController, Node2D)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    // Leerlauf der Stadt-Hauptschleife -- identisch zur Druidenhuette und zur
    // Weltkarte (ddd.twnd.prg Z. 110/122/200: `Z=Z+1:IFZ>299GOTO200`,
    // `IFU$=" "GOTO200`, `PRINT"WARTEN..."`). Dauer am laufenden C64 gemessen,
    // siehe docs/original_idle_timer_and_conversation_extras.md Abschnitt 2.
    static constexpr double IDLE_WAIT_SECONDS = 5.0;
    inline static const String WAIT_MESSAGE = "WARTEN..."_s;
    // Eigener, laengerer Zaehler der Richtungsabfrage (Z. 250: `Z>499`), der bei
    // Ablauf mit "NEIN" antwortet (Z. 258).
    // KORRIGIERT 2026-08-12: hier stand eine aus 500/300 hochgerechnete
    // Zeitschranke fuer die Richtungsabfrage nach `K`. Die gibt es im Original
    // nicht -- Z. 252 springt auf sich selbst und laesst `Z` stehen, die Abfrage
    // wartet unbegrenzt (Belege in _advance_round_timer()). Der Text bleibt: er
    // ist die Antwort auf eine FALSCHE Taste (Z. 258), nicht auf einen Ablauf.
    inline static const String TALK_DIRECTION_TIMEOUT_TEXT = "NEIN"_s;
    // Textbausteine des Original-Gespraechseinstiegs, Z. 240 -- **wortgleich in
    // allen zehn Ortstreibern** (`twnb` Druidenhuette, `twnd`-`twnj` die sieben
    // Staedte, `twnk`/`twnl` die Magierorden) und in beiden Auflagen
    // zeichengleich (Abweichung Nr. 266):
    //
    //   240 PRINT"KOMMUNIZIERE";:SYS5681:PRINT"{9E} - RICHT.? {05}{C7}{9D}";:Z=0
    //   254 IFU$="@"THENPRINT"NORD{13}":J=-11:GOTO260
    //
    // Bis zum 2026-09-06 stand hier nur `_last_message = "RICHTUNG?"`: die
    // Befehlszeile fehlte ganz, die Abfrage hiess anders, und die gewaehlte
    // Richtung wurde nicht angehaengt. Die Druidenhuette hatte es seit dem
    // 2026-08-06 richtig -- die beiden Umsetzungen waren auseinandergelaufen.
    inline static const String TALK_COMMAND_TEXT = "KOMMUNIZIERE"_s;
    inline static const String TALK_DIRECTION_PROMPT = " - RICHT.? "_s;
    // Z. 254-257: die ABGEKUERZTEN Namen, anders als bei der Bewegung.
    static const Dictionary& TALK_DIRECTION_NAMES();
    // Z. 191, wortgleich in allen zwoelf Ortstreibern mit Ortsschleife
    // (`twnc`-`twnl`, `twno`, `twnq`): die Absage auf eine Aktion, die nur
    // draussen geht. `{9E}` faerbt beide Zeilen gelb.
    // Z. 129-131 nennen zuerst die gewaehlte Aktion, Z. 191 lehnt sie ab --
    // wortgleich in allen zehn Treibern mit Stadtaufbau (`twnc`-`twnl`) und
    // wortgleich zu `FireCastleController.OUTSIDE_ONLY_ACTION_TEXTS` (`twno`):
    //
    //   129 IFU$="W"THENPRINT"WAFFE{13}":GOTO191
    //   130 IFU$="R"THENPRINT"RÜSTUNG{13}":GOTO191
    //   131 IFU$="I"THENPRINT"INVENTUR{13}":GOTO191
    //   191 SYS5681:PRINT"{9E}MACH DAS{13}":SYS5681:PRINT"DRAUSSEN!{13}":GOTO100
    //
    // KORRIGIERT 2026-08-19: nur `I` lief hierher. `W` und `R` oeffneten das
    // interaktive Inventarmenue -- ein Zugriff, den kein Stadttreiber kennt.
    static const Dictionary& OUTSIDE_ONLY_ACTION_TEXTS();
    static const TypedArray<String>& OUTSIDE_ONLY_LINES();
    // Z. 190 -- wortgleich in `twnc` bis `twnl`.
    inline static const String UNKNOWN_KEY_TEXT = "WIE BITTE..?"_s;
    // Z. 6000, hellrot. `twnc` (Schloss) hat als einziger dieser acht Treiber
    // einen eigenen zweiten Satz -- siehe _leave_message_lines().
    inline static const String CASTLE_CITY_ID = "castle"_s;
    static const TypedArray<String>& LEAVE_MESSAGE_LINES_CASTLE();
    static const TypedArray<String>& LEAVE_MESSAGE_LINES_CITY();
    inline static const String WAIT_ORIGIN_MANUAL = "manual_wait"_s;
    inline static const String WAIT_ORIGIN_IDLE_TIMER = "idle_timer"_s;
    inline static const String WAIT_ORIGIN_ACTION = "action"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    struct InputMode {
        static constexpr Int MOVEMENT = 0;
        static constexpr Int AWAITING_TALK_DIRECTION = 1;
        // Seitenumbruch (GOSUB960) eines auf LocationDialogueStep umgestellten
        // Gespraechs -- bislang Heiler und Gastwirt, siehe
        // docs/city_dialogue_text_window_plan.md. Welches Gespraech danach
        // weiterlaeuft, merkt sich _step_conversation_mode.
        static constexpr Int AWAITING_PAGE_KEY = 2;
        // Wird seit 2026-08-21 nie mehr betreten: der Handel (Z. 2000-2057) ist
        // ein Zweig des Schluesselwortverteilers und laeuft deshalb in
        // NPC_KEYWORD_CONVERSATION. Der Wert bleibt trotzdem stehen -- ein
        // geloeschter Wert in der Mitte verschiebt alle folgenden.
        static constexpr Int MERCHANT_CONVERSATION = 3;
        static constexpr Int KING_CONVERSATION = 4;
        static constexpr Int TRAINING_CONVERSATION = 5;
        static constexpr Int HEALING_CONVERSATION = 6;
        static constexpr Int INNKEEPER_CONVERSATION = 7;
        static constexpr Int HERBALIST_CONVERSATION = 8;
        static constexpr Int NPC_KEYWORD_CONVERSATION = 9;
        // Wird seit 2026-08-19 nie mehr betreten: `W`/`R` oeffneten bis dahin das
        // interaktive Inventarmenue, obwohl Z. 129/130 sie ablehnen. Der Wert
        // bleibt trotzdem stehen -- ein geloeschter Wert in der Mitte verschiebt
        // alle folgenden.
        static constexpr Int INVENTORY = 10;
        // Wird seit 2026-08-12 nie mehr betreten: kein Stadttreiber kennt die
        // Inventuranzeige, `I` antwortet dort "MACH DAS DRAUSSEN!" (siehe
        // _reject_inventory_overview()). Der Wert bleibt trotzdem stehen --
        // ein geloeschter Wert in der Mitte verschiebt alle folgenden.
        static constexpr Int INVENTORY_OVERVIEW = 11;
        static constexpr Int NON_COMBAT_MAGIC = 12;
        static constexpr Int EXIT_CONFIRMATION = 13;
        // Alter Seebaer in Thorwal (Bier + Sextant, ddd.twne.prg Z. 1100-1132).
        // Neue Werte gehoeren ans ENDE -- ein Wert in der Mitte verschiebt alle
        // folgenden und trifft bei im Editor-Cache haengenden Dateien den
        // falschen `match`-Zweig.
        static constexpr Int OLD_SAILOR_CONVERSATION = 14;
        // Peep-Show-Luke in Mubrak (ddd.twnj.prg Z. 1110-1114) -- eine einzige
        // J/N-Frage, kein Gespraechsrahmen.
        static constexpr Int PEEP_SHOW_CONVERSATION = 15;
        // Wache am Stadttor (ddd.twnj.prg Z. 402, 1001-1011) -- Mubraks Zoll.
        static constexpr Int CITY_GATE_CONVERSATION = 16;
        // Croupier CALHAN im Kasino von Mubrak (ddd.twnj.prg Z. 4010-5090).
        static constexpr Int GAMBLING_CONVERSATION = 17;
        // Eine gemessene Warteschleife laeuft ab (LocationDialogueStep.DELAY).
        // Tasten werden dabei verworfen -- das Original liest waehrend
        // `FORJ=0TO250:NEXT` ebenfalls nicht.
        static constexpr Int AWAITING_DELAY = 18;
        static const Dictionary& dictionary();
    };
    // Z. 3200: `PRINT"SUCHEN";:FORI=1TO5:PRINT".";:FORJ=.TO400:NEXTJ,I`.
    //
    // Punktzahl und Wartezeit sind beide belegt. Die Weltkarte hat NICHT dieselbe
    // Schleife -- dort wartet Z. 426 auf eine Animationszelle
    // (`WAIT2568,48:WAIT2568,12`, siehe WorldSearchDotCadence). Hier ist es eine
    // gewoehnliche Zaehlschleife und die Punkte kommen gleichmaessig.
    //
    // **Neu gemessen 2026-08-30 (Abweichung Nr. 238): 281,4 Jiffies fuer alle
    // fuenf Punkte, also 56,28 je Punkt -- 67 % mehr als die 168/33,6, die bis
    // dahin hier standen.** (Seit dem 2026-09-04 ist der Wert je STADT
    // verschieden, siehe SEARCH_DOT_JIFFIES_BY_VARIABLE_POSITION; die 56,28
    // gelten fuer `twnd` und damit fuer Trisdic.) Gemessen im LAUFENDEN
    // Stadttreiber `twnd`
    // (Programmmodus, Kontrollzeile `FORI=0TO500:NEXT` x20 = 655 Jiffies),
    // 50 Durchlaeufe der byte-echten Originalzeile.
    //
    // Der Grund ist keine schlechtere Messung, sondern eine Groesse, die in den
    // Warteschleifen-Messreihen bis dahin niemand bedacht hatte (fuer die
    // KLANGschleifen stand sie seit 2026-08-19 in
    // `tools/extract_sound_effects.py`, dort als "die dominierende Unsicherheit
    // dieser Messreihe"): `NEXTJ,I` sucht die Variable `J`
    // bei JEDER Iteration linear in der Variablentabelle, und die Schleife
    // wird damit umso langsamer, je spaeter `J` dort steht. Gemessen im
    // nackten BASIC ueber 50 Durchlaeufe der byte-echten Originalzeile:
    //
    //   J an Position  3   34,44 Jiffies je Punkt   (so die alte Messung)
    //   J an Position 13   43,66
    //   J an Position 26   54,66   <- der Stadttreiber
    //   J an Position 43   67,70
    //
    // Dieselbe Reihe IM laufenden `twnd` gemessen, mit seinem IRQ:
    //
    //   J an Position 26   56,28   <- MASSGEBLICH, beide Originalauflagen
    //   J an Position 27   57,20   <- nur die gecrackte .d81, siehe unten
    //
    // Der Treiber-IRQ kostet also +2,96 %, eine Variablenposition 0,92 Jiffies
    // -- letzteres auf die Stelle derselbe Wert wie im nackten BASIC.
    //
    // `NEXT` OHNE Variablenname ist davon nicht betroffen (Kontrollzeile
    // `FORI=0TO500:NEXT` x20: 646 gegen 647 Jiffies, unveraendert).
    //
    // Position 26 ist keine Annahme, sondern aus `ddd.twnd` abgelesen: der
    // Treiber startet nach dem `RUN` aus dem Tastaturpuffer mit leerer
    // Variablentabelle und legt bis zum ersten `J=` in Z. 7 genau 25 Skalare
    // an -- I, S (Z. 1), X, Y, P, Q (Z. 25) und die 19 aus `GOSUB10000`
    // (HP, U$, HM, AS, AM, AT, PA, SR, GE, KG, CH, EF, SU, GP, NA, PO, WF,
    // RS, SH). Siehe docs/search_dot_delay_analysis.md Abschnitt 2.
    //
    // **Die Position 26 ist am laufenden Treiber gegengeprueft** -- ueber
    // VARTAB (`$2D/$2E` = $554F) bis ARYTAB (`$2F/$30` = $561A): 203 Byte, also
    // genau 29 Skalare, und die Namensliste bestaetigt die gelesene Reihenfolge
    // Zeichen fuer Zeichen. Mit EINER Ausnahme: die als Messplattform benutzte
    // .d81 ("100% version by 128-er man, with fix by anthony w.") hat in Z. 1
    // ein zusaetzliches `FL=PEEK(186)` vor allem anderen, das `J` auf Position
    // 27 schiebt. **Beide Originalauflagen haben es nicht** (GD- und
    // G64-`ddd.twnd` byteweise geprueft, Z. 1 beginnt in beiden mit
    // `POKE53281,0`), es ist also ein Crack-Zusatz. Deshalb gilt Position 26.
    //
    // `NEXTJ,I` ist ausserdem messbar langsamer als ein `NEXT` ohne Variable
    // (26 Jiffies) -- das Original nimmt die langsame Form. Bis 2026-08-09
    // stand hier eine geschaetzte Konstante von 0,3 s.
    static constexpr Int SEARCH_DOT_COUNT = 5;
    static constexpr double SEARCH_DOT_MEASURED_JIFFIES_TOTAL = 281.25;
    static constexpr double SEARCH_DOT_DELAY_SECONDS =
        SEARCH_DOT_MEASURED_JIFFIES_TOTAL / double(SEARCH_DOT_COUNT) * OriginalTiming::JIFFY_SECONDS;
    // **Der Punkt kostet nicht in jeder Stadt gleich viel** (Abweichung
    // Nr. 250, 2026-09-04). `NEXTJ,I` sucht `J` linear in der
    // Variablentabelle, und die sieben Stadttreiber legen bis zum ersten `J=`
    // in Z. 7 **unterschiedlich viele** Skalare an:
    //
    //   twnd/twne  I,S + X,Y,P,Q + 19 (GOSUB10000)      = 25  -> J an 26
    //   twnf       I,S,FNR,X + Y,P,Q + 19               = 26  -> J an 27
    //   twng       I,S,FNR + X,Y,P,Q + 19               = 26  -> J an 27
    //   twnh/twni  I,S + X,Y,Q + 19   (KEIN `P=` in Z. 25) = 24  -> J an 25
    //   twnj       I,S,D$ (GOSUB11000) + X,Y,Q + 19     = 25  -> J an 26
    //
    // Zwei Ursachen, beide aus dem Programmtext ablesbar: `DEFFNR(...)` legt
    // einen eigenen Tabelleneintrag an (in `twng` live als vierter Eintrag
    // gesehen, Name `R` mit gesetztem Bit 7), und `twnh`/`twni`/`twnj` haben
    // in Z. 25 kein `P=`.
    //
    // Die drei Positionen sind im laufenden `twng` gemessen (2026-09-04,
    // Kontrollzeile 656/654 Jiffies, 50 Durchlaeufe der byte-echten
    // Originalzeile `FORI=1TO50:FORJ=.TO400:NEXTJ,I`, `TI` in derselben
    // Zeile):
    //
    //   Position 25   2765 / 50 = 55,30 Jiffies
    //   Position 26   2811 / 50 = 56,22        (twnd 2026-08-30: 56,28)
    //   Position 27   2858 / 50 = 57,16        (twnd 2026-08-30: 57,20)
    //
    // Die Werte unten sind der Mittelwert der direkt gemessenen Werte je
    // Position; die Steigung 0,93 Jiffies je Position deckt sich mit den 0,92
    // aus `twnd` und aus dem nackten BASIC. **Position 26 aendert sich damit
    // um 0,05 %** (56,28 -> 56,25) -- das ist der Preis dafuer, zwei
    // Messungen zusammenzufassen statt eine zu bevorzugen.
    //
    // Die Spanne ueber alle sieben Staedte betraegt +-1,7 %; sie ist trotzdem
    // keine Messstreuung, sondern deterministisch und je Stadt gleichbleibend
    // (dieselbe Begruendung wie Nr. 239, wo dieselbe Schleifenform an einem
    // anderen Ort das Dreifache kostete).
    static const Dictionary& SEARCH_DOT_JIFFIES_BY_VARIABLE_POSITION();
    // Stadt -> Position von `J` in der Variablentabelle ihres Treibers.
    // `castle` (`twnc`) fehlt mit Absicht: dort gibt es keine Z. 132 und damit
    // keine SUCHEN-Taste (siehe _is_search_input()).
    static const Dictionary& SEARCH_DOT_VARIABLE_POSITION_BY_CITY();
    // Die Richtungsnamen der Bewegungszeilen (`twnc`-`twnj` Z. 210/220/230/234,
    // wortgleich auch in `twnb`, `twnk`/`twnl`, `twno` und `twnq`):
    //
    //     210 PRINT"NORDEN{13}":J=PEEK(881):IFJ<3ORJ=5ORJ=9ORJ>11GOTO214
    //
    // Der Name steht VOR der Kollisionspruefung -- er erscheint also auch dann,
    // wenn der Schritt gleich an Z. 214 scheitert. Dieselbe Tabelle wie in
    // DruidCottageController.MOVEMENT_DIRECTION_NAMES; die Kurzformen der
    // Ansprechrichtung sind eine andere Sache (Z. 240 `- RICHT.?`).
    static const Dictionary& MOVEMENT_DIRECTION_NAMES();
    // Die Tontafel belegt zwei Textzeilen (Z. 3204 und Z. 3206).
    static constexpr Int TABLET_LINE_COUNT = 2;
    // Z. 3206 haengt nach der unteren Tafelhaelfte noch zwei `SYS5681` an,
    // bevor `GOTO100` in die Hauptschleife zurueckspringt.
    static constexpr Int TABLET_TRAILING_LINE_COUNT = 2;
    // Z. 3204 leitet den Block mit `{81}` ein -- Orange, dasselbe
    // PETSCII-Steuerbyte wie die Konzentrationsmeldung des Zaubermenues.
    //
    // Hier stand bis zum 2026-08-22 ein eigenes Literal `Color8(221, 136, 85)`
    // „aus der C64-Standardpalette", mit dem Zusatz, es sei NICHT gemessen
    // (Abweichung Nr. 162). Gemessen ist es sehr wohl -- nur an einer anderen
    // Stelle: `IngameScreen.ORANGE_MESSAGE_COLOR` traegt die Live-VICE-
    // Pixelabtastung vom 2026-08-12, gegengeprueft an drei weiteren Farben
    // derselben Aufnahme. Dasselbe Steuerbyte darf im selben Fenster nicht
    // zweierlei aussehen.
    static const Color& TABLET_COLOR();
    static constexpr Int TABLET_PICTURE_Z_INDEX = 100;
    // Der Bildschirmblitz der Heilerbehandlung (`twnd` Z. 1034-1036,
    // Abweichung Nr. 148):
    //
    //     1033 GOSUB9000:POKE49245,0:Z=5           ENTGIFTEN
    //     1039 GOSUB9000:...:Z=18:GOTO1034         REGENERIEREN
    //     1034 ...:K=5
    //     1035 FORI=5TO255STEP5:...:K=Z-K:POKE53281,K:POKE53280,K:NEXT
    //
    // `K` pendelt zwischen zwei Werten: bei `Z=5` zwischen 0 und 5
    // (schwarz/gruen), bei `Z=18` zwischen 13 und 5 (hellgruen/gruen). Die
    // Klangzeile ist dieselbe -- nur `Z` unterscheidet sie, und `Z` steht beim
    // Aufrufer. Der Katalog kann es deshalb nicht kennen; es geht als
    // Vorbelegung an den Renderer (siehe SidEffectRenderer.render()).
    static const Dictionary& HEALER_FLASH_VARIABLES();
    // Z. 1114: `FORI=0TO6E3:NEXT` -- 6001 leere BASIC-Schleifendurchlaeufe, in
    // denen das geoeffnete Bild stehen bleibt.
    //
    // Am laufenden C64 gemessen (VICE 3.10, C64SC/PAL): dieselbe Schleife
    // zwischen `TI$="000000"` und `PRINT TI` braucht **397 Jiffies**, also
    // 6,6 Sekunden. Das Spiel verspricht in Z. 1112 "ZEHN SEKUNDEN!" und haelt
    // das nicht ein -- der Ansagetext ist keine Zeitangabe, sondern Reklame.
    // Massgeblich ist die Messung.
    //
    // Am 2026-08-29 **im laufenden Treiber** nachgemessen (Abweichung Nr. 233,
    // `twna`, Programmmodus, fuenfmal hintereinander: 1985 Jiffies):
    // **397,0 Jiffies** -- auf die Jiffy genau der Wert oben. Der
    // Animations-IRQ kostet diese Schleife praktisch nichts, wie es
    // docs/search_dot_delay_analysis.md Abschnitt 7 schon gerechnet hatte
    // ("unter 1 %").
    //
    // Zwischenzeitlich stand hier 395,0 (Nr. 232) -- das war eine Messung im
    // **Direktmodus**, und der ist im laufenden Treiber unzuverlaessig.
    static constexpr double PEEP_SHOW_VIEW_SECONDS = 397.0 / 60.0;
    // Welcher Trainingsklang zu welchem Wert gehoert. Vier verschiedene
    // Klangstellen, jede in ihrer Stadt -- gleich klingen sie NICHT:
    //
    //   twnc 1080/1081  Ator      Attacke/Parade  zehn Stoesse, Rahmen 10
    //   twne 1162       Arnold    Kraft           acht Stoesse, Rahmen 4
    //   twnf 1115       Questor   Geschick        sieben Stoesse, Rahmen 13
    //   twng 1115       ueselguer Charisma        sieben Stoesse, Rahmen 4,
    //                                             Steuerbyte 21 (Ringmodulation)
    //
    // `intelligence` fehlt hier mit Absicht: Jiovans Unterricht in Muspel
    // (`twni` Z. 1310-1322) macht im Original **keinen Ton** -- dort stehen nur
    // zwei Warteschleifen ("IHR DENKT...", "ERLEUCHTUNG!"). Vier von fuenf
    // Trainern klingen, der Denker nicht. Wer hier eine Zeile ergaenzt, erfindet
    // einen Klang.
    static const Dictionary& TRAINING_SOUND_EVENTS();

    String city_id = "trisdic"_s;
    Ref<IngameScreen> _ingame_screen;
    Ref<TileMapLayer> _tile_layer;
    Ref<TileMapLayer> _actor_layer;
    Ref<CityMapData> _map_data;
    Ref<CityTileCatalog> _catalog;
    Ref<CityMapRenderer> _renderer;
    Ref<CityPlayerController> _player;
    TypedArray<Ref<CityNPCRuntimeState>> _npc_states;
    Ref<CityNPCMovementService> _movement_service;
    // Original ddd.twnd.prg Z. 400 (wortgleich in twnc/twnk/twnl): direkt nach
    // der Schluesselworteingabe bricht der NPC das Gespraech mit 5 %
    // Wahrscheinlichkeit ab (siehe CityKeywordAbort).
    Ref<CityKeywordAbort> _keyword_abort;
    // Leerlaufzaehler der Hauptschleife (siehe IDLE_WAIT_SECONDS).
    Ref<RoundTimerService> _round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;
    // Waehrend der Suchpunkte getippte Tasten (Nr. 537).
    Ref<TypedAheadKeys> _typed_keys;
    Ref<CityTurnProcessor> _turn_processor;
    Ref<CityTurnResult> _last_turn_result;
    String _active_interaction_npc_id;
    Ref<KingConversation> _king_conversation;
    Ref<TrainingConversation> _trainer_conversation;
    Ref<HealingConversation> _healing_conversation;
    Ref<InnkeeperConversation> _innkeeper_conversation;
    Ref<HerbalistConversation> _herbalist_conversation;
    Ref<OldSailorConversation> _old_sailor_conversation;
    Ref<PeepShowConversation> _peep_show_conversation;
    Ref<CityGateConversation> _city_gate_conversation;
    Ref<GamblingConversation> _gambling_conversation;
    // Der Spieltisch, solange gespielt wird -- liegt ueber dem Meldungsfenster.
    Ref<GamblingTableView> _gambling_table;
    // Wie `peep_show_view_seconds`: bei `0.0` laufen die gemessenen
    // Warteschleifen des Kartenspiels (Z. 5020/5080) ohne `await` durch, damit
    // Testsuiten eine ganze Runde in einem Rutsch abwickeln koennen.
    double gambling_delay_scale = 1.0;
    // Dieselbe Rolle wie `search_dot_delay_seconds`: bei `0.0` laeuft der
    // Bildaufbau der Luke ohne jedes `await` synchron durch (Tests).
    double peep_show_view_seconds = PEEP_SHOW_VIEW_SECONDS;
    // Waehrend die geoeffnete Kabine zu sehen ist, nimmt die Stadt -- wie das
    // Original in seiner Warteschleife -- keine Eingaben an.
    bool _is_showing_peep_show = false;
    // Dieselbe Wartezeit wie oben, aber setzbar: bei `0.0` laeuft
    // _perform_search() ohne jedes `await` synchron durch (Tests, siehe
    // WorldMapView.search_dot_delay_scale).
    double search_dot_delay_seconds = SEARCH_DOT_DELAY_SECONDS;
    // Waehrend die Punkte laufen, nimmt die Stadt keine Eingaben an.
    bool _is_searching = false;
    // Nr. 558: zwischen `DU KONZENTRIERST DICH...` und der Wirkung.
    bool _is_concentrating = false;
    // Die eingeblendeten Tafelbilder, juengstes zuletzt (Z. 3204/3206).
    // Eine Liste, weil die Tafel im Original gewoehnlicher Fensterinhalt
    // ist: eine zweite Suche auf demselben Feld schiebt den alten Block
    // nur weiter nach oben, sie loescht ihn nicht.
    TypedArray<Ref<Sprite2D>> _tablet_sprites;
    Ref<NpcKeywordConversation> _npc_keyword_conversation;
    Ref<NonCombatSpellConversation> _non_combat_spell_conversation;
    Int _input_mode = InputMode::MOVEMENT;
    String _last_error;
    String _last_message;
    // Schrittbasierte Darstellung (LocationDialogueRenderer) -- alle sieben
    // Gespraechsklassen laufen darueber, siehe
    // docs/city_dialogue_text_window_plan.md.
    Ref<LocationDialogueRenderer> _step_renderer;
    TypedArray<Ref<LocationDialogueStep>> _pending_steps;
    // Zu welchem Gespraech die noch offenen Schritte gehoeren -- noetig, weil
    // AWAITING_PAGE_KEY den Gespraechstyp sonst nicht mehr kennt.
    Int _step_conversation_mode = InputMode::MOVEMENT;
    bool _is_transitioning = false;
    Ref<GameStateData> _editor_preview_state;

    CityController();
    static double search_dot_delay_for_city(String id);
    void _ready() override;
    Ref<CityMapData> get_map_data();
    Ref<CityPlayerController> get_player();
    Int get_input_mode();
    String get_last_error();
    Ref<KingConversation> get_king_conversation();
    Ref<TrainingConversation> get_training_conversation();
    Ref<HealingConversation> get_healing_conversation();
    Ref<InnkeeperConversation> get_innkeeper_conversation();
    Ref<PeepShowConversation> get_peep_show_conversation();
    Ref<CityGateConversation> get_city_gate_conversation();
    Ref<GamblingConversation> get_gambling_conversation();
    Ref<GamblingTableView> get_gambling_table();
    TypedArray<Ref<CityNPCRuntimeState>> get_npc_runtime_states();
    Ref<CityTurnResult> get_last_turn_result();
    void set_city_rng_seed(Int seed);
    Ref<IngameScreen> get_ingame_screen();
    Ref<CityKeywordAbort> get_keyword_abort();
    Ref<RoundTimerService> get_round_timer();
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    void _perform_wait(String origin);
    void _abort_talk_direction();
    void _unhandled_input(Ref<InputEvent> event) override;
    void _load_and_render();
    void _initialize_npc_runtime_states();
    Vector2i _resolve_start_position();
    void _draw() override;
    Ref<LocationDialogueRenderer> _make_step_renderer();
    void _play_dialogue_effect(String effect_id);
    void _play_step_sound();
    void _handle_movement_input(Ref<InputEvent> event);
    void _process_city_turn(String action_type);
    void _start_exit_confirmation();
    void _handle_exit_confirmation(Ref<InputEvent> event);
    void _show_no_answer();
    void _push_greeting_blank_line();
    void _start_awaiting_talk_direction();
    void _handle_talk_direction_input(Ref<InputEvent> event);
    void _begin_king_conversation(String king_id, String npc_id);
    void _begin_training_conversation(String trainer_id, String npc_id);
    void _begin_healing_conversation(String healer_id, String npc_id);
    void _begin_innkeeper_conversation(String innkeeper_id, String npc_id);
    void _begin_herbalist_conversation(String herbalist_id, String npc_id);
    void _handle_herbalist_conversation_input(Ref<InputEvent> event);
    void _redraw_herbalist_keyword_input(String extra_letter = ""_s);
    void _after_herbalist_conversation_step();
    void _begin_old_sailor_conversation(String old_sailor_id, String npc_id);
    void _handle_old_sailor_conversation_input(Ref<InputEvent> event);
    void _redraw_old_sailor_keyword_input(String extra_letter = ""_s);
    void _after_old_sailor_conversation_step();
    void _begin_city_gate_conversation(Ref<CityGateData> gate, String npc_id);
    void _render_city_gate_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _handle_city_gate_conversation_input(Ref<InputEvent> event);
    void _redraw_city_gate_keyword_input(String extra_letter = ""_s);
    void _open_city_gate();
    void _after_city_gate_conversation_step();
    void _begin_peep_show_conversation();
    void _render_peep_show_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    Task<void> _handle_peep_show_conversation_input(Ref<InputEvent> event);
    Task<void> _show_peep_show_view();
    void _begin_gambling_conversation(String npc_id);
    void _ensure_gambling_table();
    void _clear_gambling_table();
    void _render_gambling_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _handle_gambling_conversation_input(Ref<InputEvent> event);
    void _after_gambling_conversation_step();
    void _run_gambling_table_command();
    void _after_peep_show_conversation_step();
    void _begin_npc_keyword_conversation(Dictionary npc);
    void _handle_king_conversation_input(Ref<InputEvent> event);
    void _redraw_king_keyword_input(String extra_letter = ""_s);
    void _after_king_conversation_step();
    void _handle_training_conversation_input(Ref<InputEvent> event);
    String _training_result_serial();
    void _emit_character_updated();
    void _redraw_training_keyword_input(String extra_letter = ""_s);
    void _after_training_conversation_step();
    void _handle_healing_conversation_input(Ref<InputEvent> event);
    void _handle_page_key_input(Ref<InputEvent> event);
    void _redraw_healing_keyword_input(String extra_letter = ""_s);
    void _redraw_keyword_input(String buffer, String extra_letter = ""_s);
    void _render_healing_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_innkeeper_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_training_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_herbalist_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_old_sailor_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_king_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _render_npc_keyword_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    Task<void> _render_steps(TypedArray<Ref<LocationDialogueStep>> steps, Int conversation_mode);
    void _after_healing_conversation_step();
    void _handle_innkeeper_conversation_input(Ref<InputEvent> event);
    void _redraw_innkeeper_keyword_input(String extra_letter = ""_s);
    void _after_innkeeper_conversation_step();
    void _handle_npc_keyword_conversation_input(Ref<InputEvent> event);
    void _handle_merchant_trade_input(Ref<InputEventKey> key_event);
    bool _is_gambling_keyword(String letter);
    void _switch_to_gambling_conversation();
    Dictionary _npc_by_id(String npc_id);
    void _redraw_npc_keyword_input(String extra_letter = ""_s);
    void _after_npc_keyword_conversation_step();
    void _apply_pending_keyword_player_move();
    void _set_active_interaction(String npc_id, bool active);
    void _clear_active_interaction();
    void _answer_unknown_key();
    void _reject_outside_only_action(String action_text);
    Vector2i _direction_from_input(Ref<InputEvent> event);
    String _letter_from_key_event(Ref<InputEventKey> key_event);
    String _digit_from_key_event(Ref<InputEventKey> key_event);
    bool _is_wait_input(Ref<InputEvent> event);
    bool _is_talk_input(Ref<InputEvent> event);
    bool _is_spell_input(Ref<InputEvent> event);
    Task<void> _handle_non_combat_spell_input(Ref<InputEvent> event);
    Task<bool> _hold_for_concentration(TypedArray<String> messages);
    void _start_non_combat_spell_conversation(String usage_context, String special_location_id);
    void _show_spell_menu_head(TypedArray<String> messages);
    void _show_non_combat_spell_messages(TypedArray<String> messages);
    void _mark_heal_amount_digit_field();
    void _show_non_combat_spell_answer(String echo, TypedArray<String> messages);
    bool _is_outside_only_action(Ref<InputEvent> event);
    bool _is_search_input(Ref<InputEvent> event);
    Task<void> _perform_search();
    void _replay_typed_keys();
    Task<void> _run_search();
    void _show_tablet_picture(Dictionary tablet);
    Ref<Sprite2D> get_tablet_sprite();
    TypedArray<Ref<Sprite2D>> get_tablet_sprites();
    void _on_message_log_scrolled();
    double _tablet_sprite_height(Ref<Sprite2D> sprite);
    void _clear_tablet_picture();
    void _disconnect_tablet_scroll();
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _update_game_state_local_position();
    void _leave_to_overworld();
    Array _leave_message_lines();
    void _bind_status_panel(Ref<GameStateData> game_state);
    void _update_status(bool movement_line_written = false);
    void _update_debug_text();
    String _format_keyword_result_field(String field_name);
    String _format_npc_keyword_result_field(String field_name);
    String _format_king_debug();
    String _format_training_debug();
    String _format_innkeeper_debug();
    Ref<CityNPCRuntimeState> _first_visible_npc_state();
    Int _count_visible_npcs();
    String _format_npc_state(Ref<CityNPCRuntimeState> state);
    String _movement_type_to_string(Int value);
    String _format_last_move_result(Ref<CityNPCRuntimeState> state);
    Ref<GameStateData> _get_game_state();
    void _consume_input();
    void _show_error(String message);
};

}  // namespace ddd
