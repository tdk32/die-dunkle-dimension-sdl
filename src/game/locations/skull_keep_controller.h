// Uebersetzt aus scripts/locations/skull_keep_controller.gd
#pragma once

#include "engine/engine.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

class CharacterData;
class CityMapData;
class CityMapRenderer;
class CityPlayerController;
class GameStateData;
class HeldStepPacer;
class IngameScreen;
class LocationDialogueRenderer;
class LocationDialogueStep;
class NonCombatSpellConversation;
class PacedWait;
class RoundTimerService;
class SkullKeepCombatBeat;
class SkullKeepCombatPlayback;
class SkullKeepCredits;
class SkullKeepCrystalConversation;
class SkullKeepGuardian;
class SkullKeepTileCatalog;

// Duenner Controller fuer die Schaedelfeste (Area 16, Endgebiet), siehe
// docs/skull_keep_analysis.md Abschnitt 9, Schritt 2.
//
// Bewusst KEIN CityController und kein zweites Kartendatenmodell: die
// Schaedelfeste benutzt das Stadt-Kartenformat (35x43, Analyse Abschnitt 1),
// deshalb werden CityMapData/CityMapLoader/CityMapRenderer/
// CityPlayerController unveraendert wiederverwendet -- dasselbe Vorgehen
// wie bei den Magierorden (Skill Abschnitt 5.1). Der Ort hat KEINE NPCs
// (Z. 240-241), also entfaellt der komplette NPC-/Turn-Apparat.
//
// Enthalten sind Bewegung, Ausgang, die im Original gesperrten Tasten und
// der Waechterkampf (Z. 400-664; die Regeln liegen in
// SkullKeepCombatService, hier steht nur die Verdrahtung).
// Ebenfalls enthalten sind das Kristall-Raetsel (Z. 2000-2454) ueber Taste
// "B" (Regeln in SkullKeepCrystalConversation), der Abspann
// (SkullKeepCredits) und das Erzdaemon-Ereignis (Z. 290-322, Regeln in
// SkullKeepArchdemonService).
class SkullKeepController : public Node2D {
    DDD_CLASS(SkullKeepController, Node2D)
public:
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    // Der Fels der Schaedelfeste. Z. 3021 des BANNBRECHERs macht aus genau
    // diesem Wert eine Gangkachel (`IFPEEK(H+J)=.THENPOKEH+J,11`), und Z. 2 des
    // Treibers faerbt ihn weiss (`POKE51200,1` -- 51200 ist $C800+0, die
    // Farbtabellenzelle der Kachel 0).
    static constexpr Int ROCK_TILE_ID = 0;
    static constexpr Int ROCK_COLOR_INDEX = 1;
    // Z. 3026/3028 blenden den Fels nach dem gelungenen Spruch in vier Stufen
    // aus und Z. 3030 stellt ihn zurueck:
    //
    //   3026 FORI=0TO500:NEXT:POKE51200,15:SYS4361:FORI=0TO500:NEXT:POKE51200,12:SYS4361
    //   3028 FORI=0TO500:NEXT:POKE51200,11:SYS4361:FORI=0TO500:NEXT:POKE51200,0:SYS4361
    //   3030 POKE51200,1:GOTO100
    //
    // Weiss -> hellgrau -> mittelgrau -> dunkelgrau -> schwarz, jede Stufe mit
    // einem Bildneuaufbau. Die Pause steht VOR der Farbe, das Bild bleibt also
    // nach dem Klang erst einmal stehen. Z. 3030 setzt ohne Pause und ohne
    // `SYS4361` zurueck -- der Neuaufbau kommt aus dem Rundenkopf.
    static const TypedArray<Int>& BANNBRECHER_FADE_COLOR_INDICES();
    // `twnq` Z. 5032-5038 `POKE51204,n:POKE51208,n` -- die Farbtabellenzellen
    // `$C800+4` und `$C800+8`. Die Explosion des Abspanns treibt beide durch
    // dieselbe Farbfolge (Nr. 240.7).
    //
    // **Und sie trafen die Zielfarben nicht (Abweichung Nr. 256, gebaut am
    // 2026-09-05).** `TileData.modulate` multipliziert; exakt wird das nur bei
    // einer weiss gezeichneten Kachel. Diese beiden waren es nicht -- mit
    // Nr. 255 trugen sie im Atlas die Treiberfarbe **2** (Rot), weil `twnq`
    // Z. 3 sie dorthin setzt, und lagen im Mittel 122 RGB-Einheiten neben der
    // Zielfarbe. Gelb aus Rot gibt es multiplikativ nicht.
    //
    // Der Bau sitzt im Atlas und nicht hier: die elf Kacheln, deren Farbe
    // `twnq` zur Laufzeit umschreibt, liegen weiss im Atlas und bekommen ihre
    // Grundfarbe beim Laden von `TileAtlasCatalog.apply_base_colors()`. Der
    // Ruhezustand ist damit unveraendert -- das Vorschaubild der Feste ist vor
    // und nach dem Umbau byteweise dasselbe -- und jede Animationsstufe trifft
    // exakt.
    static const TypedArray<Int>& LANDSCAPE_TILE_IDS();
    // Ein Schritt ist `FORI=0TO500:NEXT` **plus** der Neuaufbau `SYS4361`
    // dahinter -- also die Zeit von einer sichtbaren Farbe bis zur naechsten.
    // Am 2026-08-29 im laufenden `twna` gemessen, **im Programmmodus** und
    // zweimal im selben Lauf (Abweichung Nr. 233):
    //
    //   FORI=0TO500:NEXT   653 Jiffies / 20  = 32,65 Jiffies = 0,5443 s
    //   SYS4361            288 Jiffies / 200 =  1,44 Jiffies = 0,0240 s
    //   ------------------------------------------------------------
    //   ein Schritt                            34,09 Jiffies = 0,5683 s
    //
    // **Der Programmmodus ist hier entscheidend.** Dieselbe Schleife im
    // Direktmodus nach einem RUN/STOP liefert reproduzierbar **850** statt
    // 653 Jiffies -- 30 % zu viel, in drei Treibern und fuenf Laeufen gleich.
    // Genau darauf beruhte der Zwischenwert 0,733 s aus Nr. 232. Das Original
    // laeuft im Programmmodus, also gilt 653.
    //
    // Gegenprobe: 32,65 / 501 = 0,0652 Jiffies je Schleifendurchlauf; in
    // nacktem BASIC sind es 0,0642. Der Treiber-IRQ kostet die Schleife also
    // rund **1,5 %**, nicht die frueher geschaetzten 11 % und nicht die aus
    // dem Direktmodus abgelesenen 32 %.
    //
    // Der urspruengliche Wert 0,85 s war damit **50 % zu hoch**. Er stammte
    // aus der Grundlinie `B` der Pausetasten-Messung, und die misst eine
    // **andere Schleifenform** (`FORK=1TO500` / `REM` / `NEXTK` ueber drei
    // Zeilen; nachgemessen 53,85 Jiffies gegen 32,15 fuer die einzeilige).
    static constexpr double BANNBRECHER_FADE_STEP_SECONDS = 0.568;
    // Z. 3020-3021: so lange sucht die Schleife den Fels ab, bevor es blitzt.
    static constexpr double BANNBRECHER_LEAD_SECONDS = 1.34;
    // `twnq` Z. 410 und 426/428 -- der Waechter wird sichtbar (Abweichung
    // Nr. 254.1).
    //
    //   410 GOSUB999:FORI=0TO31:POKE3928+I,PEEK(2800+I):NEXT:MA=FNR(2)-1
    //   424 POKEJ,40:MP(I)=J:NEXT:SYS4361:POKE198,0:IFMA=.GOTO500
    //   426 FORI=0TO16STEP16:FORJ=0TO7:POKE3928+I+J,PEEK(3080+I+J)
    //   428   POKE3936+I+J,PEEK(3088+I+J):FORK=0TO5:NEXTK,J,I
    //
    // Kachel 40 ist die **Chamaeleonkachel** des Ortes. Ihre vier Zeichen
    // (235-238) stehen im ausgelieferten `ddd.chrq.prg` auf uninitialisiertem
    // Speicher -- der Atlaseintrag der Kachel 40 zeigt deshalb Rauschen und
    // darf fuer den Waechter NICHT benutzt werden. Was er zeigt, entscheidet
    // der Treiber zur Laufzeit:
    //
    // * Z. 410 kopiert 32 Byte ab 2800 hinein -- die Zeichen 94-97, also
    //   **Kachel 11 (Gang)**. Die frisch gesetzten Waechter (Z. 424) sind
    //   damit unsichtbar, und fuer Phantome bleibt es dabei (`IFMA=.GOTO500`).
    // * Nur fuer Golems laufen Z. 426/428 hinterher und ersetzen dieselben
    //   32 Byte durch die Zeichen 129-132, also **Kachel 18**.
    //
    // Die 16 Schritte fuellen erst die obere, dann die untere Kachelhaelfte,
    // jede Bildzeile von 0 nach 7 -- **kein Wachsen von unten**, sondern ein
    // Vorhang von oben nach unten. Er laeuft an allen Waechtern gleichzeitig,
    // weil das Original die Zeichen und nicht die Zellen aendert.
    //
    // `$C800+40` bleibt dabei auf 12 (Mittelgrau); kein `POKE51240` ruehrt
    // daran. Der Golem ist grau, nicht weiss wie Kachel 18 im Atlas.
    inline static const String GOLEM_GROWTH_CATALOG_PATH = "res://data/skull_keep/skull_keep_golem_growth.json"_s;
    // Eigene Atlasquelle neben der Kachelquelle 0 -- die 17 Bilder gehoeren
    // nicht in den Kachelatlas, sie sind keine Kachelarten des Ortes.
    static constexpr Int GOLEM_GROWTH_SOURCE_ID = 1;
    // Am 2026-09-04 im **laufenden** `twnq` gemessen (Abweichung Nr. 254.1).
    // Der Treiber lief bis in seine Erkundungsschleife, die Variablentabelle
    // ist aus VARTAB gelesen (28 Eintraege, `I` an 1) und mit `Q0`, `Z`, `J`,
    // `MA`, `MN`, `K` auf den Stand von Z. 428 gebracht -- `J` an 29, `K` an
    // 32. 50 Durchlaeufe von Z. 426/428 kosteten 2776 Jiffies, die leere
    // Zaehlschleife darum 3:
    //
    //   (2776 - 3) / 50 = 55,46 Jiffies = 0,9243 s fuer die ganze Animation
    //   55,46 / 16      =  3,4663 Jiffies = 0,05777 s je Schritt
    //
    // Ein zweiter Lauf desselben Aufbaus gab 55,24 -- **0,4 % Abstand**.
    //
    // Zwei Dinge, die den Wert tragen:
    //
    // * Die Kontrollzeile `FORI=0TO500:NEXT` kostet auf dieser Plattform
    //   **32,35** Jiffies. Dokumentiert sind aus `twna` 32,65 (Nr. 233); die
    //   Messung steht damit auf demselben Takt wie alle frueheren.
    // * Ein IRQ-Zuschlag ist NICHT zu rechnen. `$0314` steht in `twnq` auf dem
    //   KERNAL-Wert `$EA31` -- der Ort installiert keinen eigenen
    //   Rasterinterrupt --, und gemessen wurde ohnehin im laufenden Treiber.
    static constexpr double GOLEM_GROWTH_STEP_SECONDS = 0.05777;
    // Der Ueberfall (Z. 400-424), im laufenden `twnq` gemessen (Nr. 516): der
    // Klang ueber der alten Karte, dann "--- KONFLIKT ---" allein, dann sucht
    // Z. 422 je Waechter ein freies Gangfeld (0,1-0,13 s, je nach Wuerfel).
    static constexpr double AMBUSH_SOUND_SECONDS = 1.07;
    static constexpr double CONFLICT_SECONDS = 0.62;
    static constexpr double PLACE_ONE_GUARDIAN_SECONDS = 0.115;
    // `twnq` Z. 2400-2428 -- was zwischen dem falschen Wort und "WAS HAST DU
    // GETAN?" auf dem Bildschirm passiert (Abweichung Nr. 254.2).
    //
    //   2401 SYS6041:POKES+5,14:POKES+12,14:POKES+19,14
    //   2402 POKES+1,3:POKES+8,4:POKES+15,5:POKEV+33,1:POKEV+32,1
    //   2404 POKES+4,129 x3:FORI=0TO500:NEXT:POKE892,26
    //   2406 POKEV+33,7:POKEV+32,7:POKEV+23,3:POKEV+29,3:POKEV,80:POKEV+1,138
    //   2408 POKEV+2,80:POKEV+3,138:SYS4361:FORI=0TO400:NEXT:POKE2040,15:POKE2041,63
    //   2410 POKEV+33,10:POKEV+32,10:POKEV+21,3:POKE891,10:POKE890,10:POKE902,10
    //   2411 POKE901,10:SYS4361:FORI=0TO400:NEXT:K=2
    //   2420 POKEV+33,2:POKEV+32,2:FORI=0TO4:K=3-K:POKEV+21,K:FORJ=0TO88:NEXTJ,I
    //   2422/2424/2426 dasselbe mit 9, 11 und 0
    //   2428 POKEV+21,0:PRINT"WAS HAST DU"...
    //
    // Der Port hatte davon bis zum 2026-09-04 nur den Klang aus Z. 2401-2404
    // und den Text ab Z. 2428.
    //
    // `POKEV+32` ($D020, Rahmen) wird wie ueberall NICHT nachgebaut
    // (Auftraggeberentscheidung, Abweichung Nr. 223); der Hintergrund
    // ($D021) schon.
    static constexpr Int DOOM_BACKGROUND_WHITE = 1;
    static constexpr Int DOOM_BACKGROUND_YELLOW = 7;
    static constexpr Int DOOM_BACKGROUND_LIGHT_RED = 10;
    // Z. 2420-2426, je fuenf Blinkschritte.
    static const TypedArray<Int>& DOOM_BLINK_COLOR_INDICES();
    static constexpr Int DOOM_BLINK_STEPS_PER_COLOR = 5;
    // Z. 2410/2411 `POKE891,10:POKE890,10:POKE902,10:POKE901,10`. Der
    // Kachelpuffer ist 11 Zellen breit, Mitte 892 (Analyse Abschnitt 3.9) --
    // 890/891 liegen also zwei und eine Spalte westlich in der Spielerzeile,
    // 901/902 in der Zeile darunter. Zusammen ein 2x2-Block, und dort steht
    // der Kristall.
    static constexpr Int DOOM_LAVA_TILE = 10;
    static const TypedArray<Vector2i>& DOOM_LAVA_OFFSETS();
    // Z. 2408 `POKE2040,15` / `POKE2041,63` -- dieselben zwei Spritebloecke wie
    // im Abspann (Z. 5132), gebaut in Z. 7-11 aus dem Ortszeichensatz. Sprite 0
    // traegt Block 15, Sprite 1 Block 63.
    static const TypedArray<String>& DOOM_FIGURE_PATHS();
    // Z. 2406/2408 `POKEV,80:POKEV+1,138` und `POKEV+2,80:POKEV+3,138`: BEIDE
    // Sprites stehen auf derselben Stelle. Die VIC-Spritekoordinate zaehlt ab
    // dem Rahmenrand, Bildschirmpixel also (80-24|138-50) = (56|88).
    static constexpr Vector2 DOOM_FIGURE_POSITION = Vector2(56.0, 88.0);
    // Die drei Wartepunkte vor dem Blinken und der Blinkschritt selbst, am
    // 2026-09-04 im laufenden `twnq` gemessen (Abweichung Nr. 254.2, derselbe
    // Aufbau wie GOLEM_GROWTH_STEP_SECONDS):
    //
    //   FORI=0TO500:NEXT   20 Durchlaeufe 647 Jiffies -> 32,35 = 0,5392 s
    //   FORI=0TO400:NEXT   20 Durchlaeufe 532 Jiffies -> 26,60 = 0,4433 s
    //   Z. 2420-2426       20 Durchlaeufe 5738 Jiffies, Zaehlschleife 2
    //                      -> (5738-2)/20 = 286,8 Jiffies fuer 20 Blinkschritte
    //                      -> 14,34 Jiffies = 0,2390 s je Schritt
    //
    // Die Kontrollzeile stimmt mit den 32,65 Jiffies aus `twna` (Nr. 233) auf
    // 0,9 % ueberein -- die Messung steht auf demselben Takt wie alle frueheren.
    // Gegenrechnung fuer den Blinkschritt: 89 Durchlaeufe `NEXTJ,I` mit `J` an
    // Tabellenposition 29 kosten rechnerisch 89 * (0,0646 * 1,28 + 29 * 0,00232)
    // = 13,4 Jiffies; gemessen sind 14,3.
    static constexpr double DOOM_WAIT_LONG_SECONDS = 0.5392;
    static constexpr double DOOM_WAIT_SHORT_SECONDS = 0.4433;
    static constexpr double DOOM_BLINK_STEP_SECONDS = 0.2390;
    struct InputMode {
        static constexpr Int MOVEMENT = 0;
        static constexpr Int EXIT_CONFIRMATION = 1;
        static constexpr Int GUARDIAN_COMBAT = 2;
        static constexpr Int AWAITING_ATTACK_DIRECTION = 3;
        static constexpr Int CRYSTAL_CONVERSATION = 4;
        static constexpr Int CREDITS = 5;
        static constexpr Int BANNBRECHER = 6;
        static constexpr Int AWAITING_FLIGHT_KEY = 7;
        static const Dictionary& dictionary();
    };
    // Z. 240-241 / 130-131/191: der Ort weist diese Tasten mit eigenen Texten
    // ab, statt sie stumm zu ignorieren.
    static const TypedArray<String>& TALK_REJECTION_LINES();
    static const TypedArray<String>& OUTSIDE_ONLY_LINES();
    // Z. 130-131: die Aktion wird erst benannt, dann abgelehnt (Nr. 280).
    // `W` fehlt bewusst -- Z. 129 fuehrt hier nach 3500 (Zauberschwinge),
    // nicht nach 191.
    static const Dictionary& OUTSIDE_ONLY_ACTION_TEXTS();
    // Z. 190 -- die Sammelantwort auf jede Taste, die keine der zehn belegten
    // ist. Zwei Punkte, wie in fast allen Treibern.
    static const TypedArray<String>& UNKNOWN_KEY_LINES();
    // Z. 200 (draussen) und Z. 519 (Waechterkampf) -- derselbe Text in beiden
    // Schleifen, erreichbar ueber die Leertaste und ueber den Leerlaufzaehler.
    inline static const String WAIT_MESSAGE = "WARTEN..."_s;
    // Z. 607 -- die Richtungsabfrage des Angriffs, abgebrochen.
    inline static const String ATTACK_NO_DIRECTION_MESSAGE = "KEINE"_s;
    // Nr. 318: eine Leerzeile in der Zeilenfolge eines Kampfzugs (ein
    // `SYS5681` ohne eigene Ausgabe).
    inline static const String BLANK_COMBAT_LINE = ""_s;
    // Nr. 317: Z. 600/601 und 610-618.
    inline static const String ATTACK_HEADER = "ATTACKE"_s;
    inline static const String ATTACK_DIRECTION_PROMPT = "-RICHTUNG? "_s;
    static const Dictionary& ATTACK_DIRECTION_NAMES();
    // Der Leerlaufzaehler der Erkundungsschleife, Z. 105/110/120:
    //
    //   105 SYS5681:PRINT"{05}@{C7}{9D}";:Z=0:IFY=37GOTO3300
    //   110 Z=Z+1:IFZ>499GOTO200
    //   120 GETU$:IFU$=""GOTO110
    //
    // Anders als die Richtungsabfragen der dreizehn Stadttreiber (Nr. 59:
    // `252 GETU$:IFU$=""GOTO252` springt auf SICH SELBST und laesst `Z` stehen)
    // springt Z. 120 hier auf die ZAEHLZEILE zurueck -- der Zaehler laeuft
    // also wirklich hoch, und Z. 200 gibt "WARTEN..." aus und geht mit
    // `GOTO100` in den naechsten Zug. Derselbe Ausgang wie die Leertaste
    // (Z. 122).
    //
    // 529 Jiffies = 8,82 s sind **am laufenden Original gemessen**, nicht
    // hochgerechnet (docs/idle_loop_measurement_method.md Abschnitt 4).
    static constexpr double IDLE_WAIT_SECONDS = RoundTimerService::SKULL_KEEP_DURATION_SECONDS;
    // Der Waechterkampf fuehrt ZWEI eigene Zaehler, jeder mit eigener Dauer:
    //
    //   500 SYS5681:PRINT"{05}@{C7}{9D}";:Z=0
    //   501 Z=Z+1:IFZ>499GOTO519
    //   502 GETU$:IFU$=""GOTO501
    //   519 PRINT"WARTEN...{13}":GOTO1000
    //
    //   601 PRINT"{9E}-RICHTUNG? {05}{C7}{9D}";:Z=.
    //   602 Z=Z+1:GETU$:IFU$=""ANDZ<599GOTO602
    //   607 PRINT"KEINE{13}":GOTO1000
    //
    // Beide **am laufenden Kampf gemessen** (2026-08-19, siehe
    // docs/idle_loop_measurement_method.md Abschnitt 8) -- bis dahin zaehlte der
    // Port hier bewusst gar nicht, weil ein geerbter Wert bei der
    // Dungeonerkundung schon einmal 23 % danebenlag.
    //
    // Die Richtungsabfrage ist einzeilig und springt auf sich selbst -- und
    // zaehlt trotzdem, weil ihr `Z=Z+1` in DERSELBEN Zeile steht. Das ist der
    // Unterschied zu den dreizehn Stadttreibern aus Nr. 59, deren Z. 252 auf
    // sich selbst springt und die Zaehlzeile 250 dabei NICHT mehr erreicht.
    static constexpr double COMBAT_WAIT_SECONDS = RoundTimerService::SKULL_KEEP_COMBAT_DURATION_SECONDS;
    static constexpr double ATTACK_PROMPT_WAIT_SECONDS = RoundTimerService::SKULL_KEEP_ATTACK_PROMPT_DURATION_SECONDS;
    inline static const String WAIT_ORIGIN_MANUAL = "manual_wait"_s;
    inline static const String WAIT_ORIGIN_IDLE_TIMER = "idle_timer"_s;
    inline static const String WAIT_ORIGIN_ACTION = "action"_s;
    inline static const String WAIT_ORIGIN_RESUMED_FROM_MODAL = "resumed_from_modal"_s;
    inline static const String WAIT_PAUSE_MODAL = "modal"_s;
    // Z. 129 -> 3500-3552: `W` ist hier KEIN Buchstabenmenue wie in den
    // 3D-Dungeons, sondern eine feste Abfrage auf die Zauberschwinge
    // (`PEEK(49265)`, Waffenslot 18). Wortgleich mit dem Drachenlager
    // (`twnn` Z. 3000-3052, siehe DragonLairController) -- nur dass twnq
    // zusaetzlich `SH=0:POKE49167,0` setzt, den Schild also ablegt.
    inline static const String WEAPON_HEADER = "WAFFE BENUTZEN"_s;
    static const TypedArray<String>& WEAPON_EQUIP_READY_LINES();
    static const TypedArray<String>& WEAPON_EQUIP_NOT_OWNED_LINES();
    // **Und dann fliegt der Spieler raus** (Abweichung Nr. 153). Der
    // Drachenhort schliesst denselben Block mit `RETURN` ab, die
    // Schaedelfeste NICHT -- sie faellt eine Zeile weiter:
    //
    //     twnn 3052 SYS5681:PRINT"KÖNNTE, HAST DU{13}":SYS5681:PRINT"NOCH NICHT!{13}":RETURN
    //     twnq 3552 SYS5681:PRINT"KÖNNTE, HAST DU{13}":SYS5681:PRINT"NOCH NICHT!{13}
    //     twnq 3560 GOSUB990:PRINT"{9E}DU FLIEHST...{13}":FORI=0TO3E3:NEXT:RUN
    //
    // `GOSUB990` wartet auf eine Taste, dann kommt die Meldung, und `RUN`
    // startet den Treiber neu: Z. 1-25 bauen den Ort neu auf und setzen
    // `X=17:Y=36` -- den Eingang. Der Waechterkampf ist damit abgebrochen, die
    // Waechter sind neu gewuerfelt, die Werte des Charakters bleiben (sie
    // stehen in den Spielstandzellen ab 49152, die `RUN` nicht anfasst).
    //
    // Beide Aufrufstellen sind betroffen: Z. 129 (draussen) und Z. 508 (im
    // Waechterkampf) rufen `GOSUB3500`, und ohne Zauberschwinge kehrt es nie
    // zurueck.
    inline static const String WEAPON_FLIGHT_MESSAGE = "DU FLIEHST..."_s;
    // Z. 6000, hellrot. Denselben Zweizeiler haben ALLE sechzehn Ortstreiber
    // mit Ausgang, nur mit eigenem zweiten Wort -- siehe _leave_to_overworld().
    static constexpr Int FALLEN_PLAYER_TILE = 26;
    static const TypedArray<String>& LEAVE_MESSAGE_LINES();
    // Ueber Kacheln und Akteuren, damit das Bild den Kartenbereich verdeckt.
    static constexpr Int CREDITS_PICTURE_Z_INDEX = 100;
    // `twnq` Z. 5042-5046 — die Druckwelle des Abspanns (Abweichung Nr. 246).
    //
    // ```basic
    // 5042 SYS6041:POKES+5,76:POKES+4,129:FORI=0TO4:POKES+1,30+I*20:K=898-11*I
    // 5044   FORJ=0TO8:IFPEEK(K+J)=1THENPOKEK+J,10
    // 5046 NEXT:SYS4361:FORJ=0TO99:NEXTJ,I
    // ```
    //
    // **`K` zeigt nicht ins Farb-RAM.** Die Restliste führte diese Zeile bis
    // zum 2026-09-04 als „das Umfärben einzelner Farb-RAM-Zellen, für das der
    // Port keine Entsprechung hat". Sie zeigt in den **Kachelpuffer**
    // (`$0340…`, 11×11 um die Spielerzelle 892, Zeilenabstand 11 — belegt seit
    // 2026-08-19, Analyse Abschnitt 3.9). Damit ist es ein gewöhnlicher
    // Kachelwechsel, und `CityMapData.set_tile()` kann ihn seit jeher.
    //
    // Umgerechnet: `898-11*I` ist der ZEILENANFANG (Spalte X−5) der Kartenzeile
    // `Y+1−I`, und `J=0TO8` läuft über neun der elf Spalten. Die Welle wandert
    // also **von unten nach oben** durch fünf Zeilen und macht aus Kachelart 1
    // die Art 10 — der Wall um den Kristall fällt.
    //
    // **Zwei Zellen bleiben stehen:** der Wall reicht bis Spalte X−6, die Welle
    // beginnt bei X−5. Das ist eine Eigenheit des Originals, keine zu
    // korrigierende Lücke.
    inline static const String SHOCKWAVE_ROW_PREFIX = "skull_keep_shockwave_row:"_s;
    // Z. 5044 `IFPEEK(K+J)=1THENPOKEK+J,10`.
    static constexpr Int SHOCKWAVE_FROM_TILE = 1;
    static constexpr Int SHOCKWAVE_TO_TILE = 10;
    // `FORJ=0TO8`, ab Spalte X−5 (der Zeilenanfang des 11×11-Puffers).
    static constexpr Int SHOCKWAVE_COLUMN_OFFSET = -5;
    static constexpr Int SHOCKWAVE_COLUMN_COUNT = 9;
    // --- Der Sturz ins Nichts (Z. 5220-5232, Abweichung Nr. 248) ------------

    // Die Kennung des Schritts, der die Ausgabe an den Sturz uebergibt.
    inline static const String FALL_EFFECT_ID = "skull_keep_fall_into_nothing"_s;
    // Ueber Kacheln und Akteuren, unter dem Abspannbild.
    static constexpr Int FALL_FIELD_Z_INDEX = 90;
    static constexpr Int FALL_FIGURE_Z_INDEX = 95;
    // `FORI=0TO25STEP.2:...:FORJ=0TO25-I` -- die Pause der 126 Schritte aus
    // Z. 5230 schrumpft linear. Die Gerade ist in `twnq` an fuenf Punkten
    // belegt (30/33/38/45/75 Iterationen), und die GEMESSENE Gesamtdauer der
    // Stufe (380 Jiffies) trifft sie auf 0,2 % -- siehe
    // `docs/basic_wait_loop_measurements.md`.
    static constexpr double FALL_JIFFY_BASE = 0.35;
    static constexpr double FALL_JIFFY_PER_ITERATION = 0.144;
    // `SYS49607` selbst, gemessen: 86 Jiffies auf 100 Aufrufe.
    static constexpr double FALL_JIFFY_PER_CALL = 0.86;
    // Der Sieg am Kristall (`twnq` Z. 5000-5066, Nr. 515).
    //
    // `POKE` in den Kachelpuffer: `"<dx>,<dy>,<Kachel>;..."` ab der Figur.
    inline static const String TILES_PREFIX = "skull_keep_tiles:"_s;
    // Z. 5046 `POKE892,10`: die Figur vergeht im Licht und kommt nicht wieder.
    inline static const String EFFECT_HERO_VANISHES = "skull_keep_hero_vanishes"_s;
    // Z. 5062 `POKE2,20:SYS5782:SYS4361`: der Kartenausschnitt wird schwarz und
    // bleibt es bis zum Schlusswort.
    inline static const String EFFECT_MAP_OFF = "skull_keep_map_off"_s;
    // Die vier Kacheln des gluehenden Kristalls; ihre Farbe setzt der Abspann
    // (`POKE51230/51223/51251/51234`).
    static const TypedArray<Int>& CRYSTAL_TILE_IDS();
    // Das Meer und die Festung liegen ueber der Karte, aber unter der Figur und
    // dem Strahlenkranz, die auf ihnen erscheinen.
    static constexpr Int CREDITS_BACKDROP_Z_INDEX = 80;
    // Die Richtungsnamen der Bewegungszeilen (`twnq` Z. 210/220/230/234):
    //
    //     210 PRINT"NORDEN{13}":...
    //
    // Der Name steht VOR der Kollisionspruefung -- er erscheint also auch dann,
    // wenn der Schritt gleich an Z. 214 scheitert. Ergaenzt 2026-08-22, siehe
    // Abweichung Nr. 165; dieselbe Tabelle wie in CityController.
    static const Dictionary& MOVEMENT_DIRECTION_NAMES();

    String location_id;
    Ref<IngameScreen> _ingame_screen;
    // Dieselbe Rolle wie `WorldMapView.event_marker_display_seconds`: bei
    // `0.0` laeuft `_play_bannbrecher_wall_fade()` ohne jedes `await` durch,
    // und es bleibt keine Coroutine offen, die ein Skript-Reload abbricht.
    double bannbrecher_fade_step_seconds = BANNBRECHER_FADE_STEP_SECONDS;
    // Dieselbe Rolle: bei `0.0` laeuft `_play_golem_growth()` ohne jedes
    // `await` durch und steht sofort auf dem fertigen Golem.
    double golem_growth_step_seconds = GOLEM_GROWTH_STEP_SECONDS;
    // Fuer Tests: `0.0` laesst den Ueberfall ohne jedes `await` durchlaufen.
    double ambush_delay_scale = 1.0;
    // Dieselbe Rolle fuer den Auftritt des Erzdaemons (Nr. 507).
    double archdemon_delay_scale = 1.0;
    // Und fuer die Bilder des Waechterkampfs (Nr. 508).
    double combat_delay_scale = 1.0;
    // Faktor auf die gemessenen Pausen der Untergangssequenz -- `0.0` laesst
    // sie ohne jedes `await` durchlaufen. Muster wie `credits_delay_scale`.
    double doom_delay_scale = 1.0;
    // Faktor auf die gemessenen Abspannpausen -- `0.0` laesst den Abspann ohne
    // jedes `await` durchlaufen. Muster wie `bannbrecher_fade_step_seconds`,
    // damit Tests die Farbfolge pruefen koennen, ohne acht Sekunden zu warten.
    double credits_delay_scale = 1.0;
    Ref<TileMapLayer> _tile_layer;
    Ref<TileMapLayer> _actor_layer;
    Ref<CityMapData> _map_data;
    Ref<SkullKeepTileCatalog> _catalog;
    Ref<CityMapRenderer> _renderer;
    Ref<CityPlayerController> _player;
    Int _input_mode = InputMode::MOVEMENT;
    String _last_error;
    String _last_message;
    bool _is_transitioning = false;
    // Die Taste, die waehrend des Bannbrechers oder des Erzdaemons kam. Sie gilt
    // danach (Nr. 511); ein Kampfbeginn leert den Puffer (Z. 424 `POKE198,0`).
    Ref<InputEventKey> _held_key;
    // Z. 2404: der falsche Name am Kristall hat die Figur umgeworfen (Nr. 513).
    bool _player_has_fallen = false;
    Ref<RoundTimerService> _round_timer;
    // Gehaltene Richtungstaste laeuft im Tempo des Originals weiter (Nr. 536).
    Ref<HeldStepPacer> _held_step;
    // Welche der drei Eingabeschleifen der Zaehler gerade misst. Ein Wechsel
    // setzt ihn zurueck -- im Original haben Z. 105, Z. 500 und Z. 601 jeweils
    // ihr eigenes `Z=0` beim Betreten.
    Int _timer_mode = InputMode::MOVEMENT;
    Ref<GameStateData> _editor_preview_state;
    TypedArray<Ref<SkullKeepGuardian>> _guardians;
    Ref<SkullKeepCombatPlayback> _combat_playback;
    // Das gerade gezeigte Kampfbild; `null`: der gerechnete Stand gilt.
    Ref<SkullKeepCombatBeat> _combat_beat;
    // Nr. 395: Z. 402 `POKE2,11:SYS5782` fuellt das ganze 11x11-Fenster mit der
    // Gangkachel. Gekaempft wird auf freiem Feld ohne Waende; erst Z. 100
    // `SYS6052` holt nach dem Sieg die Karte zurueck.
    bool _is_combat_field_open = false;
    // Wie viele Bilder die Wachstumsfolge hat (17: Bild 0 ist die Gangkachel,
    // Bild 16 der fertige Golem). 0 heisst "Folge fehlt".
    Int _golem_growth_frame_count = 0;
    // Das gerade gezeigte Bild der Folge; `-1` heisst "fertiger Golem" und ist
    // der Zustand ausserhalb der Animation.
    Int _golem_growth_frame = -1;
    // Z. 424: erst jetzt stehen die Waechter auf dem Feld (Nr. 516).
    bool _guardians_are_placed = true;
    // Zaehler der laufenden Animation. Ein zweiter Hinterhalt waehrend der
    // ersten Animation wuerde sonst zwei Coroutinen gegeneinander zeichnen
    // lassen -- die aeltere sieht am geaenderten Zaehler, dass sie aufhoeren
    // soll.
    Int _golem_growth_run = 0;
    // Die Untergangssequenz uebernimmt die Ausgabe wie der Sturz ins Nichts:
    // der Effektschritt setzt die Marke, `_render_crystal_steps()` faehrt sie
    // und macht danach mit dem Text weiter.
    bool _doom_pending = false;
    // Die zwei Sprites der Blinksequenz (Z. 2406-2426), Index = Spritenummer.
    TypedArray<Ref<Sprite2D>> _doom_figures;
    Ref<RandomNumberGenerator> _rng;
    Ref<SkullKeepCrystalConversation> _crystal;
    Ref<LocationDialogueRenderer> _step_renderer;
    // Der Abspann, sobald das Kristall-Raetsel gewonnen ist.
    Ref<SkullKeepCredits> _credits;
    Ref<Sprite2D> _credits_sprite;
    // Z. 132 `IFU$="Z"GOTO3000`: der Ort hat kein Zaubermenue, sondern den
    // festen BANNBRECHER-Dialog -- derselbe Ablauf wie in Tempel und Turm,
    // nur mit spielerrelativer Kartenwirkung (twnq Z. 3020-3021).
    Ref<NonCombatSpellConversation> _non_combat_spell_conversation;
    TypedArray<Ref<LocationDialogueStep>> _pending_steps;
    Ref<PacedWait> _paced_wait;
    bool _hero_has_vanished = false;
    bool _map_is_off = false;
    Ref<Sprite2D> _credits_backdrop;
    Ref<Tween> _backdrop_tween;
    bool _fall_pending = false;
    TypedArray<Ref<ColorRect>> _fall_rows;
    Ref<Sprite2D> _fall_figure;
    // Die zwei Tabellenzeiger aus `$CFFF`/`$CFFE`, gesetzt von Z. 5220
    // (`POKEV-1,1:POKEV-2,13`).
    Int _fall_top = 1;
    Int _fall_bottom = 13;
    // `$CFFD` modulo 4 -- die Phase der Figur.
    Int _fall_phase = 0;
    // Nur fuer Tests: schaltet die Wartezeiten ab.
    double fall_delay_scale = 1.0;
    // Nur fuer Tests: beendet die Warteschleife aus Z. 5222 nach so vielen
    // Schritten, statt auf eine Taste zu warten. 0 = auf die Taste warten.
    Int fall_key_after_steps = 0;
    bool _fall_key_pressed = false;

    SkullKeepController();
    void _init();
    bool _play_dialogue_effect(String effect_id);
    static Dictionary fall_row_colours(Array table, Int top, Int bottom);
    static double fall_shrinking_seconds(Int index, double from_value, double step_value);
    void _change_tiles_around_the_hero(String changes);
    void _switch_the_map_off();
    void _run_shockwave_row(Int index);
    void _ready() override;
    Ref<CityMapData> get_map_data();
    Ref<CityPlayerController> get_player();
    Ref<RoundTimerService> get_round_timer();
    void _process(double delta) override;
    void _advance_round_timer(double delta);
    double _timer_duration_for_mode(Int mode);
    void _perform_wait(String origin);
    Int get_input_mode();
    String get_last_error();
    Ref<IngameScreen> get_ingame_screen();
    void set_rng(Ref<RandomNumberGenerator> rng);
    TypedArray<Ref<SkullKeepGuardian>> get_guardians();
    bool is_in_combat();
    Ref<SkullKeepCrystalConversation> get_crystal_conversation();
    void _unhandled_input(Ref<InputEvent> event) override;
    void _load_and_render();
    Vector2i _resolve_start_position();
    void _draw() override;
    void _play_step_sound();
    void _handle_movement_input(Ref<InputEvent> event);
    bool _run_turn_head();
    void _use_zauberschwinge();
    bool _weapon_refusal(TypedArray<String> lines);
    void _begin_weapon_flight();
    void _handle_flight_key_input(Ref<InputEvent> event);
    void _restart_location();
    TypedArray<String> _zauberschwinge_lines();
    void _start_exit_confirmation();
    void _handle_exit_confirmation(Ref<InputEvent> event);
    void _leave_to_overworld();
    Vector2i _direction_from_input(Ref<InputEvent> event);
    void _show_lines(Array lines);
    void _show_lines_at_cursor(Array lines, Color color = IngameScreen::DEFAULT_MESSAGE_COLOR);
    void _answer_and_end_turn(Array lines, Color color = IngameScreen::DEFAULT_MESSAGE_COLOR);
    void _bind_status_panel(Ref<GameStateData> game_state);
    void _update_status(bool movement_line_written = false);
    void _update_debug_text();
    bool _is_debug_toggle_input(Ref<InputEvent> event);
    void _toggle_debug_overlay();
    void _update_game_state_local_position();
    Ref<GameStateData> _get_game_state();
    void _consume_input();
    void _show_error(String message);
    Task<void> begin_guardian_combat();
    Task<bool> _play_ambush();
    Task<bool> _ambush_wait(double seconds);
    void _append_yellow_lines(Array lines);
    void _handle_combat_input(Ref<InputEvent> event);
    void step_in_combat(Vector2i direction);
    void _start_attack_direction();
    void _handle_attack_direction_input(Ref<InputEvent> event);
    void attack_in_direction(Vector2i direction);
    TypedArray<Color> _combat_line_colours(TypedArray<String> lines);
    Task<void> _finish_combat_turn(
        TypedArray<String> lines, TypedArray<String> sounds, String head = ""_s,
        TypedArray<Ref<SkullKeepCombatBeat>> beats = TypedArray<Ref<SkullKeepCombatBeat>>());
    Task<bool> _play_combat_beats(TypedArray<Ref<SkullKeepCombatBeat>> beats);
    void _show_combat_beat(Ref<SkullKeepCombatBeat> beat, TypedArray<Color> colours);
    void _draw_combat_marker(Ref<SkullKeepCombatBeat> beat);
    void _show_vitality(Int vitality);
    bool _is_free_combat_cell(Vector2i offset);
    void _kill_by_guardian(Int kind);
    Dictionary prepare_death_viewport();
    TypedArray<String> _grant_experience(Ref<SkullKeepGuardian> guardian);
    Ref<CharacterData> _get_character();
    Ref<CharacterData> get_character();
    void _draw_combat_field();
    void _draw_guardians();
    void _add_golem_growth_source(Ref<TileSet> tile_set);
    Task<void> _play_golem_growth();
    void begin_crystal_conversation();
    void begin_bannbrecher_conversation();
    Ref<NonCombatSpellConversation> get_bannbrecher_conversation();
    Task<void> _handle_bannbrecher_input(Ref<InputEvent> event);
    Task<bool> _hold_for_concentration(TypedArray<String> messages);
    Ref<TileData> _rock_tile_data();
    Ref<TileData> _tile_data(Int tile_id);
    Task<bool> _play_bannbrecher_wall_fade(String sound_event_id = ""_s);
    void _handle_crystal_input(Ref<InputEvent> event);
    void _redraw_item_input(String text);
    void _redraw_shout_input();
    Task<void> _render_crystal_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    Task<void> _run_doom_sequence();
    Task<bool> _doom_wait(double seconds);
    void _set_doom_background(Int color_index);
    void _set_doom_tile(Vector2i offset, Int tile_id);
    void _show_doom_figures(Int mask);
    Ref<Sprite2D> _doom_figure_node(Int index);
    TypedArray<Ref<Sprite2D>> get_doom_figures();
    void _finish_crystal_conversation();
    void _start_credits();
    Task<void> _render_credits_steps(TypedArray<Ref<LocationDialogueStep>> steps);
    void _apply_credits_screen_color(String payload);
    void _color_tiles(TypedArray<Int> tile_ids, Int color_index);
    void _handle_credits_input(Ref<InputEvent> event);
    void _show_credits_picture(String picture_id);
    void _show_credits_backdrop(Dictionary record);
    void _advance_the_backdrop();
    void _remove_credits_backdrop();
    Ref<Sprite2D> get_credits_backdrop();
    void _on_credits_window_scrolled();
    void _disconnect_credits_window_scroll();
    Vector2 _credits_picture_position(Dictionary record, bool in_window);
    Ref<Sprite2D> get_credits_sprite();
    TypedArray<Ref<ColorRect>> get_fall_rows();
    Ref<Sprite2D> get_fall_figure();
    void _build_fall_field(Dictionary record);
    void _clear_fall_field();
    void _fall_step(Array table, bool with_figure, Int colour_index);
    Task<void> _run_fall_into_nothing();
    Task<bool> _run_fall_stage(Dictionary stage, Array table);
    Task<bool> _fall_wait(double seconds);
    void _apply_doom();
    Task<void> trigger_archdemon_event();
    void _replay_held_key();
    Task<bool> _play_archdemon_picture();
    void _render_archdemon_steps(TypedArray<String> lines);
    void _kill_by_demon();
    String _letter_from_key_event(Ref<InputEventKey> key_event);
};

}  // namespace ddd
