// Uebersetzt aus scripts/gambling/gambling_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GamblingCard;

// Zustand einer Sitzung am Spieltisch des Croupiers CALHAN
// (ddd.twnj.prg Z. 4010-5090).
//
// Enthaelt neben dem Spielstand auch die beiden **festen Zeilen** des
// Spielbereichs. Das Original schreibt sie nicht als scrollende Meldungen,
// sondern mit `PRINT LEFT$(D$,n)SPC(m)` an feste Bildschirmpositionen und
// ueberschreibt sie dabei stellenweise -- aus "ICH MISCHE..." (Z. 4130)
// wird durch das spaetere "GEBE...  " an Spalte 28 (Z. 4150) ein
// "ICH GEBE...  ". Damit das stimmt, werden hier 16 Zeichen breite Puffer
// gefuehrt und zeichenweise ueberschrieben, nicht Texte aneinandergehaengt.
class GamblingConversationState : public RefCounted {
    DDD_CLASS(GamblingConversationState, RefCounted)
public:
    // `RULES_KNOWN`      -- Z. 4011 "KENNST DU DIE REGELN?"
    // `RULES_UNDERSTOOD` -- Z. 4033 "HAST DU ALLES VERSTANDEN?"
    // `PLAY_OFFER`       -- Z. 4100 "WILLST DU EIN SPIELCHEN WAGEN?"
    // `BET_INPUT`        -- Z. 4122/4126, zwei Ziffern ohne Korrektur
    // `HIT_OFFER`        -- Z. 4200 "NOCH EINE?"
    // `AGAIN_OFFER`      -- Z. 4420 "NOCH EINMAL?"
    // `CLOSED`           -- Z. 888, der Abschied ist gelaufen
    struct Mode {
        static constexpr Int RULES_KNOWN = 0;
        static constexpr Int RULES_UNDERSTOOD = 1;
        static constexpr Int PLAY_OFFER = 2;
        static constexpr Int BET_INPUT = 3;
        static constexpr Int HIT_OFFER = 4;
        static constexpr Int AGAIN_OFFER = 5;
        static constexpr Int CLOSED = 6;
    };
    // Breite des Meldungsfensters -- dieselbe wie IngameScreen.MESSAGE_LOG_LINE_WIDTH.
    // Hier noch einmal, damit die Klasse ohne Szene testbar bleibt.
    static constexpr Int LINE_WIDTH = 16;
    // Zeilen des Meldungsfensters (0 = oberste), an denen die festen Zeilen
    // stehen: Bildschirmzeile 22 und 23 bei zwoelf Zeilen ab Bildschirmzeile 12.
    static constexpr Int PLAYER_LINE_INDEX = 10;
    static constexpr Int STATUS_LINE_INDEX = 11;
    // Spalte, in der beide Punktestaende stehen (Z. 5070 `SPC(28)`, das
    // Meldungsfenster beginnt bei Bildschirmspalte 24).
    static constexpr Int SCORE_COLUMN = 4;

    Int mode = Mode::RULES_KNOWN;
    // Z. 4124/4128: waehrend der Eingabe die bereits getippten Ziffern.
    String bet_digits;
    // Z. 4128 `E`, nach der zweiten Ziffer.
    Int bet = 0;
    TypedArray<Ref<GamblingCard>> player_cards;
    TypedArray<Ref<GamblingCard>> dealer_cards;
    // Z. 4300 `N=P`: der Punktestand, den der Croupier ueberbieten muss.
    Int player_target = 0;
    Int outcome = 0;
    // Z. 4520: was zuletzt ausgezahlt wurde (der VERDOPPELTE Einsatz), fuer
    // die Meldung in Z. 4510 und fuer Tests.
    Int last_payout = 0;
    // Die beiden festen Zeilen samt Farbrolle (LocationDialogueStep.Role).
    String player_line;
    Int player_line_role = 0;
    String status_line;
    Int status_line_role = 0;
    // Anweisungen an den Spieltisch, in der Reihenfolge, in der sie ausgefuehrt
    // werden sollen. Der Controller holt je `EFFECT_TABLE`-Schritt genau eine ab
    // (`take_table_command()`).
    //
    // Sie MUESSEN als Warteschlange laufen und duerfen nicht beim Zeichnen aus
    // dem Zustand gelesen werden: zwischen zwei Anweisungen kann eine gemessene
    // Pause liegen (Z. 5020/5080), und der Zustand steht dann laengst auf dem
    // Endwert. Genau daran waere ein "der Tisch liest sich selbst"-Entwurf
    // gescheitert -- "PFUI, TEUFEL!" haette schon vor seiner Wartezeit
    // dagestanden.
    //
    // Bekannte Formen:
    //   {"kind": "reset"}
    //   {"kind": "line", "index": int, "text": String, "role": int}
    //   {"kind": "card", "side": int, "index": int, "face_up": bool}
    TypedArray<Dictionary> table_commands;

    GamblingConversationState();
    Dictionary take_table_command();
    void reset_round();
    Int player_score();
    Int dealer_score();
    static String write_at(String line, Int column, String text);
    static String basic_number(Int value);
};

}  // namespace ddd
