// Uebersetzt aus scripts/dungeon3d/dungeon_trap_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class DungeonTrapResult;

// Fallentabelle des Originals, `ddd.twnm.prg` / `ddd.twnp.prg` Z. 5200-5292.
//
// Die Tabelle steht in beiden Treibern **Zeile fuer Zeile gleich -- ausser in
// Z. 5200** (siehe TYPE_LEVEL_DIVISOR). Herleitung und Belegzeilen:
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 4,
// Klang und Blitz: docs/dungeon_trap_sound_implementation.md.
//
// FNR(x) = INT(x*RND(TI)+1) wird hier als randi_range(1,x) nachgebildet
// (Quelldoku Abschnitt 3: kein Anspruch auf reproduzierbaren Zufallsstrom,
// da das Original selbst TI-abhaengig/nicht deterministisch ist).
//
// **Ueberarbeitet 2026-08-10.** Diese Klasse trug zehn Abweichungen vom
// Original, gefunden beim Verdrahten der Fallenklaenge und danach behoben
// (Fundliste mit Belegzeilen: docs/dungeon_trap_original_divergences.md).
// Die drei, die am ehesten wiederkommen, wenn jemand hier weiterarbeitet:
//
// 1. **Ausweichen beendet den ganzen Zweig.** Z. 5212 endet auf `GOTO100`,
//    die Typtabelle ab Z. 5220 wird nie erreicht. Wer ausweicht, erfaehrt
//    nicht, welcher Falle er entgangen ist.
// 2. **Die Gasfalle vergiftet, sie betaeubt nicht** (Z. 5252 -> `GOSUB3404`),
//    und die Nadelfalle betaeubt ebenfalls nicht -- ihre zwei Giftstufen
//    kommen aus zwei Erhoehungen (Z. 5282 und derselbe Sprung nach 5252).
//    Es gibt in dieser Tabelle **keine** Betaeubung.
// 3. **Jeder Fallenzweig endet den Zug** (`GOTO100`). Nur der Fall "kein
//    Fallenereignis" (Z. 5200 `GOTO240`) laeuft in den Begegnungswurf
//    weiter. Ausgewertet in DungeonTurnProcessor._process_move_forward().
class DungeonTrapData : public RefCounted {
    DDD_CLASS(DungeonTrapData, RefCounted)
public:
    static constexpr Int TRAP_CHANCE_DENOMINATOR = 6;  // FNR(6)=1 bei M (Schatzhoehle), Zeile 230
    static constexpr Int TRAP_TYPE_COUNT = 9;          // H = FNR(9)-1, Werte 0..8
    static constexpr Int EVASION_DENOMINATOR = 22;     // GE (Geschick) > FNR(22)
    // Z. 5200 ist die EINZIGE Zeile der Tabelle, die sich zwischen den beiden
    // Dungeons unterscheidet:
    //
    //   twnm 5200 K=INT((P-6178)/144):H=FNR(9)-1:IFH>KGOTO240        Schatzhoehle
    //   twnp 5200 K=INT((P-5922)/400):H=FNR(9)-1:IFH/2.5>KGOTO240    Burg Kroloc
    //
    // In der Schatzhoehle gibt es also auf Gewoelbe 1 nur Goldfund und
    // Steinschlag, in Burg Kroloc schon die ersten drei Typen. Der Teiler kommt
    // deshalb aus `DungeonMapData.trap_type_level_divisor`; der Standardwert
    // hier ist der der Schatzhoehle.
    static constexpr double TYPE_LEVEL_DIVISOR = 1.0;
    static constexpr double TYPE_LEVEL_DIVISOR_KROLOC = 2.5;
    // Z. 5202: `G=FNR(K*4)+1` -- die Menge haengt an der Gewoelbetiefe, nicht an
    // einer festen Spanne.
    static constexpr Int TREASURE_GOLD_PER_LEVEL = 4;
    // Die Farbbytes der Tabelle: `{9E}` Z. 5202/5210, `{9B}` Z. 5212/5221/5241/
    // 5271, `{96}` Z. 5222, `{9A}` Z. 5232, `{99}` Z. 5251/5281/3404, `{9C}`
    // Z. 5261, `{81}` Z. 5290.
    static constexpr Int COLOR_PURPLE = 4;
    static constexpr Int COLOR_YELLOW = 7;
    static constexpr Int COLOR_ORANGE = 8;
    static constexpr Int COLOR_LIGHT_RED = 10;
    static constexpr Int COLOR_LIGHT_GREEN = 13;
    static constexpr Int COLOR_LIGHT_BLUE = 14;
    static constexpr Int COLOR_LIGHT_GREY = 15;
    // Z. 3404/3296: `J=PEEK(49245)+1:IFJ>9THENJ=9`.
    static constexpr Int POISON_LEVEL_MAX = 9;
    // Z. 5210, gedruckt VOR dem Ausweichwurf und vor der Typtabelle -- auch die
    // Windfalle ohne Licht zeigt diese zwei Zeilen und sonst nichts.
    static const TypedArray<String>& MSG_TRAP_INTRO_LINES();
    // Z. 5212.
    static const TypedArray<String>& MSG_EVADED_LINES();
    // Z. 3404, gemeinsame Schlusszeile von Gas- und Nadelfalle.
    inline static const String MSG_POISONED = "VERGIFTET!"_s;
    // Klang und Bildschirmblitz je Fallenzweig (Stufe A4 des Audiokapitels,
    // siehe docs/sound_effect_event_mapping_implementation.md). Belegzeilen aus
    // `ddd.twnm.prg` -- in `ddd.twnp.prg` steht die Tabelle Zeile fuer Zeile
    // gleich, ebenso die vier Klangunterroutinen 30000/30050/30052/30054:
    //
    //   5206  IFH=.THEN...:FORI=1TOG*1.5:GOSUB30052:NEXT              Klang, kein Blitz
    //   5212  IFGE>FNR(22)THENGOSUB30052:PRINT"GERADE NOCH"           Klang, kein Blitz
    //   5221  POKE53281,4:GOSUB30054:PRINT"STEINSCHLAG!"              beides
    //   5233  F=.:GOSUB30050                                          Klang, kein Blitz
    //   5241  POKE53281,3:PRINT"S[URE TROPFT":...FORI=0TO9:GOSUB30000 beides
    //   5251  POKE53281,13:GOSUB30050:PRINT"GAS STR\MT AUS;"          beides
    //   5262  FORI=0TO9:POKE53281,3:GOSUB30050:POKE53281,4:GOSUB30054 zwei Paare
    //   5271  POKE53281,14:PRINT"EIN PFEIL AUS":...:GOSUB30050        beides
    //   5281  POKE53281,5:GOSUB30054:PRINT"DURCH EINE"                beides
    //   5290  POKE53281,7:PRINT"EXPLOSION!":SYS6041:POKES+5,12:...    Blitz IM Klang
    //
    // Zwei Dinge, die man beim Hinsehen fuer parallele Listen halten koennte,
    // sind hier keine:
    //
    // 1. **Nicht jeder Zweig faerbt.** Ausweichen (5212) und Magischer Wind
    //    (5233) klingen ohne `POKE53281`. Deshalb eine Liste von Paaren, keine
    //    zwei Listen -- dasselbe Muster wie im Dungeonkampf.
    // 2. **Die Explosion faerbt aus dem Klang heraus.** Ihr `POKE53281,7` steht
    //    auf DERSELBEN Zeile wie die SID-Schreibzugriffe, also gehoert es zum
    //    Effekt `twnm_l5290` und kommt ueber `screen_flash_changed`. Alle uebrigen
    //    Zweige rufen eine gemeinsame Unterroutine (`GOSUB30050`...), in der kein
    //    `POKE53281` steht -- dort muss die Farbe vom Aufrufer kommen. Wer das
    //    gleichmacht, blitzt bei der Explosion doppelt oder gar nicht.
    static constexpr Int NO_FLASH = -1;
    static constexpr Int FLASH_ROCKFALL = 4;
    static constexpr Int FLASH_ACID = 3;
    static constexpr Int FLASH_GAS = 13;
    static constexpr Int FLASH_ASTRAL_LOW = 3;   // Z. 5262, erste Haelfte des Wechselblitzes
    static constexpr Int FLASH_ASTRAL_HIGH = 4;  // Z. 5262, zweite Haelfte
    static constexpr Int FLASH_ARROW = 14;
    static constexpr Int FLASH_NEEDLE = 5;
    // Z. 5241 `FORI=0TO9:GOSUB30000:NEXT` und Z. 5262 (zehn Paare).
    static constexpr Int ACID_SOUND_REPEATS = 10;
    static constexpr Int ASTRAL_SOUND_PAIRS = 10;
    // Die drei Zweige mit einer Klangschleife (Nr. 400).
    static const TypedArray<Int>& STRIKE_REPEATED_TYPES();

    static bool should_trigger(Ref<RandomNumberGenerator> rng, Int denominator = TRAP_CHANCE_DENOMINATOR);
    static Int treasure_sound_repeats(Int gold_found);
    static Dictionary _step(String sound_event_id, Int flash_color_index = NO_FLASH, Int variant_index = 0);
    static TypedArray<Dictionary> build_sound_steps(Int trap_type, bool evaded, Int gold_found = 0);
    static Ref<DungeonTrapResult> roll(
        Ref<CharacterData> character, Int dungeon_level_number, Ref<RandomNumberGenerator> rng, bool has_light = true,
        double type_level_divisor = TYPE_LEVEL_DIVISOR);
};

}  // namespace ddd
