// Uebersetzt aus scripts/magic/non_combat_spell_conversation_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SpellCastQuote;
class SpellCastResult;

class NonCombatSpellConversationState : public RefCounted {
    DDD_CLASS(NonCombatSpellConversationState, RefCounted)
public:
    struct Mode {
        static constexpr Int CLOSED = 0;
        static constexpr Int AWAITING_SPELL = 1;
        static constexpr Int AWAITING_HEAL_AMOUNT = 2;
        static constexpr Int BANNBRECHER_CONFIRMATION = 3;
    };

    Int mode = Mode::CLOSED;
    String usage_context;
    Int selected_spell_id = -1;
    String input_buffer;
    Int variable_amount = -1;
    bool action_consumed = false;
    Ref<SpellCastQuote> last_quote;
    Ref<SpellCastResult> last_result;
    TypedArray<String> last_messages;
    // Das Zeichen, das das Original mit `PRINTU$;` (Z. 295 / 4040) an die
    // STEHENDE Eingabezeile anhaengt, statt eine neue anzufangen -- der
    // gedrueckte Zauberbuchstabe bzw. eine Ziffer der `-WIEVIEL?`-Eingabe.
    //
    // Steht hier und nicht in `last_messages`, weil es keine eigene Zeile ist:
    // Aufrufer haengen es mit `IngameScreen.append_movement_result()` an und
    // zeigen `last_messages` erst danach als neue Zeilen.
    String pending_echo;
    String special_location_id;
    Dictionary bannbrecher_target;
};

}  // namespace ddd
