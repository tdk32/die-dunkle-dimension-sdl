// Uebersetzt aus tests/test_herbalist.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/herbalist/herbalist_catalog.h"
#include "game/herbalist/herbalist_conversation.h"
#include "game/herbalist/herbalist_data.h"
#include "game/herbalist/herbalist_service.h"
#include "game/magic/ingredient_catalog.h"

namespace ddd {

// Kraeuterfrau/Ingredienzienhandel (siehe
// docs/ingredient_sources_analysis.md). Schwerpunkt: die ortsabhaengige
// vierte Ware -- ohne Damraskan (Zirbelkraut) und Gaht (Totenblume) waere
// der Bannbrecher im Endgebiet nicht auslösbar.
class TestHerbalist : public McpTestSuite {
    DDD_CLASS(TestHerbalist, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int gold = 100);
    void test_six_herbalists_exist_and_worthal_has_none();
    void test_fourth_slot_differs_per_city();
    void test_first_three_slots_are_identical_everywhere();
    void test_pack_sizes_follow_the_original();
    void test_purchase_adds_the_pack_and_costs_one_gold();
    void test_purchase_in_damraskan_yields_zirbelkraut();
    void test_purchase_in_gaht_yields_totenblume();
    void test_quantity_is_capped_at_99_but_gold_is_still_spent();
    void test_purchase_without_gold_changes_nothing();
    void test_unknown_slot_is_rejected();
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Array _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    Ref<HerbalistConversation> _conversation(String city_id, Ref<CharacterData> character);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<HerbalistConversation> conversation, String keyword);
    void test_start_greets_and_asks_for_a_keyword();
    void test_krae_opens_the_magic_question();
    void test_name_and_profession_come_from_the_shared_frame();
    void test_health_answer_differs_per_city();
    void test_farewell_uses_the_female_narrator_line();
    void test_declining_the_magic_question_returns_to_the_prompt();
    void test_not_magic_user_text_differs_in_muspel();
    void test_full_purchase_dialogue();
    void test_pack_size_is_announced_for_the_first_three_slots();
    void test_repeat_offer_buys_again();
    void test_declining_the_price_leaves_the_trade();
    void test_missing_gold_leaves_the_trade();
    void test_invalid_item_letter_ends_the_purchase();
    void test_invalid_item_letter_echoes_a_blank();
    void test_gift_hint_only_in_mubrak();
    void test_gift_hint_pauses_after_the_whisper_and_the_hush();
    Ref<CharacterData> _domick_character(Int gold = 100);
    void test_domi_offers_the_mushroom_in_mubrak();
    void test_domi_is_unknown_to_the_other_herbalists();
    void test_declining_the_offer_returns_to_the_prompt();
    void test_accepting_shows_the_hint_and_the_price();
    void test_declining_the_price_leaves_the_domick_trade();
    void test_domick_without_enough_gold_changes_nothing();
    void test_domick_purchase_costs_ten_gold_and_adds_four_portions();
    void test_domick_loop_repeats_hint_and_price_every_round();
    void test_domick_quantity_is_capped_at_99_but_gold_is_still_spent();
    void test_gift_der_nacht_has_no_other_source();
    void test_mubrak_blank_lines_match_the_original();
    Int _blanks_before_text(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_only_the_mubrak_herbalist_completes_the_secret_words();
};

String TestHerbalist::suite_name() {
    return "herbalist"_s;
}

Ref<CharacterData> TestHerbalist::_character(Int gold) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->gold = gold;
    return character;
}

// --- Katalog ---

void TestHerbalist::test_six_herbalists_exist_and_worthal_has_none() {
    TypedArray<Ref<HerbalistData>> all = HerbalistCatalog::build();
    assert_eq(all.size(), 6);
    assert_true(HerbalistCatalog::get_for_city("worthal"_s) == nullptr, "Worthal hat im Original keine Kraeuterfrau"_s);
}

void TestHerbalist::test_fourth_slot_differs_per_city() {
    // Der Kern des Systems: nur diese beiden Staedte fuehren die
    // Bannbrecher-Zutaten.
    assert_eq(HerbalistCatalog::get_for_city("damraskan"_s)->fourth_ingredient_id, IngredientCatalog::ZIRBELKRAUT);
    assert_eq(HerbalistCatalog::get_for_city("gaht"_s)->fourth_ingredient_id, IngredientCatalog::TOTENBLUME);
    // Die uebrigen vier fuehren Blutflechte.
    for (String city : array_of<String>({"trisdic"_s, "ackbah"_s, "muspel"_s, "mubrak"_s})) {
        assert_eq(
            HerbalistCatalog::get_for_city(city)->fourth_ingredient_id, IngredientCatalog::BLUTFLECHTE,
            "Stadt %s muss Blutflechte fuehren"_s % city);
    }
}

void TestHerbalist::test_first_three_slots_are_identical_everywhere() {
    for (String city : array_of<String>({"trisdic"_s, "gaht"_s, "damraskan"_s})) {
        TypedArray<Dictionary> slots = HerbalistCatalog::offer_slots(HerbalistCatalog::get_for_city(city));
        assert_eq(slots.size(), 4);
        assert_eq(to_int(slots[0]["ingredient_id"_s]), IngredientCatalog::SCHWEFEL);
        assert_eq(to_int(slots[1]["ingredient_id"_s]), IngredientCatalog::KNOBLAUCH);
        assert_eq(to_int(slots[2]["ingredient_id"_s]), IngredientCatalog::GINSENG);
    }
}

void TestHerbalist::test_pack_sizes_follow_the_original() {
    // Z. 2108: ZZ = 10 / 6 / 3 / 1 nach Seltenheit.
    TypedArray<Dictionary> slots = HerbalistCatalog::offer_slots(HerbalistCatalog::get_for_city("trisdic"_s));
    assert_eq(to_int(slots[0]["quantity"_s]), 10);
    assert_eq(to_int(slots[1]["quantity"_s]), 6);
    assert_eq(to_int(slots[2]["quantity"_s]), 3);
    assert_eq(to_int(slots[3]["quantity"_s]), 1);
}

// --- Kauf ---

void TestHerbalist::test_purchase_adds_the_pack_and_costs_one_gold() {
    Ref<CharacterData> character = _character(10);
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, HerbalistCatalog::get_for_city("trisdic"_s), "A"_s);
    assert_true(result->success);
    assert_eq(result->quantity_after, 10);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::SCHWEFEL), 10);
    assert_eq(character->gold, 9, "genau ein Goldstueck"_s);
}

void TestHerbalist::test_purchase_in_damraskan_yields_zirbelkraut() {
    Ref<CharacterData> character = _character();
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, HerbalistCatalog::get_for_city("damraskan"_s), "D"_s);
    assert_true(result->success);
    assert_eq(result->ingredient_id, IngredientCatalog::ZIRBELKRAUT);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ZIRBELKRAUT), 1);
}

void TestHerbalist::test_purchase_in_gaht_yields_totenblume() {
    Ref<CharacterData> character = _character();
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, HerbalistCatalog::get_for_city("gaht"_s), "D"_s);
    assert_true(result->success);
    assert_eq(result->ingredient_id, IngredientCatalog::TOTENBLUME);
}

void TestHerbalist::test_quantity_is_capped_at_99_but_gold_is_still_spent() {
    // Original Z. 2122: `IFJ>99THENJ=99` -- der Deckel kappt, bezahlt wird
    // trotzdem (keine "hilfreiche" Pruefung ergaenzen).
    Ref<CharacterData> character = _character();
    character->set_ingredient_quantity(IngredientCatalog::SCHWEFEL, 95);
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, HerbalistCatalog::get_for_city("trisdic"_s), "A"_s);
    assert_true(result->success);
    assert_eq(result->quantity_after, 99);
    assert_eq(result->quantity_added, 4);
    assert_eq(character->gold, 99);
}

void TestHerbalist::test_purchase_without_gold_changes_nothing() {
    Ref<CharacterData> character = _character(0);
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, HerbalistCatalog::get_for_city("trisdic"_s), "A"_s);
    assert_false(result->success);
    assert_eq(result->blocked_reason, HerbalistService::BLOCKED_NOT_ENOUGH_GOLD);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::SCHWEFEL), 0);
    assert_eq(character->gold, 0);
}

void TestHerbalist::test_unknown_slot_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, HerbalistCatalog::get_for_city("trisdic"_s), "Z"_s);
    assert_false(result->success);
    assert_eq(result->blocked_reason, HerbalistService::BLOCKED_UNKNOWN_SLOT);
}

// --- Dialog ---
//
// Seit der Umstellung auf das originalgetreue Textfenster liefert die
// Gespraechsklasse LocationDialogueStep und laeuft ueber den gemeinsamen
// Schluesselwort-Prompt: erst "KRAE", dann die drei Gates.

TypedArray<String> TestHerbalist::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Array TestHerbalist::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    Array out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

Ref<HerbalistConversation> TestHerbalist::_conversation(String city_id, Ref<CharacterData> character) {
    Ref<HerbalistConversation> conversation = make<HerbalistConversation>();
    conversation->character_override = character;
    conversation->start(HerbalistCatalog::get_for_city(city_id));
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestHerbalist::_type(Ref<HerbalistConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

void TestHerbalist::test_start_greets_and_asks_for_a_keyword() {
    Ref<HerbalistConversation> conversation = make<HerbalistConversation>();
    conversation->character_override = _character();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start(HerbalistCatalog::get_for_city("trisdic"_s));
    assert_eq(_texts(steps).slice(0, 3), array_of<String>({"DU SPRICHST"_s, "EINE ALTE FRAU"_s, "AN."_s}));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::PROMPT));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
}

// Der Handel beginnt erst nach "KRAE" -- vorher gibt es den normalen
// Schluesselwort-Prompt wie bei jedem anderen Stadt-NPC.
void TestHerbalist::test_krae_opens_the_magic_question() {
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, _character());
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "KRAE"_s);
    assert_eq(conversation->mode, HerbalistConversation::Mode::MAGIC_CONFIRM);
    assert_true(_texts(steps).has("MAGIEKUNDIG?"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::ASK));
}

void TestHerbalist::test_name_and_profession_come_from_the_shared_frame() {
    Ref<HerbalistConversation> conversation = _conversation("gaht"_s, _character());
    assert_true(" "_s.join(PackedStringArray(_texts(_type(conversation, "NAME"_s)))).contains("CHREOLA"_s));
    assert_true(" "_s.join(PackedStringArray(_texts(_type(conversation, "BERU"_s)))).contains("KRÄUTERWEIB"_s));
}

// Z. 852 ist pro Stadt verschieden.
void TestHerbalist::test_health_answer_differs_per_city() {
    Ref<HerbalistConversation> trisdic = _conversation("trisdic"_s, _character());
    assert_true(" "_s.join(PackedStringArray(_texts(_type(trisdic, "GESU"_s)))).contains("ICH BIN ALT UND SCHWACH"_s));
    Ref<HerbalistConversation> mubrak = _conversation("mubrak"_s, _character());
    assert_true(" "_s.join(PackedStringArray(_texts(_type(mubrak, "GESU"_s)))).contains("DAS RHEUMA PLAGT MICH"_s));
}

// Z. 897: bei H>13 heisst es "SIE WENDET SICH AB.".
void TestHerbalist::test_farewell_uses_the_female_narrator_line() {
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, _character());
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "WIED"_s);
    assert_false(conversation->is_active());
    assert_true(_texts(steps).has("SIE WENDET SICH"_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::END));
}

// Z. 2101-2102: die Absage beendet NICHT das Gespraech, sie springt per
// GOTO400 zum Schluesselwort-Prompt zurueck.
void TestHerbalist::test_declining_the_magic_question_returns_to_the_prompt() {
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, _character());
    _type(conversation, "KRAE"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("INGREDIENZEN?"_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
    assert_true(conversation->is_active());
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::PROMPT));
}

// Z. 2101 in Muspel und Mubrak schiebt ein "DU" ein.
void TestHerbalist::test_not_magic_user_text_differs_in_muspel() {
    Ref<HerbalistConversation> conversation = _conversation("muspel"_s, _character());
    _type(conversation, "KRAE"_s);
    assert_true(_texts(conversation->handle_yes_no(false)).has("DU DENN DANN"_s));
}

void TestHerbalist::test_full_purchase_dialogue() {
    Ref<CharacterData> character = _character();
    Ref<HerbalistConversation> conversation = _conversation("damraskan"_s, character);
    _type(conversation, "KRAE"_s);
    TypedArray<String> offer = _texts(conversation->handle_yes_no(true));
    assert_true(offer.has("ICH HABE:"_s));
    assert_true(offer.has("D ZIRBELKRAUT"_s), "Slot D muss die Stadtware nennen"_s);
    assert_eq(conversation->mode, HerbalistConversation::Mode::CHOOSE_ITEM);
    TypedArray<String> quote = _texts(conversation->handle_item_letter("D"_s));
    assert_true(quote.has("STÜCK, OK?"_s));
    // Slot D ist eine Einheit -- kein "'ER PACK"-Satz (Original Z. 2109).
    for (String line : quote) {
        assert_false(line.contains("'ER"_s), "fuer Einzelstuecke nennt das Original keine Packungsgroesse"_s);
    }
    TypedArray<Ref<LocationDialogueStep>> bought_steps = conversation->handle_yes_no(true);
    TypedArray<String> bought = _texts(bought_steps);
    assert_true(bought.has("BITTE SEHR!"_s));
    // Z. 2122/2123: zweimal `SYS5681`, also eine Leerzeile (Nr. 358).
    Int now_have = -1;
    for (Int index = 0, index_end = bought_steps.size(); index < index_end; ++index) {
        if (bought_steps[index]->text == "DU HAST NUN"_s) {
            now_have = index;
        }
    }
    assert_true(now_have > 0);
    assert_eq(bought_steps[now_have - 1]->kind, LocationDialogueStep::Kind::BLANK);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ZIRBELKRAUT), 1);
    assert_true(bought.has("NOCH EINE?"_s), "das Original bietet direkt eine Wiederholung an"_s);
    assert_eq(conversation->mode, HerbalistConversation::Mode::PURCHASE_CONFIRM);
}

void TestHerbalist::test_pack_size_is_announced_for_the_first_three_slots() {
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, _character());
    _type(conversation, "KRAE"_s);
    conversation->handle_yes_no(true);
    assert_true(_texts(conversation->handle_item_letter("A"_s)).has("GIBT'S IM 10'ER"_s));
}

void TestHerbalist::test_repeat_offer_buys_again() {
    Ref<CharacterData> character = _character();
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, character);
    _type(conversation, "KRAE"_s);
    conversation->handle_yes_no(true);
    conversation->handle_item_letter("C"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);  // "NOCH EINE?" -> ja
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GINSENG), 6, "zweimal drei Stueck"_s);
    assert_eq(character->gold, 98);
}

// Z. 2120 `IFU$="N"GOTO9002`: die Absage geht zum Schluesselwort-Prompt,
// NICHT zurueck zur Warenliste.
void TestHerbalist::test_declining_the_price_leaves_the_trade() {
    Ref<CharacterData> character = _character();
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, character);
    _type(conversation, "KRAE"_s);
    conversation->handle_yes_no(true);
    conversation->handle_item_letter("A"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("NA, DANN NICHT."_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
    assert_eq(character->gold, 100);
}

// Z. 2121 `IFGP<ZGOTO9003`: ebenfalls raus aus dem Handel.
void TestHerbalist::test_missing_gold_leaves_the_trade() {
    Ref<CharacterData> character = _character(0);
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, character);
    _type(conversation, "KRAE"_s);
    conversation->handle_yes_no(true);
    conversation->handle_item_letter("A"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("GENUG GOLD!"_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::SCHWEFEL), 0);
}

// Z. 2106 `GETU$:IFU$=""GOTO2106` nimmt JEDE Taste an; erst Z. 2107
// `IFU$<"A"ORU$>"D"GOTO2025` prueft die Spanne -- und `2025` ist die
// Kaufabsage des Haendlerblocks ("TUT MIR LEID, ABER DAS HABE ICH NICHT."),
// die auf `GOTO400` endet. Eine falsche Taste beendet den Handel, sie wird
// nicht ignoriert; korrigiert 2026-08-17. Der frueher hier geprueste
// "ignoriert"-Fall las nur die GET-Zeile, nicht die Pruefzeile dahinter.
void TestHerbalist::test_invalid_item_letter_ends_the_purchase() {
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, _character());
    _type(conversation, "KRAE"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_item_letter("Z"_s);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("ICH NICHT."_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
}

// Z. 2025 quittiert die Taste mit einem Leerzeichen (`PRINT" {99}{13}"`),
// nicht mit dem getippten Zeichen.
void TestHerbalist::test_invalid_item_letter_echoes_a_blank() {
    Ref<HerbalistConversation> conversation = _conversation("trisdic"_s, _character());
    _type(conversation, "KRAE"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_item_letter("Z"_s);
    assert_true(steps.size() > 0);
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[0]->text, " "_s);
}

// Z. 1070-1071/1090: nur Mubraks MERRIL kennt "GIFT" -- reiner Dialog.
void TestHerbalist::test_gift_hint_only_in_mubrak() {
    Ref<HerbalistConversation> mubrak = _conversation("mubrak"_s, _character());
    String joined = " "_s.join(PackedStringArray(_texts(_type(mubrak, "GIFT"_s))));
    assert_true(joined.contains("PSST!"_s));
    assert_true(joined.contains("WER HAT DIR DAS"_s));
    Ref<HerbalistConversation> trisdic = _conversation("trisdic"_s, _character());
    assert_true(" "_s.join(PackedStringArray(_texts(_type(trisdic, "GIFT"_s)))).contains("ICH DIR NICHTS"_s));
}

// Abweichung Nr. 328: Z. 1070/1071 tragen je ein `FORI=1TO2E3:NEXT` --
// hinter "PSST!" und hinter "LEISER!", jeweils VOR der Leerzeile.
void TestHerbalist::test_gift_hint_pauses_after_the_whisper_and_the_hush() {
    Ref<HerbalistConversation> mubrak = _conversation("mubrak"_s, _character());
    String last_line = ""_s;
    TypedArray<String> paused;
    TypedArray<Int> after_pause;
    for (Ref<LocationDialogueStep> step : _type(mubrak, "GIFT"_s)) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            last_line = step->text;
        } else if (step->kind == LocationDialogueStep::Kind::DELAY) {
            paused.append(last_line);
            assert_true(absf(step->delay_seconds() - 2.103) < 0.01, "126,2 Jiffies: %s"_s % step->delay_seconds());
        }
    }
    assert_eq(paused.size(), 2, "zwei Kunstpausen: %s"_s % array({paused}));
    assert_true(paused[0].ends_with("PSST!"_s));
    assert_eq(paused[1], "LEISER!"_s);
    Array kinds = _kinds(_type(_conversation("mubrak"_s, _character()), "GIFT"_s));
    Int first = kinds.find(LocationDialogueStep::Kind::DELAY);
    assert_eq(kinds[first + 1], LocationDialogueStep::Kind::BLANK, "die Leerzeile kommt NACH der Pause"_s);
}

// --- DOMICK: der zweite Handel der Mubraker Kraeuterfrau ---
//
// Z. 441 + Z. 1072-1080. Nicht die Warenliste A-D, sondern ein eigener
// Block: 10 Gold je Kauf, vier Portionen "GIFT DER NACHT", und eine
// Kaufschleife, die per GOTO1076 auf die Einstiegsfrage zurueckspringt.

Ref<CharacterData> TestHerbalist::_domick_character(Int gold) {
    Ref<CharacterData> character = _character(gold);
    character->set_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT, 0);
    return character;
}

// Z. 1072: das Echo macht aus DOMI den Namen DOMICK.
void TestHerbalist::test_domi_offers_the_mushroom_in_mubrak() {
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, _domick_character());
    TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, "DOMI"_s);
    String joined = " "_s.join(PackedStringArray(_texts(steps)));
    assert_true(joined.contains("FÜR GANZ BESON-"_s));
    assert_true(joined.contains("ETWAS DAVON?"_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::DOMICK_OFFER);
    TypedArray<String> echoes;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            echoes.append(step->text);
        }
    }
    assert_true(echoes.has("CK"_s), "Z. 1072 ergaenzt DOMI zu DOMICK"_s);
}

// Z. 441 bindet den Block an H=14 IN MUBRAK -- anderswo faellt DOMI auf
// Z. 440-441 zurueck.
void TestHerbalist::test_domi_is_unknown_to_the_other_herbalists() {
    for (String city : array_of<String>({"trisdic"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s})) {
        Ref<HerbalistConversation> conversation = _conversation(city, _domick_character());
        String joined = " "_s.join(PackedStringArray(_texts(_type(conversation, "DOMI"_s))));
        assert_true(joined.contains("ICH DIR NICHTS"_s), "%s darf DOMICK nicht kennen"_s % city);
    }
}

// Z. 1076 `IFU$="N"THENPRINT"WIE DU WILLST.%":GOTO400`.
void TestHerbalist::test_declining_the_offer_returns_to_the_prompt() {
    Ref<CharacterData> character = _domick_character();
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, character);
    _type(conversation, "DOMI"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("WIE DU WILLST."_s));
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::PROMPT));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
    assert_eq(character->gold, 100);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT), 0);
}

// Z. 1077-1078: erst der Portionshinweis, dann die Preisfrage aus Z. 9000.
void TestHerbalist::test_accepting_shows_the_hint_and_the_price() {
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, _domick_character());
    _type(conversation, "DOMI"_s);
    String joined = " "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(true))));
    assert_true(joined.contains("EIN PILZ REICHT"_s));
    assert_true(joined.contains("SPRÜCHE AUS."_s));
    // Z. 1078 endet ohne `%` -- das Anfuehrungszeichen bleibt offen.
    assert_false(joined.contains("SPRÜCHE AUS.%s"_s % LocationDialogueStep::QUOTE_GLYPH));
    assert_true(joined.contains("ABER 10 GOLD-"_s));
    assert_true(joined.contains("DU BEZAHLEN?"_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::DOMICK_PAY);
}

// Z. 9002: die Preisabsage beendet den Handel, ohne etwas zu veraendern.
void TestHerbalist::test_declining_the_price_leaves_the_domick_trade() {
    Ref<CharacterData> character = _domick_character();
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, character);
    _type(conversation, "DOMI"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("NA, DANN NICHT."_s));
    assert_eq(conversation->mode, HerbalistConversation::Mode::KEYWORD_INPUT);
    assert_eq(character->gold, 100);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT), 0);
}

// Z. 9003: zu wenig Gold blockiert.
void TestHerbalist::test_domick_without_enough_gold_changes_nothing() {
    Ref<CharacterData> character = _domick_character(9);
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, character);
    _type(conversation, "DOMI"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("GENUG GOLD!"_s));
    assert_eq(character->gold, 9);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT), 0);
}

// Z. 1078-1080: zehn Gold, vier Portionen, dann "NOCH MEHR?".
void TestHerbalist::test_domick_purchase_costs_ten_gold_and_adds_four_portions() {
    Ref<CharacterData> character = _domick_character();
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, character);
    _type(conversation, "DOMI"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    String joined = " "_s.join(PackedStringArray(_texts(steps)));
    assert_true(joined.contains("GUT, DU HAST"_s));
    assert_true(joined.contains("JETZT 4"_s));
    assert_true(joined.contains("PORTIONEN. NOCH"_s));
    assert_true(joined.contains("MEHR?"_s));
    assert_eq(character->gold, 90);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT), 4);
    assert_eq(conversation->mode, HerbalistConversation::Mode::DOMICK_OFFER, "Z. 1080 springt auf Z. 1076 zurueck"_s);
}

// Z. 1080 `GOTO1076`: die Schleife laeuft den GANZEN Block neu durch --
// Portionshinweis und Preisfrage inklusive.
void TestHerbalist::test_domick_loop_repeats_hint_and_price_every_round() {
    Ref<CharacterData> character = _domick_character();
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, character);
    _type(conversation, "DOMI"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    // "NOCH MEHR?" -> J fuehrt zurueck auf Z. 1077.
    String second = " "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(true))));
    assert_true(second.contains("EIN PILZ REICHT"_s));
    assert_true(second.contains("ABER 10 GOLD-"_s));
    assert_eq(character->gold, 90, "Die zweite Runde bucht erst nach dem Bezahlen ab"_s);
    String bought = " "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(true))));
    assert_true(bought.contains("JETZT 8"_s));
    assert_eq(character->gold, 80);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT), 8);
}

// Z. 1078 `IFJ>99THENJ=99` -- derselbe Deckel wie beim Ingredienzienhandel,
// das Gold ist trotzdem weg.
void TestHerbalist::test_domick_quantity_is_capped_at_99_but_gold_is_still_spent() {
    Ref<CharacterData> character = _domick_character();
    character->set_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT, 97);
    Ref<HerbalistConversation> conversation = _conversation("mubrak"_s, character);
    _type(conversation, "DOMI"_s);
    conversation->handle_yes_no(true);
    assert_true(" "_s.join(PackedStringArray(_texts(conversation->handle_yes_no(true)))).contains("JETZT 99"_s));
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT), 99);
    assert_eq(character->gold, 90);
}

// Mubrak ist die einzige Quelle -- ohne sie sind zwei Zauber tot.
void TestHerbalist::test_gift_der_nacht_has_no_other_source() {
    for (Ref<HerbalistData> herbalist : HerbalistCatalog::build()) {
        for (Dictionary slot : HerbalistCatalog::offer_slots(herbalist)) {
            assert_ne(
                to_int(slot.get("ingredient_id"_s, -1)), IngredientCatalog::GIFT_DER_NACHT,
                "Die Warenliste von %s darf den Pilz nicht fuehren"_s % herbalist->city_id);
        }
    }
    for (Int spell_id : array_of<Int>({10, 16})) {
        assert_true(
            IngredientCatalog::get_spell_ingredient_ids(spell_id).has(IngredientCatalog::GIFT_DER_NACHT),
            "Zauber %d braucht GIFT DER NACHT"_s % spell_id);
    }
}

// Nr. 367: die Leerzeilen der Mubraker Kraeuterfrau, `twnj` Z. 2122 und
// Z. 1078/1079. In den uebrigen Staedten steht vor "BITTE SEHR!" nur eine.
void TestHerbalist::test_mubrak_blank_lines_match_the_original() {
    for (Array expected : array_of<Array>({array({"mubrak"_s, 2}), array({"trisdic"_s, 1})})) {
        Ref<HerbalistConversation> trade = _conversation(to_string(expected[0]), _domick_character());
        _type(trade, "KRAE"_s);
        trade->handle_yes_no(true);
        trade->handle_item_letter("B"_s);
        assert_eq(_blanks_before_text(trade->handle_yes_no(true)), expected[1], "%s"_s % array({expected[0]}));
    }
    Ref<HerbalistConversation> domick = _conversation("mubrak"_s, _domick_character());
    _type(domick, "DOMI"_s);
    TypedArray<Ref<LocationDialogueStep>> offer = domick->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> blanks = offer.filter(lambda(
        this, [=, this](Ref<LocationDialogueStep> step) mutable -> bool { return step->kind == LocationDialogueStep::Kind::BLANK; }));
    assert_eq(blanks.size(), 1, "zwischen Hinweis und Preis steht keine Leerzeile"_s);
    assert_eq(_blanks_before_text(domick->handle_yes_no(true)), 2, "Z. 1079"_s);
}

Int TestHerbalist::_blanks_before_text(TypedArray<Ref<LocationDialogueStep>> steps) {
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            break;
        }
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        }
    }
    return blanks;
}

// Nr. 441: `GIFT DER NACHT` (Z. 1070) und `DOMICK` (Z. 1072) gibt es nur in
// Mubrak.
void TestHerbalist::test_only_the_mubrak_herbalist_completes_the_secret_words() {
    for (Array entry : array_of<Array>({array_of<String>({"GIFT"_s, " DER NACHT"_s}), array_of<String>({"DOMI"_s, "CK"_s})})) {
        assert_eq(_type(_conversation("muspel"_s, _character()), entry[0].to<String>())[0]->text, " "_s, entry[0].to<String>());
        assert_eq(_type(_conversation("mubrak"_s, _character()), entry[0].to<String>())[0]->text, entry[1], entry[0].to<String>());
    }
}

static const ClassBinder<TestHerbalist> binder_TestHerbalist("TestHerbalist", "res://tests/test_herbalist.gd", [](ClassInfo& c) {
    c.test("test_six_herbalists_exist_and_worthal_has_none", &TestHerbalist::test_six_herbalists_exist_and_worthal_has_none);
    c.test("test_fourth_slot_differs_per_city", &TestHerbalist::test_fourth_slot_differs_per_city);
    c.test("test_first_three_slots_are_identical_everywhere", &TestHerbalist::test_first_three_slots_are_identical_everywhere);
    c.test("test_pack_sizes_follow_the_original", &TestHerbalist::test_pack_sizes_follow_the_original);
    c.test("test_purchase_adds_the_pack_and_costs_one_gold", &TestHerbalist::test_purchase_adds_the_pack_and_costs_one_gold);
    c.test("test_purchase_in_damraskan_yields_zirbelkraut", &TestHerbalist::test_purchase_in_damraskan_yields_zirbelkraut);
    c.test("test_purchase_in_gaht_yields_totenblume", &TestHerbalist::test_purchase_in_gaht_yields_totenblume);
    c.test("test_quantity_is_capped_at_99_but_gold_is_still_spent", &TestHerbalist::test_quantity_is_capped_at_99_but_gold_is_still_spent);
    c.test("test_purchase_without_gold_changes_nothing", &TestHerbalist::test_purchase_without_gold_changes_nothing);
    c.test("test_unknown_slot_is_rejected", &TestHerbalist::test_unknown_slot_is_rejected);
    c.test("test_start_greets_and_asks_for_a_keyword", &TestHerbalist::test_start_greets_and_asks_for_a_keyword);
    c.test("test_krae_opens_the_magic_question", &TestHerbalist::test_krae_opens_the_magic_question);
    c.test("test_name_and_profession_come_from_the_shared_frame", &TestHerbalist::test_name_and_profession_come_from_the_shared_frame);
    c.test("test_health_answer_differs_per_city", &TestHerbalist::test_health_answer_differs_per_city);
    c.test("test_farewell_uses_the_female_narrator_line", &TestHerbalist::test_farewell_uses_the_female_narrator_line);
    c.test(
        "test_declining_the_magic_question_returns_to_the_prompt", &TestHerbalist::test_declining_the_magic_question_returns_to_the_prompt);
    c.test("test_not_magic_user_text_differs_in_muspel", &TestHerbalist::test_not_magic_user_text_differs_in_muspel);
    c.test("test_full_purchase_dialogue", &TestHerbalist::test_full_purchase_dialogue);
    c.test("test_pack_size_is_announced_for_the_first_three_slots", &TestHerbalist::test_pack_size_is_announced_for_the_first_three_slots);
    c.test("test_repeat_offer_buys_again", &TestHerbalist::test_repeat_offer_buys_again);
    c.test("test_declining_the_price_leaves_the_trade", &TestHerbalist::test_declining_the_price_leaves_the_trade);
    c.test("test_missing_gold_leaves_the_trade", &TestHerbalist::test_missing_gold_leaves_the_trade);
    c.test("test_invalid_item_letter_ends_the_purchase", &TestHerbalist::test_invalid_item_letter_ends_the_purchase);
    c.test("test_invalid_item_letter_echoes_a_blank", &TestHerbalist::test_invalid_item_letter_echoes_a_blank);
    c.test("test_gift_hint_only_in_mubrak", &TestHerbalist::test_gift_hint_only_in_mubrak);
    c.test("test_gift_hint_pauses_after_the_whisper_and_the_hush", &TestHerbalist::test_gift_hint_pauses_after_the_whisper_and_the_hush);
    c.test("test_domi_offers_the_mushroom_in_mubrak", &TestHerbalist::test_domi_offers_the_mushroom_in_mubrak);
    c.test("test_domi_is_unknown_to_the_other_herbalists", &TestHerbalist::test_domi_is_unknown_to_the_other_herbalists);
    c.test("test_declining_the_offer_returns_to_the_prompt", &TestHerbalist::test_declining_the_offer_returns_to_the_prompt);
    c.test("test_accepting_shows_the_hint_and_the_price", &TestHerbalist::test_accepting_shows_the_hint_and_the_price);
    c.test("test_declining_the_price_leaves_the_domick_trade", &TestHerbalist::test_declining_the_price_leaves_the_domick_trade);
    c.test("test_domick_without_enough_gold_changes_nothing", &TestHerbalist::test_domick_without_enough_gold_changes_nothing);
    c.test(
        "test_domick_purchase_costs_ten_gold_and_adds_four_portions",
        &TestHerbalist::test_domick_purchase_costs_ten_gold_and_adds_four_portions);
    c.test("test_domick_loop_repeats_hint_and_price_every_round", &TestHerbalist::test_domick_loop_repeats_hint_and_price_every_round);
    c.test(
        "test_domick_quantity_is_capped_at_99_but_gold_is_still_spent",
        &TestHerbalist::test_domick_quantity_is_capped_at_99_but_gold_is_still_spent);
    c.test("test_gift_der_nacht_has_no_other_source", &TestHerbalist::test_gift_der_nacht_has_no_other_source);
    c.test("test_mubrak_blank_lines_match_the_original", &TestHerbalist::test_mubrak_blank_lines_match_the_original);
    c.test(
        "test_only_the_mubrak_herbalist_completes_the_secret_words",
        &TestHerbalist::test_only_the_mubrak_herbalist_completes_the_secret_words);
});

}  // namespace ddd
