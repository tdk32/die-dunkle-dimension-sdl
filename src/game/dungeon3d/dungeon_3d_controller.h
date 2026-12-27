// Uebersetzt aus scripts/dungeon3d/dungeon_3d_controller.gd
#pragma once

#include "engine/engine.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

class CharacterData;
class Dungeon3DView;
class DungeonCatalog;
class DungeonCombatState;
class DungeonLevelData;
class DungeonMapData;
class DungeonRuntimeState;
class DungeonTurnProcessor;
class DungeonTurnResult;
class GameStateData;
class HeldStepPacer;
class IngameScreen;
class InventoryOverviewMenu;
class PauseBannerView;
class RoundTimerService;
class TypedAheadKeys;
class WorldEncounterData;

class Dungeon3DController : public Node2D {
    DDD_CLASS(Dungeon3DController, Node2D)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    inline static const String COMBAT_FIELD_SCENE_PATH = "res://scenes/combat/combat_field.tscn"_s;
    // BENUTZE-Eingabeprompt (Original Zeile 5300, siehe
    // docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3 bzw.
    // docs/kroloc_castle_original_inventory.md Abschnitt 7.2 fuer die Gruft) --
    // wortgleich in beiden Dungeons:
    //
    //   5300 PRINT"BENUTZE{13}":SYS5681:PRINT"{9E}-WAS? {05}";:N$="":J=0
    //
    // Zwei getrennte Ausgaben: das Aktionswort haengt sich an das Cursordreieck
    // (kein eigenes `SYS5681`), die Aufforderung steht darunter -- GELB (`{9E}`)
    // und mit dem LEERZEICHEN, hinter dem der erste getippte Buchstabe steht.
    // Das abschliessende `{05}` schaltet vor dem Semikolon auf Weiss zurueck,
    // die Buchstaben sind also weiss (Abweichung Nr. 183).
    inline static const String MSG_USE_HEADER = "BENUTZE"_s;
    inline static const String MSG_USE_PROMPT = "-WAS? "_s;
    // Z. 5320 `IFU$<"A"ORU$>"Z"GOTO5320` -- vier Buchstaben, dann wird
    // ausgewertet.
    static constexpr Int USE_WORD_LENGTH = 4;
    // Z. 800-810 (`ENTZÜNDE`). Die beiden Weltflaggen sind die Original-Adressen
    // 49355 (Lampe) und 49356 (Fackelvorrat); gekauft werden beide beim
    // Utensilienhaendler in Muspel (`ddd.twni.prg` Z. 1130-1146).
    inline static const String LAMP_FLAG_ID = "original_49355_lampe_obtained"_s;
    inline static const String TORCH_FLAG_ID = "original_49356_fackel_count"_s;
    inline static const String MSG_IGNITE_PREFIX = "ENTZÜNDE "_s;
    inline static const String MSG_TORCH = "FACKEL"_s;
    inline static const String MSG_LAMP = "LAMPE"_s;
    inline static const String MSG_ALREADY_LIT = "WOZU?"_s;
    inline static const String MSG_NO_TORCHES = "KEINE VORHANDEN!"_s;
    inline static const String MSG_BURNING = "BRENNT!"_s;
    // Z. 3000/3100 `PRINT"[9E]-WELCHE? (A-S) ..."` -- der Leerraum am Ende gehoert
    // zur Originalzeile, und der Schluessel muss zeichengleich zu
    // IngameScreen._LINE_COLOR_OVERRIDES sein, sonst bleibt die Zeile weiss
    // statt gelb.
    inline static const String WEAPON_LETTER_PROMPT = "-WELCHE? (A-S) "_s;
    // Z. 3070 `PRINT"{9E}-SCHILD? (J/N) {05}{C7}{9D}";` -- gelbe Aufforderung,
    // der Cursor haengt hinter dem Leerzeichen (Abweichung Nr. 201).
    inline static const String SHIELD_PROMPT = "-SCHILD? (J/N) "_s;
    // Die letzten Zeilen der vier Zauberausgaenge mit abschliessendem
    // `SYS5681` (Z. 4042/4045/4060/4091, Abweichung Nr. 306).
    static const TypedArray<String>& DUNGEON_SPELL_EXITS_WITH_OPEN_LINE();
    inline static const String ARMOR_LETTER_PROMPT = "-WELCHE? (A-G) "_s;
    inline static const String MSG_WEAPON_HEADER = "WAFFE BENUTZEN"_s;
    inline static const String MSG_ARMOR_HEADER = "RÜSTUNG ANLEGEN"_s;
    // Z. 3020/3120: der gueltige Buchstabenbereich. Waffen A-S (19 Eintraege,
    // W$(0)-W$(18)), Ruestungen A-G (7 Eintraege, W$(19)-W$(25)).
    static constexpr Int WEAPON_LETTER_MIN = KEY_A;
    static constexpr Int WEAPON_LETTER_MAX = KEY_S;
    static constexpr Int ARMOR_LETTER_MIN = KEY_A;
    static constexpr Int ARMOR_LETTER_MAX = KEY_G;
    inline static const String COMBAT_WAIT_PAUSE_MODAL = "combat_modal"_s;
    inline static const String EXPLORE_WAIT_PAUSE_MODAL = "explore_modal"_s;
    inline static const String EXPLORE_WAIT_MESSAGE = "WARTEN..."_s;
    inline static const String CRYPT_WAIT_PAUSE_MODAL = "crypt_modal"_s;
    // Leerlaufzaehler der drei BUCHSTABENABFRAGEN (twnm/twnp):
    //
    //   3000 PRINT"WAFFE BENUTZEN":...:Z=0
    //   3010 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO3010
    //   3100 PRINT"RÜSTUNG ANLEGEN":...:Z=0
    //   3110 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO3110
    //   4000 PRINT"ZAUBERSPRUCH":...:Z=0
    //   4010 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO4010
    //
    // Alle drei einzeilig, alle mit Schwelle 600 -- und trotzdem drei
    // verschiedene Dauern, gestaffelt nach ihrer Zeilennummer (1035 / 1067 /
    // 1132 Jiffies, in der Schatzhoehle gemessen; siehe
    // docs/idle_loop_measurement_method.md Abschnitt 7.4). Sie sind rund
    // doppelt so langsam wie die Erkundungsschleife desselben Treibers.
    //
    // **Ein Zeitablauf ist hier keine Untaetigkeit, sondern eine AUSWAHL.**
    // Z. 3020/3120 setzen `U$=CHR$(PEEK(49246)+65)` -- also die bereits
    // getragene Ausruestung -- und drucken den Buchstaben, als haette man ihn
    // getippt; Z. 4030 antwortet "KEINER". Genau denselben Weg nimmt eine
    // ungueltige Taste, deshalb loest der Ablauf hier keine eigene Logik aus,
    // sondern schickt ein Tastenereignis mit KEY_NONE durch den regulaeren
    // Handler.
    //
    // Die Dauer haengt am UNTERPROGRAMM, nicht am Aufrufer: Erkundung
    // (Z. 136/138/140), Kampf (Z. 1136/1137) und Gruft (Z. 5627) rufen
    // dieselben Zeilen 3000/3100/4000.
    struct MenuTimer {
        static constexpr Int NONE = 0;
        static constexpr Int WEAPON = 1;
        static constexpr Int ARMOR = 2;
        static constexpr Int SPELL = 3;
        static const Dictionary& dictionary();
    };
    inline static const String MENU_WAIT_PAUSE_MODAL = "menu_modal"_s;
    // `NonCombatSpellConversationState.Mode.AWAITING_SPELL`. Als Zahl, weil die
    // Konversation hier bewusst per `load()` geholt wird (siehe
    // _start_non_combat_spell_conversation) und ihr Enum damit nicht als Typ
    // zur Verfuegung steht.
    static constexpr Int SPELL_MODE_AWAITING_SPELL = 1;
    // `SPC(15)` aus Z. 5614/5620 -- dieselbe Einrueckung wie der Seitenumbruch
    // der Ortsgespraeche (LocationDialogueRenderer.PAGE_WAIT_INDENT), weil im
    // Original dieselbe Zeichenfolge dahintersteht.
    inline static const String KEY_PAUSE_INDENT = "               "_s;
    // Offene Buchstabeneingabe des Ausruestungswechsels (Z. 3000-3084 Waffe,
    // Z. 3100-3150 Ruestung). Dasselbe Unterprogramm wird aus drei Schleifen
    // gerufen, die sich nur darin unterscheiden, WER danach am Zug ist:
    //
    //   Erkundung      Z. 136 `W`/Z. 138 `R` -> `GOTO100`  (Rundenkopf)
    //   Kampfschleife  Z. 1136 `W`           -> `GOTO2000` (Gegnerzug)
    //   Gruft (twnp)   Z. 5627 `W`           -> `GOTO5631` (Graf greift an)
    //
    // Deshalb ein Zustandsfeld fuer die Eingabe und ein zweites fuer die
    // Rueckkehr, statt drei parallele Flags.
    // `SHIELD` ist die Rueckfrage aus Z. 3070 (Abweichung Nr. 201). Sie steht
    // bewusst am ENDE des Enums, damit die Zahlenwerte von WEAPON/ARMOR gleich
    // bleiben, und sie taucht in `_current_menu_timer_mode()` NICHT auf: Z. 3072
    // fuehrt keinen `Z`-Zaehler, die Frage laeuft ohne Zeitablauf.
    struct EquipmentPrompt {
        static constexpr Int NONE = 0;
        static constexpr Int WEAPON = 1;
        static constexpr Int ARMOR = 2;
        static constexpr Int SHIELD = 3;
        static const Dictionary& dictionary();
    };
    struct EquipmentPromptReturn {
        static constexpr Int EXPLORATION = 0;
        static constexpr Int COMBAT = 1;
        static constexpr Int CRYPT = 2;
        static const Dictionary& dictionary();
    };
    // ----- Kampf -----

    // Vom Klangbeginn bis "--- KONFLIKT ---", mit dem schnellen Kern gemessen.
    static constexpr double ENCOUNTER_SOUND_SECONDS = 0.94;
    inline static const String MAG_LIGHT_SOUND = "dungeon_spell_mag_licht"_s;
    static constexpr Int MAG_LIGHT_FLASH_COLOR = 7;
    // Wie im Taktikkampf: hoechstens `FNR(6)+1` = 7 Runden (Z. 2410), die
    // Obergrenze ist nur der Schutz gegen eine Endlosschleife im Rundenkopf.
    static constexpr Int MAX_STUNNED_COMBAT_ROUNDS = 16;

    // Loest die laufende Pause auf. Privat, aber als Signal deklariert, weil
    // `await` einen Emitter braucht -- der Tastendruck kommt aus
    // `_unhandled_input()`, nicht aus dem Meldungsfluss.
    Signal _key_pause_released{this, "_key_pause_released"_s};

    // Eingabesteuerung fuer Ego-3D-Dungeons (Stufe 16, urspruenglich fuer die
    // Schatzhoehle gebaut). KEINE Questlogik, KEINE direkten Savegamezugriffe,
    // KEIN direkter Kampfstart -- delegiert Fachlogik ausschliesslich an
    // DungeonTurnProcessor/DungeonTransitionService und ruft fuer Kampf/Tod nur
    // die bereits bestehenden zentralen GameStateData-Einstiegspunkte auf
    // (begin_encounter()/request_death()), exakt wie WorldMapView/
    // DruidCottageController es fuer ihre Systeme tun. Nutzt IngameScreen als
    // zentrale Layoutkomponente; kennt selbst keine konkreten Pixelpositionen.
    //
    // `dungeon_id` ist exportiert (siehe schatzhoehle.tscn/kroloc_castle.tscn)
    // statt hartkodiert, damit beide Ego-3D-Dungeons denselben Controller
    // wiederverwenden (siehe docs/kroloc_castle_original_inventory.md Abschnitt
    // 9 fuer die Original-Regelabweichungen, die DungeonMapData bereits pro
    // Dungeon mitbringt). Burg-Kroloc-spezifisch kommt nur die Gruft-
    // Kampfschleife hinzu (siehe _is_in_crypt_combat unten).
    String dungeon_id = "schatzhoehle"_s;
    Ref<IngameScreen> _ingame_screen;
    // Laufender Dungeon-Kampf (siehe docs/dungeon_combat_screen_analysis.md).
    // Anders als auf der Weltkarte gibt es KEINEN Szenenwechsel: der Kampf
    // laeuft im stehenden Dungeonbild, das Monster wird nur darueber gelegt.
    Ref<DungeonCombatState> _dungeon_combat;
    Ref<Dungeon3DView> _dungeon_view;
    Ref<DungeonCatalog> _catalog;
    Ref<DungeonMapData> _map_data;
    Ref<DungeonTurnProcessor> _turn_processor;
    Ref<RandomNumberGenerator> _rng;
    String _last_error;
    bool _is_transitioning = false;
    // Leerlaufzaehler der KAMPFschleife (Z. 1110 `Z=Z+1:IFZ>600THENPRINT
    // "WARTEN...":GOTO2000`). Eine eigene Instanz, weil das Original in jeder
    // Eingabeschleife ein eigenes `Z` fuehrt -- die Erkundungsschleife (Z. 110)
    // zaehlt unabhaengig davon und hat ihren eigenen Zaehler weiter unten
    // (`_explore_round_timer`). Die dritte Schleife, die Gruft von Burg Kroloc
    // (twnp Z. 5621, Schwelle 100 statt 600), hat ebenfalls einen eigenen:
    // `_crypt_round_timer`, weiter unten. Bis zum 2026-08-28 stand hier, sie
    // "hat noch keinen -- ihre Dauer ist nicht gemessen"; das war seit dem
    // 2026-08-19 falsch (Abweichung Nr. 218). Gemessen sind 351 Jiffies.
    //
    // Die Dauer ist gemessen, nicht geschaetzt: 671 Jiffies fuer 600 Durchlaeufe
    // an der echten Programmposition (92 Zeilen davor), siehe
    // RoundTimerService-Klassendoku.
    Ref<RoundTimerService> _combat_round_timer;
    // Leerlaufzaehler der ERKUNDUNGSschleife (Z. 110/112):
    //
    //   110 Z=Z+1:IFZ>600GOTO200
    //   112 GETU$:IFU$=""GOTO110
    //   200 PRINT"WARTEN...":GOTO100
    //
    // Ein eigener Zaehler neben dem des Kampfes -- im Original fuehrt jede
    // Eingabeschleife ihr eigenes `Z`, und beide koennen nie gleichzeitig
    // laufen. Der Ablauf endet auf demselben Weg wie jede andere Taste: eine
    // Meldung und ein voller Zug (`GOTO100`).
    Ref<RoundTimerService> _explore_round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;
    // Leerlaufzaehler der GRUFTSCHLEIFE (twnp Z. 5620/5621/5629):
    //
    //   5620 SYS5681:PRINT"{05}@{C7}{9D}";:Z=.
    //   5621 Z=Z+1:IFZ>100THENPRINT"WARTEN...{13}":GOTO5631
    //   5629 IFU$=""GOTO5621
    //   5631 ... "DER GRAF GREIFT DICH AN!"
    //
    // **Die kuerzeste Schwelle des Spiels** -- 100 statt 499/600 -- und
    // zugleich die langsamste Zaehlrate (0,2875 Z/Jiffy). Beides zusammen
    // ergibt **351 Jiffies = 5,85 s**, am laufenden Gruftkampf gemessen
    // (2026-08-19, zwei Laeufe mit 0,03 % Abweichung, siehe
    // docs/idle_loop_measurement_method.md Abschnitt 8).
    //
    // Wer hier zoegert, wird angegriffen -- und zwar mehr als doppelt so
    // schnell wie in der Erkundungsschleife desselben Treibers.
    Ref<RoundTimerService> _crypt_round_timer;
    Ref<RoundTimerService> _menu_round_timer;
    Int _menu_timer_mode = MenuTimer::NONE;
    Ref<DungeonTurnResult> _last_result;
    // F3-Debugfeld "transition_id" (Stufe 19): benennt, WELCHE Art Uebergang
    // gerade lief/zuletzt lief -- keine echten eindeutigen IDs pro Uebergang
    // noetig (nur eine aktive Dungeon-Sitzung gleichzeitig), daher reicht eine
    // Klassifizierung.
    String _transition_kind = "none"_s;
    // Waehrend einer laufenden Kamera-Animation eingegangene Eingaben, in
    // Druckreihenfolge (FIFO) -- verhindert, dass schnell aufeinanderfolgende
    // Tastendruecke (z. B. 3x rechts drehen) waehrend der kurzen
    // Animationssperre stillschweigend verloren gehen ODER zu einer falschen
    // Endausrichtung fuehren, weil nur die LETZTE von mehreren gleichartigen
    // Eingaben uebernommen wird (siehe docs/dungeon3d_camera_and_movement.md
    // Abschnitt "Eingabepufferung" -- eine fruehere Puffertiefe-1-Fassung hatte
    // genau dieses Problem: 3x rechts drehen ergab nur 2 tatsaechliche
    // Drehungen).
    //
    // Seit Nr. 537 der Tastaturpuffer des KERNAL: er nimmt jede Taste, auch
    // waehrend der Suchpunkte.
    Ref<TypedAheadKeys> _typed_keys;
    // Wartezeit je Suchpunkt (Z. 6000), im laufenden `twnp` gemessen -- siehe
    // DungeonDoorService.SEARCH_DOT_DELAY_SECONDS. Setzbar wie in der Stadt:
    // bei `0.0` laeuft die Anzeige ohne jedes `await` synchron durch, damit
    // Tests keine echte Zeit verbrauchen.
    double search_dot_delay_seconds = 0.0;
    // Waehrend die fuenf Punkte laufen, nimmt der Dungeon keine Eingaben an --
    // wie die Stadt (CityController._is_searching) und wie das Original, dessen
    // Zaehlschleife die Hauptschleife aufhaelt: Z. 6000 fragt kein `GETU$` ab.
    bool _is_searching = false;
    // Nr. 558: zwischen `DU KONZENTRIERST DICH...` und der Wirkung.
    bool _is_concentrating = false;
    // Nur die fuenf Punkte: getippte Tasten wirken danach (Nr. 537).
    bool _prints_search_dots = false;
    // Waehrend die Splitter-Szene laeuft (twnm Z. 5510-5552, Nr. 241.5), nimmt
    // der Dungeon ebenfalls keine Eingaben an -- aus demselben Grund wie beim
    // Suchzug: die Zeilen halten die Hauptschleife auf, und das naechste
    // `GETU$` kommt erst mit Z. 100 wieder dran.
    bool _is_playing_shard_sequence = false;
    // Zeitfaktor der Splitter-Szene. Bei `0.0` laeuft sie ohne jedes `await`
    // synchron durch, damit Tests keine echte Zeit verbrauchen -- dasselbe
    // Muster wie `search_dot_delay_seconds`, nur als Faktor, weil die Szene
    // drei verschiedene gemessene Wartezeiten kennt.
    double shard_sequence_time_scale = 1.0;
    // Die Tastendruck-Pausen des Raumtexts (`twnm` Z. 5614/5620, Nr. 242.3).
    // Auf `false` gesetzt laufen die Meldungen ohne Unterbrechung durch --
    // gebraucht von Tests, die den Schatzlagerraum nur durchqueren und nicht
    // auf eine Taste warten koennen.
    bool key_pauses_enabled = true;
    // Waehrend einer solchen Pause nimmt der Dungeon nur noch die eine Taste
    // an, die sie beendet.
    bool _awaiting_key_pause = false;
    Variant _non_combat_spell_conversation;
    Ref<InventoryOverviewMenu> _inventory_overview_menu;
    Ref<GameStateData> _editor_preview_state;
    // BENUTZE-Eingabezustand (siehe docs/crystal_shard_bonus_room_original_analysis.md
    // Abschnitt 2.3): sammelt bis zu vier Buchstaben, analog zum bestehenden
    // Muster in NpcKeywordConversation.handle_letter(), aber ohne separate
    // Konversationsklasse, da die Schatzhoehle keinen NPC-Dialog fuehrt.
    bool _is_awaiting_use_word = false;
    String _use_word_buffer;
    Int _equipment_prompt = EquipmentPrompt::NONE;
    Int _equipment_prompt_return = EquipmentPromptReturn::EXPLORATION;
    // Die Waffe, deren Schildfrage gerade offen steht (Z. 3070, Nr. 201).
    Int _shield_prompt_weapon_index = -1;
    // Grafenkampf-Gruft in Burg Kroloc (siehe kroloc_crypt_combat_service.gd).
    // Rein transienter UI-Zustand, analog zu DragonLairEncounterState NICHT im
    // Savegame gefuehrt (siehe docs/kroloc_castle_original_inventory.md
    // Abschnitt 7.2/9: kein Original-Speicherzustand fuer den laufenden Kampf,
    // nur das permanente Sieg-Flag original_49359_graf_kroloc_defeated). Nach
    // Laden eines Spielstands, der mitten auf der Gruft-Zelle steht, wird die
    // Kampfschleife beim naechsten Betreten/Verlassen der Zelle neu ausgeloest.
    bool _is_in_crypt_combat = false;
    // Klangrampe beim Eintritt (Z. 5618) und Zerfall des Grafen (Z. 5383): das
    // Original liest dort keine Taste.
    bool _is_playing_crypt_sequence = false;
    // ----- Eingabe -----

    // Die Pausenanzeige, solange sie laeuft (`twnm`/`twnp` Z. 149 -> 31000 der
    // G64). Sie gibt es in der Referenzauflage nur auf der Weltkarte.
    Ref<PauseBannerView> _pause_banner;
    bool _is_announcing_encounter = false;
    TypedArray<Dictionary> _spell_steps_before_combat;
    // ----- Dungeon-Kampf (siehe docs/dungeon_combat_screen_analysis.md) -----

    // Tastenbelegung der Original-Kampfschleife (Z. 1130-1190):
    // A = Attacke, "/" bzw. Pfeil-runter = Rueckzug, W = Waffe benutzen,
    // Z = Zauberspruch, I = Inventur, Bewegungstasten werden abgewiesen, alles
    // andere ergibt "WIE BITTE..?".
    //
    // `W` ist auch hier der Waffenwechsel (Z. 1136), nicht die Vorwaertstaste --
    // seit dem 2026-08-11 gilt das im ganzen Dungeon, nicht nur in dieser
    // Schleife (siehe _movement_action_for_key()). Die Bewegungstasten des
    // Originals sind `@ ; :`, Zeichen, die dieser Port nicht uebernimmt; der
    // Bewegungsversuch laeuft deshalb ueber die Pfeiltasten.
    // Ob die letzte Taste der Kampfschleife die Vorwaertstaste war (`U$="@"`).
    // Nur sie laesst den Rundenkopf hinter dem Kampfausgang Gift wuerfeln
    // (Z. 100, siehe _after_combat_step()).
    bool _last_combat_key_was_forward = false;
    // Zeigt die Meldungen eines Kampfschritts, spielt die Bildschirmblitze und
    // raeumt am Kampfende auf.
    // Verhindert den Wiedereintritt: `_after_combat_step()` ruft den Loeser am
    // Ende auf, und der steckt mitten in dessen Schleife.
    bool _resolving_stunned_combat_turns = false;
    // Wann die Klaenge des laufenden Kampfzugs aus sind, in Millisekunden der
    // Laufzeituhr.
    Int _combat_sounds_end_msec = 0;
    // Der Spieler ist betaeubt und wartet auf die naechste Runde: keine Eingabe.
    bool _awaiting_stunned_round = false;
    // Bildschirmblitz statt Marker-Kachel (Analyse Abschnitt 4: POKE53281,<n>).
    // Rein dekorativ -- nie awaited, der Kampfzustand ist zu diesem Zeitpunkt
    // bereits vollstaendig synchron abgeschlossen (identisches Muster wie
    // CombatFieldController._play_attack_animation()).
    //
    // Faktor auf die Blitzdauern aus `DungeonFlashTiming`. Testsuiten setzen ihn
    // auf `0.0` -- dann laeuft _play_sound_steps() ohne `await` durch.
    double combat_flash_seconds = 1.0;
    // Blitz UND Klang eines Schritts -- im Original stehen beide auf derselben
    // Zeile (`POKE53281,5:GOSUB30054`), deshalb hier auch in derselben Schleife.
    //
    // Bedient BEIDE Klangwege dieses Bildschirms, den Kampf
    // (DungeonCombatState.last_combat_steps) und die Fallen
    // (DungeonTrapResult.sound_steps) -- sie haben dieselbe Schrittform, weil sie
    // im Original dieselbe Bauart haben: eine Zeile, die faerben kann, aber nicht
    // muss, und eine gemeinsame Klangunterroutine ruft.
    //
    // KORRIGIERT gegenueber der ersten Fassung: die faerbte per
    // `_ingame_screen.modulate` den GANZEN Bildschirm ein, also auch Grafik und
    // Text. Das Original setzt `POKE53281`, die Hintergrundfarbe -- Zeichen und
    // Rahmen bleiben unberuehrt. Jetzt ueber IngameScreen.apply_screen_flash(),
    // denselben Weg, den der Weltkarten-Kampf nimmt.
    //
    // `let_ring` (Nr. 353, nur die Kaempfe): der naechste Schritt wartet, bis
    // der laufende Klang aus ist. Ohne das lagen zwischen Spieler- und
    // Gegnerschlag nur die 0,08 s des Blitzes, ohne Blitz gar nichts -- der
    // Gegenschlag schnitt den eigenen Schlag ab. Fallen klappern absichtlich
    // schnell und bleiben, wie sie sind.
    //
    // Ein neuer Aufruf loest den alten ab (`_sound_steps_run`): wer schneller
    // tippt, als es klingt, hoert den neuen Zug und nicht beide durcheinander.
    Int _sound_steps_run = 0;
    bool _sound_steps_running = false;
    // Gift und Hunger des Rundenkopfs (Z. 100/102), der dem Kampfende oder dem
    // Zauber folgt: im Original klingen sie erst, wenn dessen Zeilen durch sind
    // (Nr. 525).
    TypedArray<String> _sounds_after_steps;
    // Nr. 548: solange laeuft der Zug noch, wenn der Spieler darin stirbt -- alle
    // ausstehenden Anschlaege, der letzte bis zum Ende seiner Schleife (Nr. 505).
    Int _sound_steps_end_msec = 0;

    Dungeon3DController();
    void _ready() override;
    void _process(double delta) override;
    void _advance_combat_round_timer(double delta);
    void _advance_explore_round_timer(double delta);
    void _advance_crypt_round_timer(double delta);
    Int _current_menu_timer_mode();
    double _menu_timer_duration(Int mode);
    Ref<InputEventKey> _timeout_key_event();
    void _advance_menu_round_timer(double delta);
    Ref<RoundTimerService> get_menu_round_timer();
    Ref<RoundTimerService> get_crypt_round_timer();
    Ref<RoundTimerService> get_combat_round_timer();
    Ref<RoundTimerService> get_explore_round_timer();
    void _resolve_nodes();
    String get_last_error();
    Ref<DungeonTurnResult> get_last_result();
    Ref<DungeonMapData> get_map_data();
    bool is_transitioning();
    void _load_and_start();
    bool _resume_special_room(Ref<GameStateData> game_state, Ref<DungeonRuntimeState> state);
    void _show_entry_description();
    void _process_dungeon_entry_turn();
    bool is_paused();
    Ref<PauseBannerView> get_pause_banner();
    void _begin_pause();
    void _resume_from_pause();
    void _unhandled_input(Ref<InputEvent> event) override;
    Int _movement_action_for_key(Ref<InputEvent> event);
    Task<void> _on_camera_animation_finished();
    void _replay_typed_keys();
    Task<void> _run_action(Int action);
    Task<void> _apply_action_result(Ref<DungeonTurnResult> result, Int action);
    void _redraw_after_move(Ref<DungeonTurnResult> result, Ref<DungeonRuntimeState> state, Int action);
    bool _handle_turn_death(Ref<GameStateData> game_state, Ref<DungeonTurnResult> result);
    void _run_idle_turn(Int poison_action = -1);
    void _update_map_name_banner(Ref<DungeonLevelData> level);
    void _update_map_name_banner_text(Int level_number);
    void _update_compass_banner(Ref<DungeonRuntimeState> state);
    Dictionary prepare_death_viewport();
    void _apply_darkness(Ref<DungeonRuntimeState> state);
    void _ignite_torch();
    void _ingame_screen_lines(TypedArray<String> action_lines, String result_line, Color result_color);
    void _start_use_word_input();
    void _handle_use_word_input(Ref<InputEvent> event);
    Task<void> _run_use_item(String keyword);
    Task<void> _play_crystal_shard_sequence(TypedArray<String> closing_sounds);
    Task<bool> _wait_shard_pause();
    Task<bool> _wait_shard_seconds(double seconds);
    void _show_shard_overlay(Ref<Texture2D> texture);
    void _hide_shard_overlay();
    void _handle_crypt_combat_input(Ref<InputEvent> event);
    void _run_crypt_action(String kind);
    void _show_count(Int color_index = KrolocCryptCombatService::COUNT_COLOR_INDEX);
    Task<void> _wait_crypt_seconds(double seconds);
    Task<void> _play_count_destruction();
    Task<void> _finish_crypt_action(Ref<DungeonTurnResult> result);
    Task<void> _leave_to_overworld();
    Task<bool> _play_exit_scene();
    Task<void> _begin_encounter(Ref<WorldEncounterData> encounter);
    Task<bool> _hold_for_encounter_sound();
    void _start_non_combat_spell_conversation();
    void _start_combat_spell_conversation();
    Task<void> _handle_combat_spell_input(Ref<InputEvent> event);
    void _start_equipment_prompt(Int kind, Int return_loop);
    void _handle_equipment_letter_input(Ref<InputEvent> event);
    void _open_shield_prompt(Ref<CharacterData> character, Int weapon_index, TypedArray<String> lines, Int return_loop);
    void _handle_shield_prompt_input(Ref<InputEvent> event);
    void _echo_equipment_letter(Int letter_min, Int index);
    TypedArray<String> _advance_spell_menu(Ref<InputEventKey> key_event);
    Task<bool> _hold_for_concentration(TypedArray<String> messages);
    void _replay_spell_answer();
    Task<void> _handle_non_combat_spell_input(Ref<InputEvent> event);
    TypedArray<Dictionary> _spell_sound_steps();
    void _open_inventory_overview();
    void _on_inventory_overview_closed();
    void _bind_status_panel(Ref<GameStateData> game_state);
    void _update_status(Ref<DungeonTurnResult> _result);
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _update_debug_text();
    void _mark_heal_amount_digit_field();
    void _show_message(String text);
    Task<void> _show_turn_messages(Ref<DungeonTurnResult> result);
    Task<void> _echo_search_lines(Ref<DungeonTurnResult> result);
    TypedArray<String> _split_message_lines(TypedArray<String> messages);
    void _echo_action_lines(TypedArray<String> messages);
    void _echo_action(String text);
    void _append_message_lines(TypedArray<String> messages, Color color = IngameScreen::DEFAULT_MESSAGE_COLOR);
    Color _message_color(Ref<DungeonTurnResult> result, Int index, Color fallback = IngameScreen::DEFAULT_MESSAGE_COLOR);
    void _append_coloured_messages(Ref<DungeonTurnResult> result, Int from_index = 0);
    void _echo_first_message(Ref<DungeonTurnResult> result);
    Task<void> _append_message_lines_with_pauses(Ref<DungeonTurnResult> result, Int from_index = 0);
    Task<bool> _play_stages(Ref<DungeonTurnResult> result, Int index);
    void _show_stage_arch(Int arch_state);
    Task<void> _hold_for_strikes(TypedArray<String> sounds);
    Task<bool> _wait_for_key_pause();
    void _show_turn_head_messages(Ref<DungeonTurnResult> result);
    Color _turn_head_message_color(String line);
    void _show_error(String message);
    void _consume_input();
    void _perform_scene_transition(String scene_path);
    Ref<GameStateData> _get_game_state();
    void _handle_combat_input(Ref<InputEvent> event);
    bool _handle_combat_submenu_input(Ref<InputEvent> event);
    Int resolve_stunned_combat_turns();
    Task<void> _run_stunned_combat_turns();
    void _note_combat_sounds(TypedArray<Dictionary> steps);
    bool _has_stunned_combat_round();
    Task<void> _after_combat_step(TypedArray<String> messages);
    Task<bool> _hold_view_until_combat_sounds_end();
    void _turn_about_after_escape();
    void _show_combat_lines(TypedArray<String> lines, Array spans);
    void _append_with_color_spans(TypedArray<String> lines, Array spans);
    void _ingame_screen_idle_cursor();
    Task<void> _play_sound_steps(TypedArray<Dictionary> steps, bool let_ring = false);
    double seconds_until_turn_end();
    double _sound_steps_seconds(TypedArray<Dictionary> steps, bool let_ring);
    Task<void> _strike_sound_steps(TypedArray<Dictionary> steps, bool let_ring, Int run);
    Task<bool> _let_sound_ring(Int ring_until_msec, Int run);
    Ref<DungeonCombatState> get_dungeon_combat();
};

}  // namespace ddd
