// Uebersetzt aus scripts/dungeon3d/dungeon_item_use_service.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

class CharacterData;
class DungeonLevelData;
class DungeonRuntimeState;
class QuestItemState;

// BENUTZE-Befehl der Schatzhoehle (Original Zeile 5300-5420/5500-5552,
// siehe docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3).
//
// Zwei belegte Vierbuchstaben-Woerter:
// - DRAC/KRAL: oeffnet die Tile-5-Tuer in Gewoelbe 9 (benoetigt
//   Questgegenstand dragon_claw, Zielzelle muss LOCKED sein). Setzt
//   NUR den einmaligen Passierschein (door_pass_flag) -- kein
//   dauerhafter Tuerzustand, siehe dungeon_door_service.gd.
// - FLOE/GLAS: nimmt den Kristallsplitter aus dem Schatzlager des
//   Riesenlindwurms (benoetigt Questgegenstand glass_flute, Spieler muss
//   selbst auf der Tile-5-Zelle stehen, Splitter darf noch nicht
//   genommen sein).
// Jedes andere Wort ergibt "NICHT JETZT" (Original-Fallback Zeile 5360).
class DungeonItemUseService : public RefCounted {
    DDD_CLASS(DungeonItemUseService, RefCounted)
public:
    // `twnm`/`twnp` Z. 5360 `SYS5681:PRINT"{96}NICHT JETZT{13}"` -- **ohne**
    // Punkt. Hier stand bis zum 2026-08-22 einer (Abweichung Nr. 158); die
    // zweite Umsetzung derselben Zeile in `KrolocCryptCombatService` hatte
    // ihn nie. Der Satz ohne Punkt ist keine Nachlaessigkeit des Originals:
    // zwei Zeilen weiter steht `HAST DU NICHT!` sehr wohl mit Zeichen.
    inline static const String MSG_NOT_NOW = "NICHT JETZT"_s;
    inline static const String MSG_DONT_HAVE = "HAST DU NICHT!"_s;
    // Alle Meldungen an den Original-PRINT-Grenzen (Abweichung Nr. 118) --
    // `twnm` Z. 5420 (Tuer), 5510 (Ton), 5524 (Splitter reagiert), 5550
    // (genommen). Jede von ihnen steht dort als ZWEI Zeilen.
    static const TypedArray<String>& MSG_DOOR_OPENS_LINES();
    static const TypedArray<String>& MSG_PLAYS_TONE_LINES();
    static const TypedArray<String>& MSG_SHARD_REACTS_LINES();
    static const TypedArray<String>& MSG_SHARD_TAKEN_LINES();
    // Z. 5534 -- ebenfalls zwei Zeilen.
    static const TypedArray<String>& MSG_SHARD_DESCENDS_LINES();
    // Die Fallanimation aus Z. 5540/5542 (Abweichung Nr. 241).
    //
    //   5540 FORI=3TO13:PRINTLEFT$(D$,I)SPC(11)"  ";:IFI>7THEN...
    //   5542 PRINT"...{9F}{12}&'{11}{9D}{9D}()":FORJ=0TO444:NEXTJ,I
    //
    // **Elf Schritte** (`FORI=3TO13`), je einer eine Bildschirmzeile tiefer.
    // Der Splitter selbst ist ein 2x2-Block aus den Bildschirmcodes
    // `0xA6`-`0xA9` in Cyan; die Zeile darueber stellt ab Zeile 8 (`IFI>7`)
    // den Wandhintergrund wieder her (`0x51`-`0x54`, grau).
    //
    // **Takt gemessen im laufenden `twnm`** (2026-09-01): 1865 Jiffies ueber
    // 50 Durchlaeufe = **37,30 Jiffies = 0,6217 s** je Schritt, die ganze
    // Bewegung also **6,84 s**. Kontrollzeile `FORQ=1TO20:FORI=0TO500:NEXT:NEXT`
    // = 653 Jiffies.
    //
    // `FORJ=0TO444:NEXTJ,I` ist eine BENANNTE Schleife und damit von der
    // Position ihrer Zaehlvariablen abhaengig (Nr. 238). In `twnm` steht `J`
    // an Position **2** -- ueber VARTAB gegengeprueft (`$7427`-`$74F9`, 30
    // Skalare: S, J, I, RFN, X, HP, U$, ...). Anders als `twnd` und `twnp`
    // hat `twnm` in der `.d81` **kein** `FL=PEEK(186)` davor; der Crack-Zusatz
    // aus Nr. 238.6 steckt nicht in allen Treibern, und hier ist die
    // Messplattform auflagentreu.
    static constexpr Int SHARD_DESCENT_STEPS = 11;
    static constexpr double SHARD_DESCENT_MEASURED_JIFFIES = 37.30;
    static constexpr double SHARD_DESCENT_STEP_SECONDS = SHARD_DESCENT_MEASURED_JIFFIES * OriginalTiming::JIFFY_SECONDS;
    // Die beiden Wartepaare aus Z. 5522 und Z. 5532, die die vier Saetze
    // auseinanderziehen:
    //
    //   5522 FORI=0TO444:NEXT:POKES+4,16:FORI=0TO500:NEXT
    //   5532 FORI=0TO444:NEXT:POKES+4,32:FORI=0TO500:NEXT
    //
    // Beide Zeilen sind byte-gleich bis auf das Steuerbyte dazwischen: der Ton
    // steht 445 Durchlaeufe lang an, dann nimmt der `POKE` das Gate weg, und
    // erst nach weiteren 501 Durchlaeufen kommt der naechste Satz. Deshalb
    // zwei Konstanten und nicht eine Summe -- der Klangpunkt liegt dazwischen.
    //
    // **Gemessen im laufenden `twnm`** (2026-09-01), zwei Laeufe zu je 50
    // Durchlaeufen, Streuung 0,07 %:
    //
    // | Schleife | Jiffies je Durchlauf | Sekunden |
    // |---|---:|---:|
    // | `FORI=0TO444:NEXT` (1452 / 1453) | **29,05** | **0,4842** |
    // | `FORI=0TO500:NEXT` (1634 / 1633) | **32,67** | **0,5445** |
    //
    // Beide `NEXT` sind UNBENANNT und damit von der Variablenposition
    // unabhaengig (Nr. 238) -- anders als der Falltakt eine Zeile weiter, der
    // `NEXTJ,I` schreibt. Die zweite Zeile ist zugleich die Kontrollzeile der
    // Falltaktmessung aus Nr. 241.4 (dort 653 Jiffies auf 20 Durchlaeufe =
    // 32,65) und bestaetigt sie auf **0,06 %**.
    //
    // Nicht aus dem Sheila-Takt (Nr. 240, `FORI=0TO300` = 20,73 Jiffies)
    // ableitbar: die Reihe ist nicht linear genug. Eine Gerade durch 301 und
    // 501 Iterationen gaebe fuer 445 noch 29,31 (0,9 % daneben), eine Gerade
    // durch die beiden hier gemessenen Werte fuer 301 aber 19,7 statt 20,73 --
    // **5 % daneben**. Die Regel "nie hochrechnen" haelt also auch hier.
    static constexpr double SHARD_TONE_HOLD_MEASURED_JIFFIES = 29.05;
    static constexpr double SHARD_TONE_HOLD_SECONDS = SHARD_TONE_HOLD_MEASURED_JIFFIES * OriginalTiming::JIFFY_SECONDS;
    static constexpr double SHARD_TONE_RELEASE_MEASURED_JIFFIES = 32.67;
    static constexpr double SHARD_TONE_RELEASE_SECONDS = SHARD_TONE_RELEASE_MEASURED_JIFFIES * OriginalTiming::JIFFY_SECONDS;
    inline static const String DRAGON_CLAW_ITEM = "dragon_claw"_s;
    inline static const String GLASS_FLUTE_ITEM = "glass_flute"_s;
    inline static const String CRYSTAL_SHARD_ITEM = "crystal_shard"_s;
    // Die Klaenge des BENUTZE (data/audio/sound_effect_events.json).
    //
    // Der Ton der Glasfloete und die Antwort des Splitters sind die einzigen
    // zwei EIGENEN Klangzeilen der Schatzhoehle (Z. 5520/5530) -- alle anderen
    // Stellen des Dungeons rufen eine der fuenf gemeinsamen Unterroutinen. Sie
    // unterscheiden sich nur im Steuerbyte: 17 (Dreieck) gegen 13 (dasselbe mit
    // Ringmodulation und TEST), also derselbe Ton und eine andere Farbe.
    //
    // Genommen wird der Splitter dagegen mit der gewoehnlichen Unterroutine
    // 30052 (Z. 5552), und die Tuer geht mit 30050 auf (Z. 5410).
    inline static const String SOUND_DOOR_OPENS = "treasure_cave_door_opens_with_dragon_claw"_s;
    inline static const String SOUND_TONE_PLAYED = "treasure_cave_crystal_shard_tone_played"_s;
    inline static const String SOUND_SHARD_ANSWERS = "treasure_cave_crystal_shard_answers"_s;
    inline static const String SOUND_SHARD_TAKEN = "treasure_cave_crystal_shard_taken"_s;

    static bool accepts_letter_key(Int keycode);
    static TypedArray<String> use_word(
        Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<QuestItemState> quest_item_state, String keyword,
        TypedArray<String> sound_event_ids = TypedArray<String>(), Ref<CharacterData> character = nullptr,
        Dictionary message_color_indices = Dictionary());
    static TypedArray<String> _use_dragon_claw(
        Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<QuestItemState> quest_item_state,
        TypedArray<String> sound_event_ids = TypedArray<String>(), Ref<CharacterData> character = nullptr,
        Dictionary message_color_indices = Dictionary());
    static TypedArray<String> _use_glass_flute(
        Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<QuestItemState> quest_item_state,
        TypedArray<String> sound_event_ids = TypedArray<String>(), Dictionary message_color_indices = Dictionary());
    static TypedArray<String> _not_now(Dictionary message_color_indices = Dictionary());
    static TypedArray<String> _dont_have(Dictionary message_color_indices = Dictionary());
};

}  // namespace ddd
