#include "game/magic/spell_learning_conversation.h"

#include "game/dialogue/location_dialogue_step.h"
#include "game/magic/spell_learning_quote.h"
#include "game/magic/spell_learning_request.h"
#include "game/magic/spell_learning_result.h"
#include "game/magic/spell_learning_service.h"
#include "game/magic/spell_learning_text_catalog.h"
#include "game/magic_orders/spell_offer_catalog.h"
#include "game/magic_orders/spell_offer_data.h"
#include "game/magic_orders/spell_teacher_data.h"

namespace ddd {

void SpellLearningConversation::_init(Ref<SpellTeacherData> teacher, Ref<CharacterData> character) {
    _teacher = teacher;
    _character = character;
}

// Z. 405-412: das Themenwort dieses Lehrers ("LICH", "DONN", ...).
String SpellLearningConversation::selection_keyword() {
    return _teacher != nullptr ? _teacher->keyword : ""_s;
}

// Z. 405-412 -> Z. 2000ff: Beschreibung, Seitenumbruch, Interessefrage.
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::begin_learning() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_teacher == nullptr || _character == nullptr || _teacher->is_spell_master()) {
        state = State::FINISHED;
        return steps;
    }
    Ref<SpellOfferData> offer = _offer();
    if (offer == nullptr) {
        state = State::FINISHED;
        return steps;
    }
    is_active = true;
    _pending_offer = offer;
    last_quote = SpellLearningService::quote_offer(_teacher->id, offer->offer_id, _character);
    state = State::AWAITING_INTEREST;
    Dictionary entry = SpellLearningTextCatalog::spell(offer->spell_id);
    steps.append_array([&] {
        const TypedArray<String> part1 = SpellLearningTextCatalog::lines_of(entry.get("topic"_s, Dictionary()).to<Dictionary>());
        const TypedArray<Int> part2 = SpellLearningTextCatalog::page_breaks_of(entry.get("topic"_s, Dictionary()).to<Dictionary>());
        return _speech_steps(part1, part2, false);
    }());
    // Z. 2004 beginnt mit `GOSUB960`: der Wartepunkt steht VOR der Frage.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
    steps.append_array(_ask_steps(SpellLearningTextCatalog::BLOCK_INTEREST_QUESTION));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    switch (state) {
        case State::AWAITING_INTEREST: {
            return _handle_interest_answer(answer);
        }
        case State::AWAITING_PRICE: {
            return _handle_price_answer(answer);
        }
    }
    return steps;
}

// Z. 2005/2010/2020.
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_handle_interest_answer(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(answer);
    if (!answer) {
        return _block_and_finish(steps, SpellLearningTextCatalog::BLOCK_DECLINE);
    }
    if (last_quote == nullptr || !last_quote->intelligence_met) {
        return _block_and_finish(steps, SpellLearningTextCatalog::BLOCK_INTELLIGENCE_DENIED);
    }
    state = State::AWAITING_PRICE;
    steps.append_array(_ask_steps(SpellLearningTextCatalog::BLOCK_PRICE_QUESTION));
    return steps;
}

// Z. 2022/2023/2030 und der Rezeptblock.
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_handle_price_answer(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(answer);
    // Z. 2022 `IFU$="N"GOTO2005`: derselbe Absagetext wie beim Desinteresse.
    if (!answer) {
        return _block_and_finish(steps, SpellLearningTextCatalog::BLOCK_DECLINE);
    }
    Ref<SpellOfferData> offer = _pending_offer;
    Ref<SpellLearningRequest> request = SpellLearningRequest::from_character(_character, _teacher, offer, true);
    last_result = SpellLearningService::learn_spell(request, _character);
    _finish();
    if (!last_result->success) {
        steps.append_array(_order_block_steps(SpellLearningTextCatalog::BLOCK_INSUFFICIENT_GOLD));
        steps.append_array(_closing_steps());
        return steps;
    }
    Dictionary entry = SpellLearningTextCatalog::spell(offer->spell_id);
    Dictionary thanks = SpellLearningTextCatalog::order_block(_teacher->magic_order_id, SpellLearningTextCatalog::BLOCK_THANKS);
    // Z. 2030 `GOSUB9004:SYS5681:PRINT"DANKE...` -- die zweite Leerzeile.
    steps.append(LocationDialogueStep::blank());
    // Z. 2030: die Dankeszeile endet auf `GOSUB960`, danach das Rezept.
    steps.append_array([&] {
        const TypedArray<String> part1 = SpellLearningTextCatalog::lines_of(thanks);
        const TypedArray<Int> part2 = SpellLearningTextCatalog::page_breaks_of(thanks);
        return _lines_steps(part1, part2);
    }());
    steps.append_array([&] {
        const TypedArray<String> part1 = SpellLearningTextCatalog::lines_of(entry.get("recipe"_s, Dictionary()).to<Dictionary>());
        const TypedArray<Int> part2 = SpellLearningTextCatalog::page_breaks_of(entry.get("recipe"_s, Dictionary()).to<Dictionary>());
        return _lines_steps(part1, part2);
    }());
    // Z. 2050 beginnt mit `GOSUB960`.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
    Dictionary astral = entry.get("astral_note"_s, Dictionary()).to<Dictionary>();
    steps.append_array([&] {
        const TypedArray<String> part1 = SpellLearningTextCatalog::lines_of(astral, -1, to_int(entry.get("astral_cost"_s, 0)));
        const TypedArray<Int> part2 = SpellLearningTextCatalog::page_breaks_of(astral);
        return _lines_steps(part1, part2, true);
    }());
    steps.append_array(_closing_steps());
    return steps;
}

// Z. 971 druckt die Taste, Z. 999 setzt danach eine Leerzeile (Nr. 368).
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_answer_steps(bool answer) {
    return array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s), LocationDialogueStep::blank()});
}

Ref<SpellOfferData> SpellLearningConversation::_offer() {
    return SpellOfferCatalog::get_offer_for_selection_keyword(_teacher->id, _teacher->keyword);
}

// GOTO400: jeder Ausgang des Lernzweigs gibt den Verteiler wieder frei.
void SpellLearningConversation::_finish() {
    is_active = false;
    state = State::FINISHED;
    _pending_offer = nullptr;
}

TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_block_and_finish(
    TypedArray<Ref<LocationDialogueStep>> steps, String block) {
    _finish();
    steps.append_array(_order_block_steps(block));
    steps.append_array(_closing_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_order_block_steps(String block) {
    Dictionary entry = SpellLearningTextCatalog::order_block(_teacher->magic_order_id, block);
    return [&] {
        const TypedArray<String> part1 = SpellLearningTextCatalog::lines_of(entry);
        const TypedArray<Int> part2 = SpellLearningTextCatalog::page_breaks_of(entry);
        return _lines_steps(part1, part2, true);
    }();
}

// Die Frageblöcke enden auf `GOSUB970`: hinter der letzten Zeile steht ein
// Leerzeichen und dahinter der Eingabecursor. Das Leerzeichen aus Z. 970
// haengt `IngameScreen.begin_inline_input()` an, ausgeloest vom ASK-Schritt.
//
// **Hier stand bis 2026-09-02 eine zweite Quelle dafuer** --
// `lines[-1] = "%s " % lines[-1]`. Sie war eine Kompensation: die Daten
// trugen das EIGENE Leerzeichen aus Z. 2004/2021 nicht (die Ausgabe des
// Erzeugers hinkte dem Sammler-Fix aus Nr. 180 neun Tage hinterher), und
// die angehaengte Stelle hat das Bild zufaellig richtig gemacht. Seit die
// Daten es tragen (Nr. 214.3) waere sie das dritte Leerzeichen.
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_ask_steps(String block) {
    Dictionary entry = SpellLearningTextCatalog::order_block(_teacher->magic_order_id, block);
    Int gold = _pending_offer != nullptr ? _pending_offer->gold_cost : -1;
    TypedArray<String> lines = SpellLearningTextCatalog::lines_of(entry, gold);
    TypedArray<Ref<LocationDialogueStep>> steps = _lines_steps(lines, SpellLearningTextCatalog::page_breaks_of(entry), false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// GOSUB800: Leerzeile, gelbe Sprecherkopfzeile, dann die Rede in Hellgruen.
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_speech_steps(
    Array lines, TypedArray<Int> page_breaks, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : speaker_header_lines) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, page_breaks, true, closes_quote));
    return steps;
}

// Fortsetzung derselben Rede -- ohne neue Kopfzeile und ohne oeffnendes
// Anfuehrungszeichen (Z. 2005/2020/2030 haben kein eigenes `GOSUB800`).
TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_lines_steps(Array lines, TypedArray<Int> page_breaks, bool closes_quote) {
    return _quoted_lines(lines, page_breaks, false, closes_quote);
}

TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_quoted_lines(
    Array lines, TypedArray<Int> page_breaks, bool opens_quote, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        String text = to_string(lines[index]);
        if (index == 0 && opens_quote) {
            text = LocationDialogueStep::opening_speech(text);
        }
        if (index == lines.size() - 1 && closes_quote) {
            text = LocationDialogueStep::closing_speech(text);
        }
        steps.append(LocationDialogueStep::line(text, LocationDialogueStep::Role::SPEECH));
        if (page_breaks.has(index)) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
        }
    }
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> SpellLearningConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

static const ClassBinder<SpellLearningConversation> binder_SpellLearningConversation(
    "SpellLearningConversation", "res://scripts/magic/spell_learning_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &SpellLearningConversation::is_active);
        c.field("state", &SpellLearningConversation::state);
        c.field("last_quote", &SpellLearningConversation::last_quote);
        c.field("last_result", &SpellLearningConversation::last_result);
        c.method("selection_keyword", &SpellLearningConversation::selection_keyword);
    });

}  // namespace ddd
