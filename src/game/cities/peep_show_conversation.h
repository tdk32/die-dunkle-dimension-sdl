// Uebersetzt aus scripts/cities/peep_show_conversation.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;
class GoldResult;
class LocationDialogueStep;

// Der Wortwechsel an der Peep-Show-Luke in Mubrak (ddd.twnj.prg Z. 1110-1114).
// Kennt die Originaltexte und die Bezahlung; das Oeffnen der Kabine selbst
// macht der Controller ueber PeepShowService.
//
//     1110 SYS5681:PRINT"{9E}WILLST DU EINE{13}":SYS5681:PRINT"M]NZE EIN-{13}
//     1111 SYS5681:PRINT"WERFEN?";:GOSUB970:IFU$="N"ORGP=. GOTO100
//     1112 Z=1:GOSUB9004:SYS5681:PRINT"{9E}ZEHN SEKUNDEN!{13}":...
//
// Das ist kein Gespraech im Sinne der uebrigen Ortsdialoge: es gibt keine
// Sprecherkopfzeile (`GOSUB800`), keine Schluesselwortabfrage (`GOSUB900`)
// und keinen Abschied -- Z. 277 springt direkt hierher, und beide Ausgaenge
// enden mit `GOTO100`. Deshalb genau ein Gate.
//
// Die Zeilen stehen als Original-PRINT-Zeilen, nicht als Fliesstext: das
// Textfenster bricht rein zeichenbasiert um und wuerde "MÜNZE EIN-" sonst
// an einer anderen Stelle trennen als das Original.
class PeepShowConversation : public RefCounted {
    DDD_CLASS(PeepShowConversation, RefCounted)
public:
    // `COIN_CONFIRM` -- Z. 1111 `GOSUB970`, die einzige Frage.
    struct Mode {
        static constexpr Int COIN_CONFIRM = 0;
        static constexpr Int CLOSED = 1;
    };
    // Z. 1110-1111. `]` ist im PETSCII-Quelltext "Ü".
    static const TypedArray<String>& MSG_ASK_COIN();
    // Z. 1112.
    inline static const String MSG_TEN_SECONDS = "ZEHN SEKUNDEN!"_s;

    Int mode = Mode::COIN_CONFIRM;
    // True, sobald bezahlt wurde und der Controller den einen Bildaufbau
    // zeigen soll. Der Controller holt das Ergebnis mit `consume_view_grant()`
    // ab, damit ein zweiter Aufruf nicht dieselbe Anzeige noch einmal ausloest.
    bool view_granted = false;
    // Das Ergebnis der Abbuchung -- fuer Tests und die Statusleiste.
    Ref<GoldResult> last_gold_result;
    // Charakter von aussen, damit die Klasse in Tests ohne Szene nutzbar ist
    // (Muster wie OldSailorConversation).
    Ref<CharacterData> character_override;

    TypedArray<Ref<LocationDialogueStep>> start();
    bool is_active();
    TypedArray<Ref<LocationDialogueStep>> handle_yes_no(bool is_yes);
    bool consume_view_grant();
    Ref<CharacterData> _character();
    Ref<GameStateData> _game_state();
};

}  // namespace ddd
