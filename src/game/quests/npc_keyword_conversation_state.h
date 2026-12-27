// Uebersetzt aus scripts/quests/npc_keyword_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class KeywordInteractionResult;

// Analog KingConversationState, aber generisch fuer beliebige NPCs ohne
// eigene Dienstleister-Conversation-Klasse (siehe scripts/quests/
// npc_keyword_conversation.gd). QUIZ_CONFIRM/QUIZ_DIGIT_INPUT werden nur
// erreicht, wenn die passende dialogue_rules-Regel ein "quiz"-Feld hat
// (aktuell nur Ruestungsmacher Damraskan, Keyword HELD).
//
// MERCHANT_TRADE gilt, solange der Handelszweig (Z. 2000-2057, `RUES`/
// `WAFF`) laeuft; die Tasten gehen dann an MerchantConversation, und mit
// dessen GOTO400 kehrt der Verteiler nach KEYWORD_INPUT zurueck.
class NpcKeywordConversationState : public RefCounted {
    DDD_CLASS(NpcKeywordConversationState, RefCounted)
public:
    // SPELL_LEARNING gilt, solange der Zauberlernzweig der beiden Magierorden
    // laeuft (Z. 2000-2720); die J/N-Tasten gehen dann an
    // SpellLearningConversation.
    struct Mode {
        static constexpr Int KEYWORD_INPUT = 0;
        static constexpr Int COST_CONFIRM = 1;
        static constexpr Int QUIZ_CONFIRM = 2;
        static constexpr Int QUIZ_DIGIT_INPUT = 3;
        static constexpr Int PRE_CONFIRM = 4;
        static constexpr Int QUANTITY_INPUT = 5;
        static constexpr Int MERCHANT_TRADE = 6;
        static constexpr Int SPELL_LEARNING = 7;
        static constexpr Int CLOSED = 8;
    };

    String npc_id;
    String location_id;
    Int mode = Mode::KEYWORD_INPUT;
    String pending_keyword;
    Ref<KeywordInteractionResult> last_result;
    Array quiz_questions;
    Int quiz_index = 0;
    String quiz_digit_buffer;
    // `ddd.twni.prg` Z. 1133-1137: die zweistellige Stueckzahl des Fackelkaufs.
    // Eigener Puffer, weil sie im selben Gespraech neben dem Quiz stehen kann.
    String quantity_digit_buffer;
    Int quantity_digits = 2;
    // Die blaue Ziffernschablone der laufenden Mengenabfrage (Nr. 253), z.B.
    // `"00"`. Leer = die Abfrage benutzt den gewoehnlichen Eingabecursor.
    String quantity_placeholder;
    Int quantity = 0;
    bool quantity_supplied = false;
    Array confirm_gate_queue;
    Int confirm_gate_index = 0;
    // `ddd.twnf.prg` Z. 819: `GOSUB800` druckt Sprecherkopfzeile UND oeffnendes
    // `%` genau EINMAL je Antwortblock. Was nach einem `GOSUB970` (J/N) oder
    // einem `GOSUB9000` (Preisfrage) folgt, ist Fortsetzung derselben Rede --
    // Z. 1150 `PRINT"NUN, ICH GLAUBE,{13}"` steht ohne beides da. Solange diese
    // Flagge steht, unterdrueckt _line_steps() Kopfzeile und Anfuehrungszeichen.
    bool speech_block_open = false;
    bool interaction_locked = false;
    bool completed = false;
    // Z. 1222 `X=29:Y=36`: der Reittierkauf versetzt den KAEUFER. Die
    // Konversation kennt die Stadtkarte nicht -- sie merkt sich das Ziel hier,
    // der Stadtcontroller wendet es beim Gespraechsende an und loescht den
    // Merker wieder.
    Vector2i pending_player_position = Vector2i::ZERO;
    bool has_pending_player_position = false;
};

}  // namespace ddd
