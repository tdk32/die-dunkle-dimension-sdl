// Uebersetzt aus scripts/magic/spell_learning_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SpellLearningQuote;
class SpellLearningResult;

// Zustand einer laufenden SpellLearningConversation (analog
// TrainingConversationState/HealingConversationState). Siehe
// docs/magic_orders_and_spell_learning_analysis.md Abschnitt 9 fuer den
// Original-Dialogablauf.
//
// Original hat ZWEI getrennte J/N-Abfragen: erst Interesse
// ("MOECHTEST DU IHN ERLERNEN?", ddd.twnk.prg/ddd.twnl.prg Z. 2004,
// danach die Klugheitspruefung), dann -- nur wenn klug genug -- den Preis
// ("GIB MIR X GOLDSTUECKE...JA?", Z. 2020-2021). QUOTE bildet die erste
// Abfrage ab (zeigt Zauberbeschreibung + SpellLearningQuote), CONFIRM die
// zweite (zeigt Preis). Beide sind eigenstaendige wartende Zustaende --
// kein gemeinsamer CONFIRM-Modus mit Unterzustand noetig, da `mode`
// selbst schon eindeutig zwischen beiden Fragen unterscheidet.
//
// GREETING/SPELL_SELECTION/RESULT sind Durchlaufzustaende (werden
// innerhalb eines einzigen Aufrufs gesetzt und sofort weitergeschaltet,
// analog zum Original, das ohne Zwischen-Tastendruck direkt
// weiterspringt) -- ihr jeweiliger Dateninhalt (z. B. `last_result`)
// bleibt aber fuer Debug-/F3-Zwecke erhalten.
class SpellLearningConversationState : public RefCounted {
    DDD_CLASS(SpellLearningConversationState, RefCounted)
public:
    struct Mode {
        static constexpr Int GREETING = 0;
        static constexpr Int KEYWORD_INPUT = 1;
        static constexpr Int SPELL_SELECTION = 2;
        static constexpr Int QUOTE = 3;
        static constexpr Int CONFIRM = 4;
        static constexpr Int RESULT = 5;
        static constexpr Int CLOSED = 6;
    };

    String teacher_id;
    String magic_order_id;
    String npc_id;
    Int mode = Mode::GREETING;
    String keyword_buffer;
    String selected_offer_id;
    Int selected_spell_id = -1;
    Ref<SpellLearningQuote> last_quote;
    Ref<SpellLearningResult> last_result;
    bool interaction_locked = false;
    bool completed = false;
    bool cancelled = false;
};

}  // namespace ddd
