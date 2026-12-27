// Uebersetzt aus scripts/ui/pause_banner_sequence.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngameScreen;
class PauseBannerView;

// Der Auf- und Abbau der "P A U S E"-Anzeige (`ddd.twna.prg` Z. 457/459).
//
//     457 PRINT"{9D}  {13}":GOSUB591:FORI=1TO6:SYS5681:NEXT:
//         PRINT"{90}    P A U S E{13}":FORI=1TO5:SYS5681:NEXT
//     459 FORI=1TO7:SYS5681:NEXT:RETURN
//
// Gemeinsam fuer beide Aufrufstellen, damit die drei Zeilenzahlen nicht
// auseinanderlaufen: die Pausetaste steht sowohl in der Weltkartenschleife
// (Z. 31 -> `GOTO4`) als auch in der KAMPFschleife (Z. 85 -> `GOTO153`).
//
// Den Klang spielt der Aufrufer -- diese Klasse kennt kein Audio (dasselbe
// Muster wie die Gespraechsklassen, siehe LocationDialogueStep.EFFECT).
class PauseBannerSequence : public RefCounted {
    DDD_CLASS(PauseBannerSequence, RefCounted)
public:
    // Z. 457: sechs Leerzeilen vor dem Text, fuenf danach. Der Text landet damit
    // auf Bildschirmzeile 18 (unterste Zeile 23 minus fuenf) -- genau dort, wo
    // Z. 458 den Farbspeicher beschreibt.
    //
    // Die 3D-Dungeons der G64 nehmen SIEBEN (Z. 31000, seit 2026-08-23 im Port,
    // siehe AGENTS.md) -- deshalb ist die Zahl ein Parameter von `open()` und
    // keine feste Groesse mehr. Alles Uebrige ist gleich: derselbe Klang
    // (`GOSUB591` bzw. `GOSUB30052` sind zeilengleich), derselbe Einzug von
    // vier Spalten, fuenf Leerzeilen danach, sieben beim Fortsetzen.
    static constexpr Int LINES_BEFORE_TEXT = 6;
    // `twnm`/`twnp` Z. 31000 der G64.
    static constexpr Int DUNGEON_LINES_BEFORE_TEXT = 7;
    static constexpr Int LINES_AFTER_TEXT = 5;
    // Z. 459: sieben Leerzeilen schieben die Anzeige wieder hinaus.
    static constexpr Int LINES_ON_RESUME = 7;
    // Z. 457. Vier fuehrende Leerzeichen, dann die Buchstaben auf jeder zweiten
    // Spalte -- gedruckt in Schwarz (`{90}`), also unsichtbar, bis Z. 458 den
    // Farbspeicher der fuenf Buchstabenzellen beschreibt.
    inline static const String BANNER_TEXT = "    P A U S E"_s;
    // Die Originaltaste ist der C64-Unterstrich (`twna` Z. 31/85, `twnm`/`twnp`
    // Z. 149/1138 der G64) -- auf dem C64 die Pfeil-nach-links-Taste, auf einer
    // PC-Tastatur die Taste, die `-` und `_` traegt.
    static constexpr Int PAUSE_PHYSICAL_KEYCODE = KEY_MINUS;
    // `_` und `-` als erzeugtes Zeichen.
    static constexpr Int PAUSE_UNICODE_UNDERSCORE = 95;
    static constexpr Int PAUSE_UNICODE_MINUS = 45;

    static bool is_pause_input(Ref<InputEvent> event);
    static Ref<PauseBannerView> open(Ref<IngameScreen> screen, Int lines_before_text = LINES_BEFORE_TEXT);
    static void close(Ref<IngameScreen> screen, Ref<PauseBannerView> view);
};

}  // namespace ddd
