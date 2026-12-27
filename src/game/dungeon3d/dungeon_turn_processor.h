// Uebersetzt aus scripts/dungeon3d/dungeon_turn_processor.gd
#pragma once

#include "engine/engine.h"
#include "game/death/death_cause_data.h"

namespace ddd {

class CharacterData;
class DungeonLevelData;
class DungeonMapData;
class DungeonRuntimeState;
class DungeonTrapResult;
class DungeonTurnResult;
class GameFlagState;
class QuestItemState;
class TurnCounterState;
class WorldTurnProcessor;
class WorldTurnResult;

// Turn-Reihenfolge exakt wie in
// docs/original_3d_dungeon_movement_and_turn_order.md dokumentiert:
// Bewegung -> Redraw (Sache von dungeon_3d_view.gd, nicht dieser Klasse)
// -> Fallencheck -> Begegnungscheck. Reine Logik: kein Node, kein
// Szenenwechsel, kein direkter Kampfstart (liefert nur eine
// WorldEncounterData-Diagnose zurueck -- dungeon_3d_controller.gd
// entscheidet ueber den tatsaechlichen Szenenwechsel, siehe
// Architekturregel "dungeon_3d_controller.gd: KEINE Questlogik/
// Savegamezugriffe/Kampfstarts direkt").
//
// Original-Regel (Quelldoku Abschnitt 2): Fallen loesen ausschliesslich
// bei erfolgreicher Vorwaertsbewegung aus; Begegnungen bei Vorwaertsbewegung
// UND Drehung (nicht bei Warten/Leerlauf).
class DungeonTurnProcessor : public RefCounted {
    DDD_CLASS(DungeonTurnProcessor, RefCounted)
public:
    struct Action {
        static constexpr Int MOVE_FORWARD = 0;
        static constexpr Int TURN_LEFT = 1;
        static constexpr Int TURN_RIGHT = 2;
        static constexpr Int TURN_ABOUT = 3;
        static constexpr Int WAIT = 4;
        static constexpr Int CLIMB = 5;
        static constexpr Int SEARCH = 6;
    };
    inline static const String MSG_UNKNOWN_COMMAND = "WIE BITTE..?"_s;
    inline static const String MSG_WAIT = "WARTEN..."_s;
    // Die vier Aktionswoerter der Bewegungstasten (Abweichung Nr. 174). Jede
    // Bewegungstaste meldet sich im Textfenster, BEVOR irgendetwas geprueft
    // wird:
    //
    //   122 IFU$="/"THENPRINT"UMDREHEN{13}":…
    //   124 IFU$=";"ANDPEEK(P)<>5THENPRINT"RECHTS DREHEN{13}":…
    //   126 IFU$=":"ANDPEEK(P)<>5THENT=.:PRINT"LINKS DREHEN{13}":…
    //   210 PRINT"VORWÄRTS{13}":J=P+A(A)
    //
    // Bei "VORWÄRTS" ist die Reihenfolge dieselbe wie bei den Ortstreibern
    // (Abweichung Nr. 165): das Wort steht VOR der Kollisionspruefung, "RUMMS!"
    // (Z. 212) und "DIE TÜR LÄSST / SICH NICHT / ÖFFNEN." (Z. 214/216) kommen
    // also DARUNTER, nicht statt dessen.
    inline static const String MSG_FORWARD = "VORWÄRTS"_s;
    inline static const String MSG_TURN_LEFT = "LINKS DREHEN"_s;
    inline static const String MSG_TURN_RIGHT = "RECHTS DREHEN"_s;
    inline static const String MSG_TURN_ABOUT = "UMDREHEN"_s;
    // Original Zeile 5610-5611/5626 (siehe
    // docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3,
    // Punkte 4-6): Betreten der einzigen Tile-5-Zelle der Schatzhoehle
    // (Gewoelbe 9) zeigt IMMER den Raumtext, ausser der Splitter wurde
    // bereits genommen (dann entfaellt der GESAMTE weitere Text nach dem
    // Eintrittssatz nicht -- Original zeigt in diesem Fall gar keinen
    // Raumtext mehr, siehe Zeile 5612 `IFPEEK(49351)GOTO100` VOR dem
    // Eintrittssatz).
    //
    // Nr. 103: alle vier Texte stehen an den ORIGINAL-PRINT-Grenzen
    // vorgebrochen (je ein `\n` pro `SYS5681`). Der Umbruch des
    // Meldungsfensters ist zeichenbasiert, nicht wortbasiert (siehe
    // IngameScreen._wrap_to_width()) -- als eine lange Zeichenkette wurde aus
    // Z. 5610 auf dem Bildschirm "DU BETRITTST EIN / EN GRÖSSEREN RAU /
    // M - DAS SCHATZLA / GER DES RIESENLI / NDWURMS.". Die Nachbarkonstante
    // MSG_LEAVE_ROOM_LINES war bereits vorgebrochen, diese vier nicht.
    //
    // `DU BETRITTST`: `ddd.twnm.prg` Z. 5610 trägt in der Referenzauflage
    // byteweise `DU BETRITTS` -- ein Tippfehler, den die G64 behebt
    // (Abweichung Nr. 173). Der Beweis steht im Schwestertreiber: `twnp`
    // Z. 5610 schreibt dieselbe Zeile schon in der Referenzauflage richtig.
    // Frueherer Stand dieses Kommentars: `DU BETRITTS` sei kein Tippfehler
    // dieser Datei, sondern der des Originals -- richtig beobachtet, aber
    // nur eine Auflage gelesen. Ohne
    // das zweite T. `ddd.twnp.prg` Z. 5610 hat es (siehe
    // KrolocCryptCombatService.MSG_ENTER_1); die beiden Treiber unterscheiden
    // sich hier also nicht nur im Ortsnamen.
    // Ein zweites `SYS5681` ohne `PRINT` dazwischen -- eine Leerzeile (Nr. 325).
    inline static const String BLANK_LINE = ""_s;
    inline static const String MSG_TREASURE_ROOM_ENTER = "DU BETRITTST\nEINEN GRÖSSEREN\nRAUM - DAS\nSCHATZLAGER DES\nRIESENLINDWURMS."_s;
    inline static const String MSG_TREASURE_ROOM_GOLD = "DU FINDEST 500\nGOLDSTÜCKE!"_s;
    inline static const String MSG_TREASURE_ROOM_SHARD_HINT_1 = "DANN BEMERKST DU\nAN DER DECKE\nETWAS GLITZERN-\nDES."_s;
    // Z. 5621 druckt "ES IST DER " MIT abschliessendem Leerzeichen; es bleibt
    // stehen, weil das PRG entscheidet und nicht die Lesbarkeit der Konstante.
    // Die Trennstriche in "KRISTALLSPLIT-" usw. sind ebenfalls Original -- das
    // Spiel trennt selbst, weil das Fenster 16 Zeichen breit ist.
    inline static const String MSG_TREASURE_ROOM_SHARD_HINT_2 =
        "ES IST DER \nKRISTALLSPLIT-\nTER. DU ERKENNST\nIHN GLEICH WIE-\nDER. ABER ER\nHÄNGT ZU HOCH\nFÜR DICH UND\nNACH IHM ZU WER-\nFEN? ER IST\nZERBRECHLICH!"_s;
    // twnm Z. 5700, an den Original-PRINT-Grenzen vorgebrochen: der Satz steht
    // dort auf ZWEI Zeilen (`PRINT"DU VERLÄSST"` / `SYS5681:PRINT"DEN RAUM."`),
    // und der Umbruch des Labels ist rein zeichenbasiert -- er traf die
    // Originalgrenze bisher nur zufaellig.
    // Ohne Farbbyte, also weiss (anders als der Ortsabschied in Z. 6000).
    //
    // **Nachgeprueft 2026-09-01 (Nr. 243) -- und die Begruendung ist eine
    // andere, als sie hier stand.** "Ohne Farbbyte" heisst nicht "weiss": eine
    // PETSCII-Farbe gilt bis zur naechsten, die Zeile erbt also die zuletzt
    // gesetzte. Ein Sweep nach der Programmzeilenreihenfolge haette hier
    // **Cyan** gemeldet, weil Z. 5626 (`{9F}ZERBRECHLICH!`) davorsteht.
    //
    // Weiss ist sie aus dem SPRUNGWEG: Z. 5700 ist ein Sprungziel, und der
    // einzige Weg dorthin ist Z. 121 (`IFU$="/"ANDPEEK(P)=5GOTO5700`) aus der
    // Hauptschleife -- deren Z. 106 (`PRINT"{05}@{C7}{9D}";`) setzt vor jedem
    // Tastendruck Weiss.
    //
    // **Die Regel:** eine geerbte Farbe ist nur im durchlaufenden Fluss
    // sicher. An einem Sprungziel gilt, was der Weg dorthin zuletzt gesetzt
    // hat -- und im Dungeon ist das fast immer das `{05}` aus Z. 106.
    static const TypedArray<String>& MSG_LEAVE_ROOM_LINES();
    inline static const String TREASURE_ROOM_GOLD_FLAG = "original_49357_treasure_room_gold_found"_s;
    static constexpr Int TREASURE_ROOM_GOLD_AMOUNT = 500;
    // Z. 5615: der Goldfund des Schatzlagers rattert fuenfzigmal
    // (`FORI=1TO50:GOSUB30052:NEXT`).
    inline static const String SOUND_TREASURE_ROOM_GOLD = "treasure_cave_hoard_gold"_s;
    static constexpr Int TREASURE_ROOM_GOLD_SOUND_REPEATS = 50;
    inline static const String CRYSTAL_SHARD_ITEM = "crystal_shard"_s;
    // `twnm`/`twnp` Z. 5225 `K=4:GOTO13000` -- fuer JEDE toedliche Falle: alle
    // schadenden Zweige (Steinschlag 5221, Saeure 5241, Pfeil 5271, Explosion
    // 5290) laufen ueber Z. 5222 in dieselben drei Zeilen.
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 139): hier stand "entspricht 1:1
    // DeathCauseData.Cause.BURNED (Enum-Reihenfolge NONE/POISON/STARVATION/
    // MONSTER/BURNED = 0..4)". Die ZAHL stimmte, die BEDEUTUNG nicht --
    // `K=4` heisst in `twna` Z. 533 "VERBRANNT" und in `twnm`/`twnp` Z. 13028
    // "IN EINE FALLE / GELAUFEN". Eine Zuordnung ueber die Enum-Reihenfolge
    // statt ueber den Text ist genau die Bruecke, ueber die so etwas
    // unbemerkt bleibt.
    static constexpr Int TRAP_DEATH_CAUSE = DeathCauseData::Cause::TRAP;
    // Der Rundenkopf der Dungeon-Hauptschleife (`ddd.twnm.prg`/`ddd.twnp.prg`
    // Z. 100-104, wortgleich auch in `source/dung3dbasic`):
    //
    //   100 SYS5440:…:IFPEEK(49245)THENIFFNR(3)=1ANDU$="@"THENGOSUB3250
    //   102 GOSUB3300:IFPEEK(49244)=.THENGOSUB3280
    //   104 IF(PEEK(49208)AND31)=.THENIFPEEK(49244)THENPOKE49244,PEEK(49244)-1:GOSUB10000
    //   3252 PRINT"{99}DAS GIFT WIRKT!":HP=HP-FNR(PEEK(49245)):K=1
    //   3282 PRINT"{9F}DU HUNGERST!":K=2:GOTO3260      (twnp zusaetzlich: HP=HP-1)
    //
    // Wiederverwendet bewusst den bereits bestehenden, originalverifizierten
    // WorldTurnProcessor statt eine zweite Implementierung zu bauen -- die
    // Formeln sind dieselben, drei Zahlen/Bedingungen nicht (siehe die drei
    // Felder in WorldTurnProcessor und die Konstanten unten).
    //
    // `_world_turn_processor` ist eine eigene, dungeoneigene Instanz, weil die
    // drei abweichenden Zahlen/Bedingungen (siehe unten) an ihr haengen.
    //
    // **KORREKTUR 2026-08-16 (Nr. 69):** Hier stand "kein geteilter Zaehler mit
    // der Weltkarte". Das beschrieb die Portstruktur, war aber als Regel falsch:
    // `twnm`/`twnp` Z. 104 lesen dieselbe Adresse 49208 wie `twna` Z. 7. Der
    // ZUGZAEHLER wird deshalb jetzt ueber use_shared_counter() geteilt (der
    // Rest der Instanz bleibt getrennt).
    static constexpr Int NEUTRAL_TERRAIN_ID = -1;
    // Z. 100 wuerfelt das Gift nur, wenn die zuletzt gedrueckte Taste `U$="@"`
    // war -- also nach einem Vorwaertsbefehl, einschliesslich des gegen eine Wand
    // gelaufenen (Z. 212 kehrt ebenfalls nach Z. 100 zurueck, `U$` bleibt "@").
    // Drehen, Warten, Klettern, Suchen, BENUTZE und jede Menuetaste wuerfeln
    // kein Gift.
    //
    // KORREKTUR 2026-08-11: hier stand zuvor die "dokumentierte Vereinfachung",
    // der Tick laufe aus Konsistenzgruenden bei JEDER Aktion. Das ist eine echte
    // Regelabweichung gewesen, keine Vereinfachung -- vergiftete Spieler haben
    // im Dungeon dreimal so oft Schaden genommen wie im Original.
    static const TypedArray<Int>& POISON_TICK_ACTIONS();
    // Z. 3282 unterscheidet sich zwischen den beiden Dungeontreibern: `twnp`
    // (Burg Kroloc) zieht einen Trefferpunkt ab, `twnm` (Schatzhoehle des
    // Riesenlindwurms) NICHT -- dort steht nur die Meldung, und Z. 3260 findet
    // nie ein HP<1 vor. Kein Symmetrie-Schluss, sondern zwei verschieden
    // getippte Zeilen; deshalb hier als Tabelle statt als Konstante.
    static const Dictionary& HUNGER_DAMAGE_BY_DUNGEON();
    static constexpr Int HUNGER_DAMAGE_DEFAULT = 1;
    // Z. 3300 `IFFNR(2)>1ORAS=>AMTHENRETURN` -- im Dungeon regeneriert die
    // Astralenergie mit 50 % je Zug statt mit den 33 % der Weltkarte (Z. 268).
    static constexpr Int ASTRAL_REGENERATION_DENOMINATOR = 2;
    // Z. 102 `GOSUB3300:IFPEEK(49244)=.THENGOSUB3280` -- der Sprung auf den
    // Hungerblock ist an KEINEN Wurf gebunden. Die Weltkarte geht dagegen ueber
    // Z. 262 (`IFFNR(3)>1THENRETURN`). Im Dungeon hungert der Charakter also in
    // jedem Zug, auf der Weltkarte in jedem dritten (Nr. 105). Nenner 1 heisst
    // "immer".
    static constexpr Int HUNGER_CHANCE_DENOMINATOR = 1;
    // Gift und Hunger klingen im Dungeon ANDERS als auf der Weltkarte: dort
    // rufen Z. 259/263 `GOSUB592`, hier rufen Z. 3250/3280 `GOSUB30054`. Der
    // geteilte WorldTurnProcessor meldet deshalb seine Weltkarten-Ereignisse,
    // und diese Umsetzung tauscht sie gegen die des Dungeons -- die Regel ist
    // dieselbe, der Klang nicht.
    static const Dictionary& TICK_SOUNDS();

    Ref<DungeonTurnResult> last_result;
    Ref<WorldTurnProcessor> _world_turn_processor;

    DungeonTurnProcessor();
    void use_shared_counter(Ref<TurnCounterState> counter);
    Int current_turn_number();
    Int turn_count();
    void _append_tick_sounds(Ref<WorldTurnResult> world_tick, Ref<DungeonTurnResult> result);
    void _apply_turn_head(
        Ref<DungeonMapData> map_data, Ref<CharacterData> character, Ref<DungeonTurnResult> result, Int poison_action = -1);
    Int _hunger_damage_points(Ref<DungeonMapData> map_data);
    Ref<DungeonTurnResult> process_idle_turn(Ref<DungeonMapData> map_data, Ref<CharacterData> character, Int poison_action = -1);
    Ref<DungeonTurnResult> process_action(
        Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Int action,
        Ref<RandomNumberGenerator> rng, Ref<QuestItemState> quest_item_state = nullptr, Ref<GameFlagState> flag_state = nullptr);
    Ref<DungeonTurnResult> process_use_item(
        Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<QuestItemState> quest_item_state,
        String keyword, Ref<RandomNumberGenerator> rng);
    static bool _claw_gate_blocks(Ref<DungeonMapData> map_data, Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state);
    static bool _stands_on_locked_cell(Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state);
    void _process_move_forward(
        Ref<DungeonMapData> map_data, Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character,
        Ref<DungeonTurnResult> result, Ref<RandomNumberGenerator> rng, Ref<QuestItemState> quest_item_state = nullptr,
        Ref<GameFlagState> flag_state = nullptr);
    void _enter_special_room(
        Ref<DungeonMapData> map_data, Ref<CharacterData> character, Ref<DungeonTurnResult> result, Ref<QuestItemState> quest_item_state,
        Ref<GameFlagState> flag_state);
    Ref<DungeonTurnResult> process_special_room_resume(
        Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<QuestItemState> quest_item_state,
        Ref<GameFlagState> flag_state);
    void _process_kroloc_crypt_entry(Ref<DungeonTurnResult> result, Ref<GameFlagState> flag_state);
    Ref<DungeonTurnResult> process_crypt_attack(
        Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<RandomNumberGenerator> rng);
    Ref<DungeonTurnResult> process_crypt_spell(
        Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<RandomNumberGenerator> rng);
    Ref<DungeonTurnResult> process_crypt_use_item(
        Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state,
        String keyword, Ref<RandomNumberGenerator> rng);
    Ref<DungeonTurnResult> process_crypt_counterattack_only(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    Ref<DungeonTurnResult> process_crypt_wait(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    Ref<DungeonTurnResult> process_crypt_unknown_command(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    Ref<DungeonTurnResult> process_crypt_flee(Ref<DungeonRuntimeState> state);
    void _apply_count_counterattack(Ref<DungeonTurnResult> result, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    void _process_treasure_room_entry(
        Ref<CharacterData> character, Ref<DungeonTurnResult> result, Ref<QuestItemState> quest_item_state, Ref<GameFlagState> flag_state);
    static void _stage_trap_strikes(Ref<DungeonTrapResult> trap, Ref<DungeonTurnResult> result);
    void _apply_trap_effects(
        Ref<DungeonTrapResult> trap, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<DungeonTurnResult> result);
    void _process_encounter_only(
        Ref<DungeonRuntimeState> state, Ref<CharacterData> character, Ref<DungeonTurnResult> result, Ref<RandomNumberGenerator> rng,
        Ref<DungeonMapData> map_data = nullptr);
    void _process_climb(Ref<DungeonMapData> map_data, Ref<DungeonRuntimeState> state, Ref<DungeonTurnResult> result);
    void _process_search(
        Ref<DungeonMapData> map_data, Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character,
        Ref<DungeonTurnResult> result);
};

}  // namespace ddd
