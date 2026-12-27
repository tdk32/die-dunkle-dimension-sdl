#include "game/magic/spell_cast_quote.h"

namespace ddd {

Ref<SpellCastQuote> SpellCastQuote::block(String reason, TypedArray<String> p_messages, bool p_blank_line_before) {
    applicable = false;
    blocked_reason = reason;
    block_messages = p_messages;
    blank_line_before_block = p_blank_line_before;
    messages = _with_spell_name(p_messages);
    return Ref<SpellCastQuote>(this);
}

// Stellt den Zaubernamen vor die Meldungen -- er steht im Original auf einer
// eigenen Zeile davor, auch bei einer Abweisung. Bei einem Ausgang mit
// fuehrendem `SYS5681` liegt dazwischen eine Leerzeile (Nr. 304).
//
// Ohne Zaubernamen bleibt auch die Leerzeile aus: diesen Fall gibt es im
// Original gar nicht (Z. 295 `PRINTZ$(J-1)` laeuft fuer JEDEN Buchstaben
// A-P), und ohne eine Zeile davor haette das zweite `SYS5681` nichts, was
// es leer stehen lassen koennte.
TypedArray<String> SpellCastQuote::_with_spell_name(TypedArray<String> p_messages) {
    if (spell_name_message.is_empty()) {
        return p_messages;
    }
    TypedArray<String> combined = array_of<String>({spell_name_message});
    if (blank_line_before_block && !p_messages.is_empty()) {
        combined.append(""_s);
    }
    combined.append_array(p_messages);
    return combined;
}

static const ClassBinder<SpellCastQuote> binder_SpellCastQuote(
    "SpellCastQuote", "res://scripts/magic/spell_cast_quote.gd", [](ClassInfo& c) {
        c.field("applicable", &SpellCastQuote::applicable);
        c.field("astral_cost", &SpellCastQuote::astral_cost);
        c.field("ingredients_required", &SpellCastQuote::ingredients_required);
        c.field("variable_amount", &SpellCastQuote::variable_amount);
        c.field("blocked_reason", &SpellCastQuote::blocked_reason);
        c.field("spell", &SpellCastQuote::spell);
        c.field("messages", &SpellCastQuote::messages);
    });

}  // namespace ddd
