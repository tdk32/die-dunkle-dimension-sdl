#include "game/merchant/merchant_conversation.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/items/equipment_service.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_inventory_entry.h"
#include "game/merchant/merchant_price_result.h"
#include "game/merchant/merchant_price_service.h"
#include "game/merchant/merchant_transaction_request.h"
#include "game/merchant/merchant_transaction_result.h"
#include "game/merchant/merchant_transaction_service.h"

namespace ddd {

const Dictionary& MerchantConversation::ECHOES_BY_KEYWORD() {
    static const Dictionary value = dict({{"RUES"_s, "TUNG"_s}, {"WAFF"_s, "EN"_s}});
    return value;
}

const Dictionary& MerchantConversation::SPEAKER_HEADER_LINES_BY_KEYWORD() {
    static const Dictionary value = dict(
        {{"RUES"_s, array_of<String>({"DER RÜSTUNGS-"_s, "MACHER"_s, "SAGT:"_s})},
         {"WAFF"_s, array_of<String>({"DER WAFFEN-"_s, "SCHMIED"_s, "SAGT:"_s})}});
    return value;
}

const TypedArray<String>& MerchantConversation::BUY_OR_SELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"WILLST DU"_s, "KAUFEN ODER"_s, "VERKAUFEN? "_s});
    return value;
}

const TypedArray<String>& MerchantConversation::OFFER_PROMPT_LINES() {
    static const TypedArray<String> value = array_of<String>({"WAS MÖCHTEST DU"_s, "KAUFEN? (%s) "_s});
    return value;
}

const TypedArray<String>& MerchantConversation::UNKNOWN_SELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"TUT MIR LEID,"_s, "ABER DAS NEHME"_s, "ICH NICHT."_s});
    return value;
}

const TypedArray<String>& MerchantConversation::UNKNOWN_BUY_LINES() {
    static const TypedArray<String> value = array_of<String>({"TUT MIR LEID,"_s, "ABER DAS HABE"_s, "ICH NICHT."_s});
    return value;
}

const TypedArray<String>& MerchantConversation::SELL_OFFER_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"HM - GEBRAUCHT"_s, "GEBE ICH DIR"_s, "DAFÜR - SAGEN"_s, "WIR - {price} GOLD-"_s, "STÜCKE, OK?"_s});
    return value;
}

const TypedArray<String>& MerchantConversation::BUY_OFFER_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"EIN SCHÖNES"_s, "STÜCK. UND FÜR"_s, "NUR {price} GOLD-"_s, "STÜCKE GEHÖRT"_s, "ES DIR, OK?"_s});
    return value;
}

const TypedArray<String>& MerchantConversation::DECLINE_LINES() {
    static const TypedArray<String> value = array_of<String>({"NA, DANN NICHT."_s});
    return value;
}

const TypedArray<String>& MerchantConversation::NO_GOLD_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
    return value;
}

const TypedArray<String>& MerchantConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const Dictionary& MerchantConversation::OFFER_PAGE_BREAKS_BY_KEYWORD() {
    static const Dictionary value = dict({{"WAFF"_s, array_of<Int>({6, 10})}});
    return value;
}

void MerchantConversation::_init(Ref<MerchantData> merchant, Ref<CharacterData> character) {
    _merchant = merchant;
    _character = character;
}

// Z. 404/405: `RUES` beim Ruestungsmacher, `WAFF` beim Waffenschmied.
String MerchantConversation::merchant_keyword() {
    return _merchant != nullptr ? _merchant->npc_dialogue_keyword : ""_s;
}

// Z. 404/405 -> Z. 2000/2040: die Wortergaenzung des Schluesselworts und
// direkt danach GOSUB980 mit der K/V-Frage. Aufrufer ist
// NpcKeywordConversation, sobald `RUES`/`WAFF` im Verteiler faellt.
TypedArray<Ref<LocationDialogueStep>> MerchantConversation::begin_trade() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_merchant == nullptr || _character == nullptr) {
        state = State::FINISHED;
        return steps;
    }
    is_active = true;
    _pending_entry = nullptr;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _echo_for(_merchant->npc_dialogue_keyword)));
    // Z. 980: Kopfzeile plus die K/V-Frage.
    state = State::AWAITING_BUY_OR_SELL;
    steps.append_array(_speech_steps(BUY_OR_SELL_LINES(), false));
    // Z. 980 setzt den Cursor INLINE (`PRINT"VERKAUFEN? {05}{C7}{9D}";`) --
    // das Leerzeichen steht schon im Literal (Abweichung Nr. 244).
    steps.append(LocationDialogueStep::ask_inline(ASK_BUY_OR_SELL));
    return steps;
}

// Z. 980-982: einzelne Taste K oder V, alles andere wird ignoriert (kein
// Fehlertext, das Original wartet einfach weiter).
TypedArray<Ref<LocationDialogueStep>> MerchantConversation::handle_buy_or_sell(bool is_buy) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state != State::AWAITING_BUY_OR_SELL) {
        return steps;
    }
    _pending_is_buy = is_buy;
    state = State::AWAITING_ITEM_LETTER;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_buy ? BUY_KEY : SELL_KEY));
    steps.append(LocationDialogueStep::blank());
    if (!is_buy) {
        // Z. 2001/2041: der Verkauf zeigt KEINE Liste. Der Cursor steht
        // inline (`PRINT"UND WAS? (B-I) {05}{C7}{9D}";`), Nr. 244.
        steps.append(LocationDialogueStep::line(SELL_PROMPT_LINE % _letter_range_text(), LocationDialogueStep::Role::SPEECH));
        steps.append(LocationDialogueStep::ask_inline(_item_keys()));
        return steps;
    }
    steps.append_array(offer_steps());
    return steps;
}

// Z. 2020-2022/2050-2053: Kopfzeile, Leerzeile, Warenliste (beim
// Waffenschmied mit zwei Seitenumbruechen), Leerzeile, Frage.
TypedArray<Ref<LocationDialogueStep>> MerchantConversation::offer_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::line(OFFER_HEADER, LocationDialogueStep::Role::SPEECH));
    // Abweichung Nr. 268: die Leerzeile zwischen Kopfzeile und erster Ware.
    //
    //     2020 PRINT"ICH BIETE AN:{13}":SYS5681:FORI=1TO8:IFI=6THENI=7
    //     2021 SYS5681:PRINTCHR$(65+I)" "W$(I+18);:NEXT:...
    //
    // Z. 2020 schliesst die Kopfzeile mit `SYS5681` ab, der Schleifenrumpf
    // Z. 2021 beginnt mit einem ZWEITEN -- dazwischen bleibt eine Zeile
    // leer. Der Waffenschmied (Z. 2050/2051) ist zeichengleich gebaut.
    // Dieselbe Mechanik wie Nr. 267, hier eine Zeile spaeter.
    //
    // Am Bildschirm belegt (Trisdic, 2026-09-06, in BEIDEN Katalogen aus
    // dem Bildschirmspeicher gelesen), Quelltext in beiden Auflagen
    // zeichengleich.
    steps.append(LocationDialogueStep::blank());
    Array breaks = OFFER_PAGE_BREAKS_BY_KEYWORD().get(_merchant->npc_dialogue_keyword, Array()).to<Array>();
    Int printed = 0;
    for (Ref<MerchantInventoryEntry> entry : MerchantCatalog::get_inventory(_merchant->id)) {
        steps.append(
            LocationDialogueStep::line("%s %s"_s % array({entry->letter, entry->get_display_name()}), LocationDialogueStep::Role::SPEECH));
        printed += 1;
        if (breaks.has(printed)) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
            // Abweichung Nr. 270: der Warenkatalog ist eine der zwoelf
            // Stellen des Originals, an denen hinter dem Seitenumbruch
            // WIRKLICH eine Leerzeile steht -- und zwar aus demselben Grund
            // wie Nr. 268 eine Zeile hoeher. Z. 2052 (`NEXT`) springt in den
            // Schleifenrumpf Z. 2051 zurueck, und der beginnt mit einem
            // eigenen `SYS5681`:
            //
            //     2051 SYS5681:PRINTCHR$(65+I)" "W$(I+18);:...:GOSUB960
            //     2052 NEXT
            //
            // Sieben Staedte tragen diese Stelle (`twnd`-`twnj` Z. 2051),
            // sieben der zwoelf Leerzeilen des ganzen Spiels. Am Bildschirm
            // belegt (Trisdic, 2026-09-06, Bildschirmspeicher).
            steps.append(LocationDialogueStep::blank());
        }
    }
    steps.append(LocationDialogueStep::blank());
    String range_text = _letter_range_text();
    for (String line : OFFER_PROMPT_LINES()) {
        steps.append(LocationDialogueStep::line(line.contains("%s"_s) ? line % range_text : line, LocationDialogueStep::Role::SPEECH));
    }
    // Z. 2022/2053 `PRINT"KAUFEN? (B-I) {05}{C7}{9D}";` -- Cursor inline,
    // das Leerzeichen steht schon in OFFER_PROMPT_LINES (Nr. 244).
    steps.append(LocationDialogueStep::ask_inline(_item_keys()));
    return steps;
}

// Z. 2003-2033/2043-2057: Buchstabe -> Katalogeintrag -> Besitzpruefung ->
// Preis + Bestaetigung. Jeder Sonderfall geht direkt zurueck zur
// Schluesselwortabfrage (GOTO400), nicht erneut in die Warenauswahl.
//
// `letter` darf leer sein: Z. 2002/2023 nehmen JEDE Taste an, erst
// Z. 2003/2024 pruefen die Buchstabenspanne. Eine Taste ausserhalb der
// Spanne ist damit kein verschluckter Tastendruck, sondern die Absage --
// quittiert mit einem **Leerzeichen** statt mit dem getippten Zeichen
// (`PRINT" {99}{13}"`, nicht `PRINTU$`).
TypedArray<Ref<LocationDialogueStep>> MerchantConversation::handle_item_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state != State::AWAITING_ITEM_LETTER) {
        return steps;
    }
    Ref<MerchantInventoryEntry> entry = _find_entry_by_letter(letter);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, entry != nullptr ? letter : UNKNOWN_ITEM_ECHO));
    steps.append(LocationDialogueStep::blank());
    if (entry == nullptr) {
        _finish_trade();
        steps.append_array(_quoted_lines(_pending_is_buy ? UNKNOWN_BUY_LINES() : UNKNOWN_SELL_LINES(), false, true));
        steps.append_array(_closing_steps());
        return steps;
    }
    bool owned = _owns(entry);
    // Z. 2006/2026 drucken nur den Namen; das Komma kommt erst in Z. 2008/2028,
    // also hinter den Absagen aus Z. 2007/2027 (Nr. 357).
    bool is_refused = owned == _pending_is_buy;
    steps.append(LocationDialogueStep::line(entry->get_display_name() + (is_refused ? ""_s : ","_s), LocationDialogueStep::Role::SPEECH));
    if (_pending_is_buy && owned) {
        _finish_trade();
        steps.append(LocationDialogueStep::line(ALREADY_OWNED_LINE, LocationDialogueStep::Role::SPEECH));
        steps.append_array(_closing_steps());
        return steps;
    }
    if (!_pending_is_buy && !owned) {
        _finish_trade();
        steps.append(LocationDialogueStep::line(NOT_OWNED_LINE, LocationDialogueStep::Role::SPEECH));
        steps.append_array(_closing_steps());
        return steps;
    }
    _pending_entry = entry;
    state = State::AWAITING_PRICE_CONFIRMATION;
    Array template_ = _pending_is_buy ? BUY_OFFER_LINES() : SELL_OFFER_LINES();
    if (_pending_is_buy) {
        _pending_price = MerchantPriceService::calculate_buy_price(_merchant, entry, _character)->final_price;
    } else {
        _pending_price = MerchantPriceService::calculate_sell_price(_merchant, entry, _character)->final_price;
    }
    for (Variant line : template_) {
        steps.append(
            LocationDialogueStep::line(to_string(line).replace("{price}"_s, str(_pending_price)), LocationDialogueStep::Role::SPEECH));
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 2011-2013/2030-2033: Bestaetigung -> tatsaechliche Transaktion
// ausschliesslich ueber MerchantTransactionService. Nach jedem Ergebnis
// (Erfolg, Ablehnung, zu wenig Gold) geht es zurueck zur
// Schluesselwortabfrage -- das Gespraech bleibt offen.
TypedArray<Ref<LocationDialogueStep>> MerchantConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state != State::AWAITING_PRICE_CONFIRMATION) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
    Ref<MerchantInventoryEntry> entry = _pending_entry;
    _finish_trade();
    if (!answer) {
        steps.append_array(_answer_steps(DECLINE_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<MerchantTransactionRequest> request = make<MerchantTransactionRequest>();
    request->merchant_id = _merchant->id;
    request->category = entry->category;
    request->catalog_index = entry->catalog_index;
    request->expected_unit_price = _pending_price;
    Ref<MerchantTransactionResult> result;
    if (_pending_is_buy) {
        request->transaction_type = MerchantTransactionRequest::Type::BUY;
        result = MerchantTransactionService::buy(_character, request);
    } else {
        request->transaction_type = MerchantTransactionRequest::Type::SELL;
        result = MerchantTransactionService::sell(_character, request);
    }
    Array lines = array({DEAL_LINE});
    if (!result->success) {
        // `MESSAGE_INSUFFICIENT_GOLD` ist ein maschineller Schluessel, kein
        // Satz (Abweichung Nr. 133) -- der Wortlaut steht hier in
        // NO_GOLD_LINES, zweizeilig an der PRINT-Grenze von `twnc` Z. 9003.
        lines = result->messages.has(MerchantTransactionService::MESSAGE_INSUFFICIENT_GOLD) ? NO_GOLD_LINES() : DEFAULT_LINES();
    }
    steps.append_array(_answer_steps(lines));
    steps.append_array(_closing_steps());
    return steps;
}

Ref<MerchantInventoryEntry> MerchantConversation::_find_entry_by_letter(String letter) {
    for (Ref<MerchantInventoryEntry> entry : MerchantCatalog::get_inventory(_merchant->id)) {
        if (entry->letter == letter) {
            return entry;
        }
    }
    return nullptr;
}

bool MerchantConversation::_owns(Ref<MerchantInventoryEntry> entry) {
    const String subject = entry->category;
    if (subject == EquipmentService::SLOT_WEAPON) {
        return _character->owned_weapon_ids.has(entry->catalog_index);
    } else if (subject == EquipmentService::SLOT_ARMOR) {
        return _character->owned_armor_ids.has(entry->catalog_index);
    } else if (subject == EquipmentService::SLOT_SHIELD) {
        return _character->owned_shield_ids.has(entry->catalog_index);
    }
    return false;
}

// Z. 2003/2024: das Original prueft eine Buchstabenspanne mit einer Luecke
// (`U$<>"G"` bzw. `U$<>"N"`) -- hier ergibt sie sich aus dem Katalog.
String MerchantConversation::_item_keys() {
    String keys = ""_s;
    for (Ref<MerchantInventoryEntry> entry : MerchantCatalog::get_inventory(_merchant->id)) {
        keys += entry->letter;
    }
    return keys;
}

String MerchantConversation::_letter_range_text() {
    TypedArray<String> letters;
    for (Ref<MerchantInventoryEntry> entry : MerchantCatalog::get_inventory(_merchant->id)) {
        letters.append(entry->letter);
    }
    letters.sort();
    if (letters.is_empty()) {
        return ""_s;
    }
    return "%s-%s"_s % array({letters[0], letters[letters.size() - 1]});
}

// --- Originaltexte (siehe docs/merchant_system_analysis.md) ---

String MerchantConversation::_echo_for(String keyword) {
    return to_string(ECHOES_BY_KEYWORD().get(keyword, DEFAULT_ECHO));
}

Array MerchantConversation::_speaker_header_lines() {
    if (!speaker_header_lines.is_empty()) {
        return speaker_header_lines;
    }
    return SPEAKER_HEADER_LINES_BY_KEYWORD()
        .get(_merchant->npc_dialogue_keyword, array({"DER %s"_s % _merchant->npc_role.to_upper(), "SAGT:"_s}))
        .to<Array>();
}

// GOTO400: jeder Ausgang des Handelszweigs gibt den Verteiler wieder frei.
void MerchantConversation::_finish_trade() {
    is_active = false;
    state = State::FINISHED;
    _pending_entry = nullptr;
}

// GOSUB800: Leerzeile, gelbe Sprecherkopfzeile, dann die Rede in Hellgruen.
TypedArray<Ref<LocationDialogueStep>> MerchantConversation::_speech_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (Variant header : _speaker_header_lines()) {
        steps.append(LocationDialogueStep::line(to_string(header), LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, true, closes_quote));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> MerchantConversation::_answer_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_quoted_lines(lines, false, closes_quote));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> MerchantConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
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
    }
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> MerchantConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

static const ClassBinder<MerchantConversation> binder_MerchantConversation(
    "MerchantConversation", "res://scripts/merchant/merchant_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &MerchantConversation::is_active);
        c.field("state", &MerchantConversation::state);
    });

}  // namespace ddd
