// Uebersetzt aus scripts/map/world_search_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class WorldSearchResult;

// SUCHEN-Mechanik der Weltkarte (Original-Taste "S", DDD-Quellcode.bas
// Z. 426-439 "IFU$="S"GOTO426" -- vollstaendiges Zitat siehe Klassendoku
// unten). Vier feste Weltkoordinaten mit besonderem Fund:
//
// - (48,138) UYRP-Schatz: 1000 Gold, EINMALIG (Flag Z. 428
//   "PEEK(49353)=." muss 0 sein).
// - (48,106) "SICARIA DRACONEM": reiner Flavourtext, EINMALIG (Flag
//   Z. 429 "PEEK(49265)=."). Kein Item wird tatsaechlich vergeben (keine
//   POKE49247+x,1-Waffenbesitzsetzung im Original), nur die Fund-Meldung.
// - (17,63) "MAGISCHE AXT" (W$(16)): reiner Flavourtext, EINMALIG (Flag
//   Z. 430 "PEEK(49263)=."), ebenfalls ohne tatsaechliche Item-Vergabe.
// - (76,121) Alraune-Wurzel: WIEDERHOLBAR (Z. 431 "IFX=76ANDY=121THENH=4"
//   hat KEIN Flag-Gate, im Gegensatz zu den drei anderen) -- 1-12 Stueck
//   (FNR(12)), gedeckelt auf 99 (CharacterData.add_ingredient() repliziert
//   die Original-Deckelung "IFJ>99THENJ=99" bereits exakt).
//
// Original-Zitat (Z. 426-439):
// 426 PRINT"SUCHEN";:FORI=1TO5:PRINT".";:WAIT2568,48:WAIT2568,12:NEXT:
//     SYS5681:PRINT"DU FINDEST":SYS5681:X=PEEK(49154):Y=PEEK(49155):H=0:
//     IFX=48ANDY=138ANDPEEK(49353)=.THENH=1
// 427 IFX=48ANDY=106ANDPEEK(49265)=.THENH=2
// 428 IFX=17ANDY=63ANDPEEK(49263)=.THENH=3
// 429 IFX=76ANDY=121THENH=4
// 430 IFH=1THENPRINT"DEN SCHATZ VON":SYS5681:PRINT"UYRP. ES SIND
// 431 IFH=1THENSYS5681:PRINT"1000 GOLDSTÜCKE!":POKE49353,1:G=1E3:GOTO257
// 432 IFH=2THENPRINT"DIE MAGISCHE":SYS5681:PRINTW$(18)"GE
// 433 IFH=2THENSYS5681:PRINT"SICARIA DRACONEM":POKE49265,1
// 434 IFH=3THENPRINT"DIE BERÜHMTE":SYS5681:PRINTW$(16)".":POKE49263,1
// 435 IFH=4THENPRINT"DIE SELTENE":SYS5681:J=PEEK(49343)+FNR(12):IFJ>99THENJ=99
// 436 IFH=4THENPOKE49343,J:PRINT"ALRAUNE-WURZEL.
// 437 IFH=4THENSYS5681:PRINT"DU HAST JETZT"J;:SYS5681:PRINT"STÜCK.
// 438 IFH=.THENPRINT"NICHTS.
// 439 GOTO4
//
// GEKLAERT 2026-08-12 (byteweise aus ddd.twna.prg): das Sonderbyte zwischen
// W$(18) und "GE" ist `{9D}`, CRSR LEFT. Die Zeile lautet
//
//     432 …:SYS5681:PRINTW$(18)"{9D}GE{13}
//
// W$(18) ist "ZAUBERSCHWIN." -- der Cursor geht EIN Zeichen zurueck, also
// auf den Punkt, und "GE" ueberschreibt ihn: auf dem Bildschirm steht
// **ZAUBERSCHWINGE**. Der Trick funktioniert nur mit dem abgekuerzten
// Originalnamen; solange der Port "ZAUBERSCHWINGEN" fuehrte, war er nicht
// nachvollziehbar (siehe docs/port_vs_original_deviations.md Nr. 47).
// Dieselbe Bauart hat Z. 434: `PRINTW$(16)"."` haengt an "MAGISCHE AXT"
// nur einen Punkt an, ohne Ruecksprung.
//
// VERALTET GEWESEN (korrigiert 2026-08-20, zeilenweiser Abgleich): hier
// stand, SUCHEN koste keinen Zug, weil Z. 439 nur `GOTO4` sei "ohne
// GOSUB584/Zug-Subroutine". Das ist die Fehllesung aus Abweichung Nr. 79 --
// **Z. 4 IST der Rundenkopf**, jedes `GOTO4` zieht einen Zug samt Gift,
// Hunger, Astral, Nahrungstakt, Gegnerbewegung und Begegnungswurf.
// `WorldMapView._perform_search()` ruft `_process_turn_and_encounter()`
// seither auf; nur dieser Kommentar war stehengeblieben.
class WorldSearchService : public RefCounted {
    DDD_CLASS(WorldSearchService, RefCounted)
public:
    // **Die vier Fundorte stehen als RASTERkoordinaten** (Abweichung Nr. 191).
    // Z. 426-429 vergleichen `X=PEEK(49154)` gegen ihre Literale 48/48/17/76 --
    // und zwischen PEEK-Wert und Portraster liegt der Versatz
    // `json_x = peek_x - 3`. Gegenprobe an der Karte (2026-08-25): alle sieben
    // Stadtkacheln (ID 12) liegen im Raster auf genau `peek_x - 3`, sieben von
    // sieben. Bis zu diesem Tag standen hier die PEEK-Literale unveraendert,
    // und alle vier Funde lagen damit drei Spalten zu weit oestlich.
    //
    // Die y-Achse hat KEINEN Versatz und bleibt, wie das Original sie nennt.
    static const Dictionary& FIND_TREASURE_UYRP();
    static const Dictionary& FIND_SICARIA_DRACONEM();
    static const Dictionary& FIND_MAGISCHE_AXT();
    static const Dictionary& FIND_ALRAUNE();
    static const TypedArray<Dictionary>& FINDS();
    // FNR(12) (Analyse Z. 435): Bereich 1-12.
    static constexpr Int ALRAUNE_MIN_AMOUNT = 1;
    static constexpr Int ALRAUNE_MAX_AMOUNT = 12;

    static Ref<WorldSearchResult> search(
        Ref<CharacterData> character, Ref<GameFlagState> flag_state, Vector2i position, Ref<RandomNumberGenerator> rng);
    static TypedArray<String> _to_string_array(Array source);
};

}  // namespace ddd
