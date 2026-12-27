// Uebersetzt aus scripts/kings/king_dragon_claw_reward_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;

// Koenigsbelohnung fuer die Rettung von Prinzessin Sheila (Original
// `ddd.twnc.prg` Zeile 7000-7020, siehe
// docs/dragon_claw_and_king_reward_flow.md Abschnitt 2). Laeuft
// automatisch bei JEDER Koenig-Begruessung, kein eigenes Schluesselwort
// (Original Zeile 1204: `GOSUB960:GOSUB7000`, direkt vor der bereits
// bestehenden Levelaufstiegspruefung, siehe KingConversation.start()).
//
// Bedingung (Original Zeile 7000): nur wenn die Drachenkralle vorliegt
// UND die Belohnung noch nicht kassiert wurde. Kein Bestaetigungsdialog
// (Original ruft die Gold-Teilroutine GOSUB9004 direkt auf, keine
// GOSUB970-J/N-Abfrage). Gold wird bewusst NICHT ueber GoldService.add_gold()
// vergeben -- dessen `gold_cap` (50000, data/loot/gold_tables.json)
// stammt aus einer ANDEREN Original-Subroutine (allgemeiner Kampf-Loot,
// DDD-Quellcode.bas Z. 257) und darf nicht auf diese ungedeckelte
// Original-Vergabe (Zeile 7020, GOSUB9004 ohne Deckel) angewendet werden.
class KingDragonClawRewardService : public RefCounted {
    DDD_CLASS(KingDragonClawRewardService, RefCounted)
public:
    inline static const String DRAGON_CLAW_ITEM = "dragon_claw"_s;
    inline static const String REWARD_CLAIMED_FLAG = "original_49360_king_reward_claimed"_s;
    static constexpr Int REWARD_GOLD_AMOUNT = 1000;
    // Z. 7010-7015, an den Original-PRINT-Grenzen (Abweichung Nr. 118).
    static const TypedArray<String>& MSG_REWARD_LINES();
    // Der `GOSUB960` in Z. 7014 ist ein Wartepunkt und trennt die beiden
    // Absaetze -- er steht hinter "SHEILA GERETTET.", also nach Index 4
    // (Abweichung Nr. 151):
    //
    //     7014 SYS5681:PRINT"SHEILA GERETTET.{13}":GOSUB960:PRINT"ZUM DANK DAFÜR{13}
    //
    // Bis zum 2026-08-21 zeigte der Port alle acht Zeilen am Stueck, und der
    // Kommentar an dieser Konstante sagte es selbst ("der Port zeigt sie am
    // Stueck"). Derselbe `GOSUB960` aus Z. 1204 war zwei Zeilen weiter im
    // Gespraech laengst als `Kind.WAIT` gebaut.
    static const TypedArray<Int>& MSG_REWARD_PAGE_BREAK_AFTER();
    // **Original-Tippfehler, bewusst uebernommen** (Abweichung Nr. 130):
    // Z. 7015 druckt `"1OOO GOLDSTÜCKE."` mit drei BUCHSTABEN-O statt Nullen.
    // Am PRG nachgezaehlt (`ddd.twnc.prg` Offset 18279):
    //
    //     31 4F 4F 4F 20 47 4F 4C 44 53 54 5D 43 4B 45 2E     "1OOO GOLDSTÜCKE."
    //
    // Zum Vergleich dieselbe Datei bei Offset 17174, wo echte Nullen stehen:
    // `32 30 30 30` ("2000"). Der GUTGESCHRIEBENE Betrag stimmt dagegen --
    // Z. 7020 `Z=-1E3:GOSUB9004` sind 1000 Goldstuecke. Nur die Anzeige ist
    // vertippt, und zwar in genau einer von sieben Zahlangaben der Datei.
    //
    // Hier bleibt der Tippfehler stehen -- und zwar aus einem Grund, den es
    // am 2026-08-23 zu pruefen galt: die G64 laesst Z. 7015 unveraendert
    // (der Auflagen-Diff von `twnc` nennt sie nicht). BEIDE Auflagen
    // schreiben "1OOO", also gilt er.
    //
    // Der frueher hier zitierte Vergleichsfall taugt dafuer NICHT mehr: das
    // "DU BETRITTS" der Schatzkammer (Abweichung Nr. 103) ist in der G64
    // behoben und im Port seit Nr. 173 korrigiert. Wer einen Tippfehler
    // verteidigt, prueft ihn in beiden Auflagen -- nicht ueber die Analogie
    // zu einem anderen.
    inline static const String MSG_REWARD_GOLD_TYPO = "1OOO GOLDSTÜCKE."_s;

    static TypedArray<String> _reward_messages();
    static TypedArray<String> try_claim(Ref<CharacterData> character, Ref<GameStateData> game_state);
};

}  // namespace ddd
