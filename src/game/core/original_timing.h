// Uebersetzt aus scripts/core/original_timing.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zeitkonstanten des Originals, die mehr als ein System braucht -- an EINER
// Stelle, damit sie nicht wieder auseinanderlaufen. Belege:
// docs/original_irq_rate_measurement.md.
//
// Reine Konstantenklasse, wird nie instanziert.
class OriginalTiming : public RefCounted {
    DDD_CLASS(OriginalTiming, RefCounted)
public:
    // Takt der KERNAL-IRQ-Kette (CINV, `$0314`/`$0315`), an der das Original alle
    // seine Animationen haengt.
    //
    // **Nicht** der Bildwiederholtakt: das Videosystem ist PAL mit 50,125 Hz,
    // der KERNAL-IRQ laeuft aber auch auf PAL bei 60 Hz: CIA1-Timer-A-Latch
    // `$4025` = 16421, Periode 16422 Zyklen, PAL-Takt 985248 Hz -> 60,00 Hz.
    // Deshalb geht `TI$` auf einem PAL-C64 richtig. Live in VICE gemessen:
    // 264 Jiffies auf 4.324.320 Zyklen = 16.380 +- 60 Zyklen je Jiffy, was PAL
    // (16.422) trifft und NTSC (17.046) ausschliesst.
    //
    // Das Spiel programmiert den Timer nie um -- die beiden CIA-Zugriffe in
    // ddd.asmb.asm sind Lesezugriffe als Zufallsquelle (`$1381` liest `$DC05`
    // mit `AND #$01`, `$16A1` liest `$DC04` mit `AND #$F0` als 1/16-Spawn-Gate).
    static constexpr double IRQ_HERTZ = 60.0;
    // Ein Jiffy = ein KERNAL-IRQ = ein Schritt der `TI`-Zaehlung.
    static constexpr double JIFFY_SECONDS = 1.0 / IRQ_HERTZ;
    // ddd.asmb.asm `$1020`: `LDA #$0C : STA $033C` -- der Animationszaehler wird
    // mit 12 nachgeladen, ein Animationsschritt liegt also 12 IRQs auseinander.
    // Gilt fuer alle Systeme, die diese eine Routine antreibt: Wasser-/Lava-
    // Kacheln, Textcursor, Startmenue-Cursor.
    static constexpr Int ANIMATION_IRQ_TICKS = 12;
    // 12 / 60 = 0,2 s. Stand bis 2026-08-09 projektweit auf 12/50 = 0,24 s --
    // eine Annahme, die `docs/water_animation_original_analysis.md` selbst als
    // unbelegt markiert hatte und die den Bildtakt mit dem IRQ-Takt verwechselte.
    static constexpr double ANIMATION_STEP_SECONDS = double(ANIMATION_IRQ_TICKS) / IRQ_HERTZ;
    // PAL-Systemtakt des C64. Live gegengeprueft: 2.778 Jiffies auf 45.621.576
    // Zyklen = 16.422,5 Zyklen je Jiffy, exakt der KERNAL-Latch `$4025`.
    static constexpr double PAL_CLOCK_HERTZ = 985248.4;
    // Der Intro-Takt haengt an KEINEM Interrupt -- anders als alles oberhalb.
    //
    // Der GDG-Logo-Bildschirm (`ddd.dbas.prg` Zeile 100, `SYS15391` = `$3C1F`)
    // laeuft in einer Polling-Hauptschleife `$3C2D`, die bei jedem Durchlauf die
    // Laufschrift weiterschiebt und fuenf Countdown-Zaehler (`$4FF7`-`$4FFB`)
    // herunterzaehlt; sie endet erst, wenn `$C6` (KERNAL-Tastaturpuffer) nicht
    // mehr 0 ist. Ein "Tick" dieser Zaehler ist also ein **Schleifendurchlauf**.
    //
    // Weder `$0314`/`$0315` noch `$D01A`/`$D012` werden im gesamten Intro-Pfad
    // geschrieben -- der einzige CINV-Hook gehoert dem Musikplayer und ist auf
    // diesem Bildschirm noch nicht geladen. Belege und Messung:
    // docs/original_intro_animation_tick_measurement.md.
    //
    // Live gemessen (zwei Fenster, 6.255 Durchlaeufe, 128.491.272 Zyklen,
    // Streuung 0,03 %): 20.542,2 Zyklen je Durchlauf = 1,251 Jiffies.
    static constexpr double INTRO_LOOP_CYCLES = 20542.2;
    // 20.542,2 / 985.248,4 = 0,02085 s. Stand bis 2026-08-09 implizit auf 1/50 s
    // (aus der falschen Annahme "ein Tick = ein Jiffy bei 50 Hz"), was durch zwei
    // sich teilweise aufhebende Fehler nur 4 % zu klein war.
    static constexpr double INTRO_LOOP_SECONDS = INTRO_LOOP_CYCLES / PAL_CLOCK_HERTZ;
    // Die G64-Auflage hat eine eigene Introengine, und ihre Laufschrift unter
    // dem Drachenbild haengt ebenfalls an keinem Interrupt -- aber an einer
    // ANDEREN Schleife als der Rest hier: `$116E` in `ddd.dcod` der G64
    // (`$1000`-`$1334`) ruft `$10E7` auf, dort zaehlt `$03BF` den Nachladewert
    // aus `$10E2` (= 2) herunter. Jeder ZWEITE Durchlauf schiebt die Schrift um
    // EIN Bit (`JSR $108A`), der andere verbringt seine Zeit in der
    // NOP-Warteschleife `$115A` (4x256 Runden a 11 Zyklen).
    //
    // Ein Bit sind ZWEI Bildschirmpixel: die Zeile besteht aus den sieben
    // X-expandierten Sprites 1-7 (`$D01D` = `$FE`, X = 24/72/120/168/216/264/312,
    // Abstand 48 = 24 Datenbits doppelt breit). Dazu passt das Zeichenraster:
    // `$10FE` laedt den Bitzaehler `$0FFF` mit 9, also 9 Bit = 18 Pixel je
    // Zeichen -- genau der am Screenshot gemessene Spaltenabstand (siehe
    // docs/original_edition_comparison.md Abschnitt 32.2).
    //
    // Live gemessen (2026-08-20, zehn Fenster ueber zwei Emulatorsitzungen,
    // 18.131 Bit auf 275.977.800 Zyklen): 15.221,3 Zyklen je Bit. Gemessen
    // wurde der Textzeiger `$0FBF`/`$0F7F` gegen die Zyklenstoppuhr, nicht das
    // Bild -- Beleg: docs/g64_intro_scroll_speed_measurement.md.
    //
    // Die Einzelfenster streuen um 1,0 % (128,94 bis 130,25 px/s), und zwar
    // systematisch zwischen den Sitzungen, nicht zufaellig innerhalb einer:
    // die Schleife teilt sich die CPU mit dem Musik-IRQ und dem Sprite-DMA des
    // Funkelsterns, die beide nicht gleichfoermig arbeiten. Der Wert hier ist
    // das gewichtete Gesamtmittel, kein Einzelfenster.
    static constexpr double G64_INTRO_SCROLL_CYCLES_PER_BIT = 15221.3;
    // 2 Pixel je Bit bei 15.221,3 Zyklen = 129,46 px/s, also 1,291 Bit je
    // Rasterbild und 7,19 Zeichen je Sekunde. Die Laufschrift der G64 ist damit
    // rund 2,7x so schnell wie die unserer eigenen Auflage (47,96 px/s, siehe
    // INTRO_LOOP_SECONDS) -- der bis dahin als Naeherung uebernommene Wert lag
    // also um den Faktor 2,7 daneben.
    static constexpr double G64_INTRO_SCROLL_PIXELS_PER_SECOND = 2.0 * PAL_CLOCK_HERTZ / G64_INTRO_SCROLL_CYCLES_PER_BIT;
    // Auf dem STERNENFELDBILD laeuft dieselbe Schleife etwas schneller, weil das
    // dortige Musikstueck (`ddd.dsnd`) die CPU weniger belegt: 15.020 Zyklen je Bit
    // ueber 2.618 Bit (2026-12-26, Abweichung Nr. 552).
    static constexpr double G64_STARFIELD_SCROLL_CYCLES_PER_BIT = 15020.0;
    static constexpr double G64_STARFIELD_SCROLL_PIXELS_PER_SECOND = 2.0 * PAL_CLOCK_HERTZ / G64_STARFIELD_SCROLL_CYCLES_PER_BIT;
    // Die Punktblende der G64-Introbilder (`$1207` und `$12BF`), an der
    // Zyklenstoppuhr: erst 0,132 s schwarz, dann der Aufbau; das Abbauen dauert auf
    // beiden Bildern gleich lang, weil die Musik dabei schon aus ist (Nr. 554).
    static constexpr double G64_DISSOLVE_BLACK_SECONDS = 0.132;
    static constexpr double G64_STARFIELD_DISSOLVE_IN_SECONDS = 3.267;
    static constexpr double G64_DRAGON_DISSOLVE_IN_SECONDS = 3.319;
    static constexpr double G64_DISSOLVE_OUT_SECONDS = 2.803;
    // Der Funkelstern auf dem Sternenfeldbild (Routine `$119A`, siehe
    // OriginalIntroCatalog.G64_SPARKLE_*) haengt an derselben Schleife: sein
    // Vorteiler `$0EBF` wird mit 28 Durchlaeufen geladen, das sind 14
    // Bitschritte. Zehn solche Phasen ergeben einen vollstaendigen Auftritt --
    // aufblitzen, wieder abschwellen, eine Phase Dunkelheit, neue Position.
    static constexpr Int G64_SPARKLE_PHASE_LOOPS = 28;
    static constexpr Int G64_SPARKLE_PHASES = 10;
    static constexpr double G64_SPARKLE_PHASE_SECONDS =
        G64_SPARKLE_PHASE_LOOPS / 2.0 * G64_STARFIELD_SCROLL_CYCLES_PER_BIT / PAL_CLOCK_HERTZ;
    // 10 x 0,2134 s = 2,134 s. Gegenprobe an 29 Auftritten: im Mittel 107 Bilder
    // Abstand = 2,135 s.
    static constexpr double G64_SPARKLE_CYCLE_SECONDS = G64_SPARKLE_PHASES * G64_SPARKLE_PHASE_SECONDS;
    // --- Textausgabe des Meldungsfensters (live gemessen 2026-08-27) ---
    //
    // Das Original gibt Text mit reinem BASIC-`PRINT` aus; eine eigene
    // Verzoegerungsschleife hat es NICHT. Trotzdem baut sich ein Textblock
    // sichtbar auf -- der Aufwand steckt fast vollstaendig im **Zeilenwechsel**.
    //
    // `SYS5681` (`ddd.asmb` `$1631`-`$1695`) kopiert 12 Zeilen a 16 Spalten in
    // Bildschirm **und** Farb-RAM und gibt danach **48 Steuerzeichen** einzeln
    // ueber CHROUT aus, nur um den Cursor zu setzen: `HOME`, 23x `CURSOR
    // RUNTER`, 24x `CURSOR RECHTS`.
    //
    // Messmethode: Checkpoints mit `stop: false` auf CHROUT (`$F1CA`, nicht
    // `$FFD2` -- das Spiel ruft die Routine direkt) und auf `$1631`, dazu die
    // Zyklenuhr ueber viele kurze Fenster; ausgewertet wurden die **kleinsten**
    // Werte, weil die grossen Wartezeit des Spiels enthalten.
    //
    // **Nicht** so messen: zwei Checkpoints mit `stop: true` und die Zyklenuhr
    // dazwischen. Das liefert reproduzierbar 19.656 Zyklen = genau ein PAL-Bild,
    // unabhaengig vom gemessenen Abschnitt -- VICE setzt die Emulation nur an
    // Bildgrenzen fort. Aufgefallen an der Gegenprobe: die Kopierschleife allein
    // (aus ihren Befehlszyklen ~5.750) misst denselben Wert wie die ganze
    // Routine.

    // ~500 Zyklen je ausgegebenem Zeichen im laufenden Spiel (kleinste
    // Fensterwerte: 496, 497, 519, 571). Auf einem nackten C64 im Direktmodus
    // sind es 348 -- die Differenz ist der Custom-IRQ des Spiels, rund 45 %.
    static constexpr double TEXT_OUTPUT_CYCLES_PER_CHARACTER = 500.0;
    // ~29.000 Zyklen je Zeilenwechsel. Direkt gemessen: 28.918 (Median der
    // kleinsten 20 % ueber 68 Fenster). Gegenprobe auf einem zweiten Weg:
    // 48,5 CHROUT-Aufrufe je Zeilenwechsel (reines Zaehlen, gueltig) mal 500
    // plus 5.750 Zyklen Kopierschleife = 30.000 -- 4 % Abweichung.
    static constexpr double TEXT_OUTPUT_CYCLES_PER_LINE_BREAK = 29000.0;
    // 0,000507 s. Ein Zeichen ist billig.
    static constexpr double TEXT_OUTPUT_SECONDS_PER_CHARACTER = TEXT_OUTPUT_CYCLES_PER_CHARACTER / PAL_CLOCK_HERTZ;
    // 0,02943 s. Ein Zeilenwechsel kostet **57x** so viel wie ein Zeichen --
    // wer eine zeichenweise Ausgabe nur je Zeichen verzoegert, trifft das
    // Original nicht.
    static constexpr double TEXT_OUTPUT_SECONDS_PER_LINE_BREAK = TEXT_OUTPUT_CYCLES_PER_LINE_BREAK / PAL_CLOCK_HERTZ;
    // Eine volle Fensterzeile (16 sichtbare Zeichen) braucht damit
    // 0,0294 + 16 x 0,000507 = 0,0375 s. Daraus: ein Gespraechsblock von acht
    // Zeilen 0,30 s, das ganze Fenster (12 Zeilen) 0,45 s, effektiv rund 420
    // sichtbare Zeichen je Sekunde.
    static constexpr double TEXT_OUTPUT_SECONDS_PER_FULL_LINE =
        TEXT_OUTPUT_SECONDS_PER_LINE_BREAK + 16.0 * TEXT_OUTPUT_SECONDS_PER_CHARACTER;
};

}  // namespace ddd
