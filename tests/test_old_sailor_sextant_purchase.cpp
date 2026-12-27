// Uebersetzt aus tests/test_old_sailor_sextant_purchase.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/old_sailors/old_sailor_catalog.h"
#include "game/old_sailors/old_sailor_conversation.h"
#include "game/old_sailors/old_sailor_data.h"
#include "game/old_sailors/sextant_purchase_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/world_flag_catalog.h"
#include "game/world/world_position_reading.h"

namespace ddd {

// Der Alte Seebaer in Thorwal: Bierrunde und Sextantenkauf
// (ddd.twne.prg Z. 1100-1132, Analyse in
// docs/old_sailor_sextant_purchase_analysis.md).
//
// Schwerpunkte: das invertierte Gate (Z. 1118), die Kette aus ZWEI
// Kaufvorgaengen und der charismaabhaengige Preis. Ohne diesen Dialog ist
// das Sextantenflag im Spiel nicht erreichbar und Taste `P` auf der
// Weltkarte tot.
class TestOldSailorSextantPurchase : public McpTestSuite {
    DDD_CLASS(TestOldSailorSextantPurchase, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int gold = 1000, Int charisma = 12);
    Ref<GameFlagState> _flags();
    Ref<OldSailorConversation> _conversation(Ref<CharacterData> character, Ref<GameFlagState> flag_state);
    void _through_beer(Ref<OldSailorConversation> conversation);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    TypedArray<Int> _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_only_thorwal_has_an_old_sailor();
    void test_npc_binding_is_exact();
    void test_city_data_makes_the_sailor_reachable();
    void test_sextant_price_follows_charisma();
    void test_beer_costs_two_gold();
    void test_opening_shows_intro_page_break_and_first_gate();
    void test_declining_sea_travel_ends_the_branch();
    void test_line_1115_matches_the_carpenter_rule_that_jumps_to_it();
    void test_navigation_gate_is_inverted();
    void test_admitting_inexperience_leads_to_the_beer();
    void test_refusing_the_beer_is_stinginess();
    void test_beer_uses_the_generic_payment_routine();
    void test_beer_leads_into_the_sextant_offer();
    void test_offer_continues_in_the_same_printed_line();
    void test_successful_purchase_grants_the_sextant();
    void test_purchase_unlocks_the_world_map_position_reading();
    void test_declining_the_offer_costs_only_the_beer();
    void test_declining_the_price_costs_only_the_beer();
    void test_insufficient_gold_leaves_everything_unchanged();
    void test_beer_is_paid_even_without_gold_for_the_sextant();
    void test_no_gold_for_the_beer_blocks_the_whole_chain();
    void test_second_beer_is_wasted_when_the_sextant_is_already_owned();
    void test_flavour_keywords_follow_the_original();
    void test_unknown_keyword_falls_back();
    void test_farewell_closes_the_conversation();
    void test_insult_keeps_the_conversation_open();
    void test_enter_on_empty_buffer_says_goodbye();
    void test_gates_ignore_input_in_the_wrong_mode();
    Int _blanks_before_first_line(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_two_blank_lines_after_paying_for_beer_and_sextant();
    void test_every_answer_is_followed_by_one_blank_line();
};

String TestOldSailorSextantPurchase::suite_name() {
    return "old_sailor_sextant_purchase"_s;
}

Ref<CharacterData> TestOldSailorSextantPurchase::_character(Int gold, Int charisma) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->gold = gold;
    character->charisma = charisma;
    return character;
}

Ref<GameFlagState> TestOldSailorSextantPurchase::_flags() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    return flag_state;
}

Ref<OldSailorConversation> TestOldSailorSextantPurchase::_conversation(Ref<CharacterData> character, Ref<GameFlagState> flag_state) {
    Ref<OldSailorConversation> conversation = make<OldSailorConversation>();
    conversation->character_override = character;
    conversation->flag_state_override = flag_state;
    conversation->start(OldSailorCatalog::get_by_id("worthal_kaptn_hook"_s));
    return conversation;
}

// Fuehrt das Gespraech bis unmittelbar vor die gefragte Antwort:
// SEEM -> J (zur See) -> N (kein Koenner) -> J (Bier) -> J (bezahlen).
void TestOldSailorSextantPurchase::_through_beer(Ref<OldSailorConversation> conversation) {
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(false);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
}

TypedArray<String> TestOldSailorSextantPurchase::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

TypedArray<Int> TestOldSailorSextantPurchase::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<Int> out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

// --- Katalog und Stadtbindung ---

void TestOldSailorSextantPurchase::test_only_thorwal_has_an_old_sailor() {
    // Z. 411: `N$="SEEM"` kommt im ganzen Original genau einmal vor.
    TypedArray<Ref<OldSailorData>> all = OldSailorCatalog::build();
    assert_eq(all.size(), 1);
    assert_eq(all[0]->city_id, "worthal"_s);
    assert_eq(all[0]->npc_id, "worthal_old_sailor_01"_s);
    assert_eq(all[0]->display_name, "KÄPT'N HOOK"_s);
    assert_eq(all[0]->keyword, "SEEM"_s);
}

void TestOldSailorSextantPurchase::test_npc_binding_is_exact() {
    assert_true(OldSailorCatalog::get_for_npc("worthal"_s, "worthal_old_sailor_01"_s) != nullptr);
    // H=6 gibt es in jeder Stadt, meint dort aber eine andere Rolle (Z. 806).
    assert_true(OldSailorCatalog::get_for_npc("gaht"_s, "gaht_old_sailor_01"_s) == nullptr);
    assert_true(OldSailorCatalog::get_for_npc("worthal"_s, "worthal_carpenter_01"_s) == nullptr);
}

void TestOldSailorSextantPurchase::test_city_data_makes_the_sailor_reachable() {
    // Ohne diese beiden Felder waere der Dialog im Spiel nicht erreichbar,
    // obwohl Katalog und Klasse existieren (dieselbe Falle wie beim
    // Schiffskauf, siehe docs/ship_purchase_implementation.md Abschnitt 3.3).
    Ref<FileAccess> file = FileAccess::open("res://data/cities/worthal.json"_s, FileAccess::READ);
    assert_true(file != nullptr);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    assert_eq(typeof_(parsed), TYPE_DICTIONARY);
    bool found = false;
    for (Variant spawn : each<Variant>(parsed.to<Dictionary>().get("npc_spawns"_s, Array()))) {
        if (to_string(spawn.to<Dictionary>().get("npc_id"_s, ""_s)) != "worthal_old_sailor_01"_s) {
            continue;
        }
        found = true;
        assert_eq(to_string(spawn.to<Dictionary>().get("old_sailor_id"_s, ""_s)), "worthal_kaptn_hook"_s);
        assert_true(truthy(spawn.to<Dictionary>().get("interaction_supported"_s, false)));
        assert_eq(to_int(spawn.to<Dictionary>().get("local_position"_s, Dictionary()).to<Dictionary>().get("x"_s, -1)), 6);
        assert_eq(to_int(spawn.to<Dictionary>().get("local_position"_s, Dictionary()).to<Dictionary>().get("y"_s, -1)), 20);
    }
    assert_true(found, "worthal_old_sailor_01 fehlt in den Stadtdaten"_s);
}

// --- Preis (Z. 1131) ---

void TestOldSailorSextantPurchase::test_sextant_price_follows_charisma() {
    // `Z=420-CHR*10`.
    assert_eq(SextantPurchaseService::sextant_price(_character(0, 12)), 300);
    assert_eq(SextantPurchaseService::sextant_price(_character(0, 1)), 410);
    assert_eq(SextantPurchaseService::sextant_price(_character(0, 18)), 240);
}

void TestOldSailorSextantPurchase::test_beer_costs_two_gold() {
    assert_eq(OldSailorCatalog::beer_price_gold(), 2);
}

// --- Der Gespraechsablauf ---

void TestOldSailorSextantPurchase::test_opening_shows_intro_page_break_and_first_gate() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_letter("M"_s);
    TypedArray<String> texts = _texts(steps);
    // Z. 1100: die Wortergaenzung macht aus SEEM ein SEEMANN.
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[0]->text, "ANN"_s);
    assert_true(texts.has("DER SEEMANN"_s), "Sprecherkopfzeile aus Z. 806 fehlt"_s);
    assert_true(texts.has("\"FRÜHER WAR ICH"_s));
    assert_true(texts.has("GESETZT."_s));
    // Z. 1112 `GOSUB960`: der Seitenumbruch steht VOR der ersten Frage.
    TypedArray<Int> kinds = _kinds(steps);
    Int wait_index = kinds.find(LocationDialogueStep::Kind::WAIT);
    Int ask_index = kinds.find(LocationDialogueStep::Kind::ASK);
    assert_true(wait_index >= 0, "GOSUB960 fehlt"_s);
    assert_true(ask_index > wait_index, "Die J/N-Frage muss nach dem Seitenumbruch kommen"_s);
    assert_true(texts.has("FAHREN?"_s));
    assert_eq(conversation->mode, OldSailorConversation::Mode::SEA_TRAVEL_CONFIRM);
}

void TestOldSailorSextantPurchase::test_declining_sea_travel_ends_the_branch() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(false));
    String geschlossen = "ZU HAUSE."_s + LocationDialogueStep::QUOTE_GLYPH;
    assert_eq(texts, array_of<String>({"EIN SCHIFF IST"_s, "DAS BESTE"_s, geschlossen}));
    assert_eq(conversation->mode, OldSailorConversation::Mode::KEYWORD_INPUT);
}

// **Zwei Wege durch DIESELBEN Originalzeilen muessen dasselbe Bild
// ergeben.** `twne` Z. 1115 schliesst die Rede im Original nicht (einer der
// Bloecke aus Abweichung Nr. 59/146), und der Port glaettet das seit dem
// 2026-08-14. Diese Klasse hat die Glaettung bis zum 2026-09-03 NICHT
// mitgemacht -- waehrend die drei `worthal_carpenter_*`-Regeln, die ueber
// Z. 1174 (`IFU$="N"GOTO1114`) auf genau dieselben Zeilen springen, sie
// sehr wohl schlossen.
//
// Der Test vergleicht deshalb nicht gegen eine Konstante, sondern gegen die
// ANDERE Umsetzung: wer eine der beiden Seiten dreht, faellt hier auf --
// egal in welche Richtung die Entscheidung spaeter ausfaellt (Nr. 214.8.4).
void TestOldSailorSextantPurchase::test_line_1115_matches_the_carpenter_rule_that_jumps_to_it() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(false));
    assert_eq(texts.size(), 3);
    Ref<FileAccess> file = FileAccess::open("res://data/quests/dialogue_rules.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed));
    Array aus_den_daten;
    for (Variant rule : parsed.to<Dictionary>().get("dialogue_rules"_s, Array()).to<Array>()) {
        Dictionary entry = rule.to<Dictionary>();
        if (to_string(entry.get("dialogue_rule_id"_s, ""_s)) != "worthal_carpenter_01_schi_purchase"_s) {
            continue;
        }
        Array gates = entry.get("confirm_gates"_s, Array()).to<Array>();
        aus_den_daten = gates[0].to<Dictionary>().get("decline_messages"_s, Array()).to<Array>();
    }
    assert_eq(aus_den_daten.size(), 3, "die SCHI-Regel fehlt oder hat sich geaendert"_s);
    // Die Daten tragen den ROHEN Originaltext; das Anfuehrungszeichen setzt
    // in beiden Wegen erst die Ausgabe. Verglichen wird deshalb der Text
    // ohne Zitatzeichen -- und danach, dass BEIDE Wege es setzen.
    for (Int index = 0; index < 3; ++index) {
        assert_eq(
            texts[index].trim_suffix(LocationDialogueStep::QUOTE_GLYPH), to_string(aus_den_daten[index]),
            "Zeile %d weicht von der SCHI-Regel ab"_s % index);
    }
    assert_true(texts[2].ends_with(LocationDialogueStep::QUOTE_GLYPH), "der Port schliesst nach Nr. 59 immer -- auch hier"_s);
}

void TestOldSailorSextantPurchase::test_navigation_gate_is_inverted() {
    // Z. 1118-1119: ausgerechnet "J" beendet hier den Zweig.
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    assert_eq(conversation->mode, OldSailorConversation::Mode::NAVIGATION_CONFIRM);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(true));
    assert_eq(texts, array_of<String>({"DANN IST ES"_s, "JA GUT.\""_s}));
    assert_eq(conversation->mode, OldSailorConversation::Mode::KEYWORD_INPUT);
}

void TestOldSailorSextantPurchase::test_admitting_inexperience_leads_to_the_beer() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(false));
    assert_eq(texts, array_of<String>({"NAJA, ALS"_s, "ANFÄNGER..."_s, "GIBST DU MIR"_s, "'N BIER AUS?"_s}));
    assert_eq(conversation->mode, OldSailorConversation::Mode::BEER_CONFIRM);
}

void TestOldSailorSextantPurchase::test_refusing_the_beer_is_stinginess() {
    Ref<CharacterData> character = _character();
    Ref<OldSailorConversation> conversation = _conversation(character, _flags());
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(false);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(false));
    assert_eq(texts, array_of<String>({"GEIZHALS!\""_s}));
    assert_eq(character->gold, 1000, "Die Ablehnung darf kein Gold kosten"_s);
}

void TestOldSailorSextantPurchase::test_beer_uses_the_generic_payment_routine() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(false);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(true));
    // Z. 9000: `PRINT"ABER"Z"GOLD-"` setzt vor und hinter die Zahl je ein
    // Leerzeichen.
    assert_eq(texts, array_of<String>({"DAS KOSTET DICH"_s, "ABER 2 GOLD-"_s, "STÜCKE. WILLST"_s, "DU BEZAHLEN?"_s}));
    assert_eq(conversation->mode, OldSailorConversation::Mode::BEER_PAYMENT_CONFIRM);
}

void TestOldSailorSextantPurchase::test_beer_leads_into_the_sextant_offer() {
    Ref<CharacterData> character = _character();
    Ref<OldSailorConversation> conversation = _conversation(character, _flags());
    _through_beer(conversation);
    assert_eq(character->gold, 998);
    assert_eq(conversation->mode, OldSailorConversation::Mode::SEXTANT_INTEREST_CONFIRM);
}

void TestOldSailorSextantPurchase::test_offer_continues_in_the_same_printed_line() {
    // Z. 1123 endet mit `PRINT"GUT.";` ohne Zeilenumbruch, Z. 1125 setzt in
    // derselben Bildschirmzeile fort.
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(false);
    conversation->handle_yes_no(true);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(true));
    assert_true(texts.has("GUT. ICH HÄTTE"_s), "Z. 1125 haengt an Z. 1123 an"_s);
    assert_false(texts.has("GUT."_s), "\"GUT.\" darf keine eigene Zeile sein"_s);
    assert_true(texts.has("SEXTANTEN ZUR"_s));
    assert_true(texts.has("DU INTERESSE? "_s));
}

void TestOldSailorSextantPurchase::test_successful_purchase_grants_the_sextant() {
    Ref<CharacterData> character = _character(1000, 12);
    Ref<GameFlagState> flags = _flags();
    Ref<OldSailorConversation> conversation = _conversation(character, flags);
    _through_beer(conversation);
    conversation->handle_yes_no(true);
    assert_eq(conversation->mode, OldSailorConversation::Mode::SEXTANT_PAYMENT_CONFIRM);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(true));
    assert_eq(texts, array_of<String>({"DANKE SEHR. "_s, "HIER HAST DU"_s, "IHN.\""_s}));
    // 1000 − 2 (Bier) − 300 (Sextant bei Charisma 12).
    assert_eq(character->gold, 698);
    assert_true(SextantPurchaseService::has_sextant(flags));
    assert_eq(conversation->mode, OldSailorConversation::Mode::KEYWORD_INPUT);
}

void TestOldSailorSextantPurchase::test_purchase_unlocks_the_world_map_position_reading() {
    // Der eigentliche Zweck: Taste `P` liest dasselbe Flag.
    Ref<GameFlagState> flags = _flags();
    assert_false(WorldPositionReading::has_sextant(flags));
    Ref<OldSailorConversation> conversation = _conversation(_character(), flags);
    _through_beer(conversation);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    assert_true(WorldPositionReading::has_sextant(flags));
}

void TestOldSailorSextantPurchase::test_declining_the_offer_costs_only_the_beer() {
    Ref<CharacterData> character = _character();
    Ref<GameFlagState> flags = _flags();
    Ref<OldSailorConversation> conversation = _conversation(character, flags);
    _through_beer(conversation);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(false));
    assert_eq(texts, array_of<String>({"DANN NICHT.\""_s}));
    assert_eq(character->gold, 998);
    assert_false(SextantPurchaseService::has_sextant(flags));
}

void TestOldSailorSextantPurchase::test_declining_the_price_costs_only_the_beer() {
    Ref<CharacterData> character = _character();
    Ref<GameFlagState> flags = _flags();
    Ref<OldSailorConversation> conversation = _conversation(character, flags);
    _through_beer(conversation);
    conversation->handle_yes_no(true);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(false));
    assert_eq(texts, array_of<String>({"NA, DANN NICHT.\""_s}));
    assert_eq(character->gold, 998);
    assert_false(SextantPurchaseService::has_sextant(flags));
}

void TestOldSailorSextantPurchase::test_insufficient_gold_leaves_everything_unchanged() {
    // Z. 9003 springt vor dem Abzug zurueck.
    Ref<CharacterData> character = _character(100, 12);
    Ref<GameFlagState> flags = _flags();
    Ref<OldSailorConversation> conversation = _conversation(character, flags);
    _through_beer(conversation);
    assert_eq(character->gold, 98);
    conversation->handle_yes_no(true);
    TypedArray<String> texts = _texts(conversation->handle_yes_no(true));
    assert_eq(texts, array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!\""_s}));
    assert_eq(character->gold, 98, "Bei zu wenig Gold darf nichts abgezogen werden"_s);
    assert_false(SextantPurchaseService::has_sextant(flags));
}

void TestOldSailorSextantPurchase::test_beer_is_paid_even_without_gold_for_the_sextant() {
    Ref<CharacterData> character = _character(2, 12);
    Ref<OldSailorConversation> conversation = _conversation(character, _flags());
    _through_beer(conversation);
    assert_eq(character->gold, 0);
    assert_eq(
        conversation->mode, OldSailorConversation::Mode::SEXTANT_INTEREST_CONFIRM,
        "Das Angebot kommt auch dann, wenn das Gold nicht reicht"_s);
}

void TestOldSailorSextantPurchase::test_no_gold_for_the_beer_blocks_the_whole_chain() {
    Ref<CharacterData> character = _character(1, 12);
    Ref<OldSailorConversation> conversation = _conversation(character, _flags());
    _through_beer(conversation);
    assert_eq(character->gold, 1);
    assert_eq(conversation->mode, OldSailorConversation::Mode::KEYWORD_INPUT);
}

void TestOldSailorSextantPurchase::test_second_beer_is_wasted_when_the_sextant_is_already_owned() {
    // Z. 1124: die Flagpruefung steht NACH dem Goldabzug.
    Ref<CharacterData> character = _character(1000, 12);
    Ref<GameFlagState> flags = _flags();
    Ref<OldSailorConversation> conversation = _conversation(character, flags);
    _through_beer(conversation);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    assert_eq(character->gold, 698);
    Ref<OldSailorConversation> second = _conversation(character, flags);
    _through_beer(second);
    assert_eq(character->gold, 696, "Das zweite Bier ist trotzdem bezahlt"_s);
    assert_eq(second->mode, OldSailorConversation::Mode::KEYWORD_INPUT, "Ohne neues Angebot endet der Zweig nach dem Dank"_s);
    assert_true(SextantPurchaseService::has_sextant(flags));
}

// --- Der gemeinsame Rahmen ---

void TestOldSailorSextantPurchase::test_flavour_keywords_follow_the_original() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    Dictionary expectations = dict({// Nr. 180: `twne` Z. 820 `PRINT"ICH BIN ";` -- das Leerzeichen steht
                                    // vor dem `SYS5681` der Z. 825 und gehoert auf die erste Zeile.

                                    {"NAME"_s, array({"\"ICH BIN "_s, "KÄPT'N HOOK.\""_s})},
                                    {"BERU"_s, array({"\"ICH BIN EIN"_s, "SEEMANN.\""_s})},
                                    {"GESU"_s, array({"\"ICH BIN ETWAS"_s, "ANGETRUNKEN.\""_s})},
                                    {"GOLD"_s, array({"\"JA, GOLD HÄTTE"_s, "ICH AUCH GERN!\""_s})}});
    for (Variant keyword : expectations.keys()) {
        TypedArray<Ref<LocationDialogueStep>> steps;
        for (Int index = 0; index < 4; ++index) {
            steps = conversation->handle_letter(to_string(keyword)[index]);
        }
        TypedArray<String> texts = _texts(steps);
        texts.erase("DER SEEMANN"_s);
        texts.erase("SAGT:"_s);
        assert_eq(texts, expectations[keyword].to<TypedArray<String>>(), "Antwort auf %s"_s % keyword);
    }
}

void TestOldSailorSextantPurchase::test_unknown_keyword_falls_back() {
    // Z. 440-441.
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : array_of<String>({"X"_s, "Y"_s, "Z"_s, "Q"_s})) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("\"DAZU KANN"_s));
    assert_true(texts.has("SAGEN.\""_s));
    assert_eq(conversation->mode, OldSailorConversation::Mode::KEYWORD_INPUT);
}

void TestOldSailorSextantPurchase::test_farewell_closes_the_conversation() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : array_of<String>({"W"_s, "I"_s, "E"_s, "D"_s})) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("\"GUTE REISE.\""_s), "Z. 884"_s);
    assert_true(texts.has("ER WENDET SICH"_s), "Z. 897 -- H=6 liegt unter 14"_s);
    assert_false(conversation->is_active());
}

void TestOldSailorSextantPurchase::test_insult_keeps_the_conversation_open() {
    // Z. 449 endet mit GOTO400, nicht mit dem Abschied.
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : array_of<String>({"F"_s, "I"_s, "C"_s, "K"_s})) {
        steps = conversation->handle_letter(letter);
    }
    TypedArray<String> texts = _texts(steps);
    assert_true(texts.has("\"DU BIST EIN"_s));
    assert_true(conversation->is_active());
    assert_eq(conversation->mode, OldSailorConversation::Mode::KEYWORD_INPUT);
}

void TestOldSailorSextantPurchase::test_enter_on_empty_buffer_says_goodbye() {
    // Z. 910.
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_enter();
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND);
    assert_eq(steps[0]->text, "WIED"_s);
    assert_false(conversation->is_active());
}

void TestOldSailorSextantPurchase::test_gates_ignore_input_in_the_wrong_mode() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    // Im Schluesselwortmodus gibt es keine J/N-Frage.
    assert_eq(conversation->handle_yes_no(true).size(), 0);
    // Waehrend eines Gates werden keine Buchstaben angenommen.
    for (String letter : array_of<String>({"S"_s, "E"_s, "E"_s, "M"_s})) {
        conversation->handle_letter(letter);
    }
    assert_eq(conversation->handle_letter("X"_s).size(), 0);
}

// Nr. 313: `twne` Z. 1123 und 1131 setzen nach `GOSUB9000` ein eigenes
// `SYS5681` -- zwei Leerzeilen nach dem `J`, wie beim Heiler (am
// G64-Original gemessen) und beim Schiffskauf derselben Stadt.
Int TestOldSailorSextantPurchase::_blanks_before_first_line(TypedArray<Ref<LocationDialogueStep>> steps) {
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

void TestOldSailorSextantPurchase::test_two_blank_lines_after_paying_for_beer_and_sextant() {
    Ref<OldSailorConversation> conversation = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flags();
        return _conversation(part1, part2);
    }();
    conversation->handle_letter("S"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("E"_s);
    conversation->handle_letter("M"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(false);
    conversation->handle_yes_no(true);
    assert_eq(_blanks_before_first_line(conversation->handle_yes_no(true)), 2, "nach dem Bier"_s);
    conversation->handle_yes_no(true);
    assert_eq(_blanks_before_first_line(conversation->handle_yes_no(true)), 2, "nach dem Sextanten"_s);
}

// Nr. 364: jede J/N-Antwort kehrt ueber Z. 999 mit einer Leerzeile zurueck.
void TestOldSailorSextantPurchase::test_every_answer_is_followed_by_one_blank_line() {
    for (TypedArray<bool> answers : array_of<TypedArray<bool>>(
             {array_of<bool>({false}), array_of<bool>({true}), array_of<bool>({true, true}), array_of<bool>({true, false}),
              array_of<bool>({true, false, false}), array_of<bool>({true, false, true})})) {
        Ref<OldSailorConversation> conversation = [&] {
            const Ref<CharacterData> part1 = _character();
            const Ref<GameFlagState> part2 = _flags();
            return _conversation(part1, part2);
        }();
        for (String letter : "SEEM"_s) {
            conversation->handle_letter(letter);
        }
        TypedArray<Ref<LocationDialogueStep>> steps;
        for (bool answer : answers) {
            steps = conversation->handle_yes_no(answer);
        }
        assert_eq(_blanks_before_first_line(steps), 1, "nach %s"_s % array({answers}));
    }
}

static const ClassBinder<TestOldSailorSextantPurchase> binder_TestOldSailorSextantPurchase(
    "TestOldSailorSextantPurchase", "res://tests/test_old_sailor_sextant_purchase.gd", [](ClassInfo& c) {
        c.test("test_only_thorwal_has_an_old_sailor", &TestOldSailorSextantPurchase::test_only_thorwal_has_an_old_sailor);
        c.test("test_npc_binding_is_exact", &TestOldSailorSextantPurchase::test_npc_binding_is_exact);
        c.test("test_city_data_makes_the_sailor_reachable", &TestOldSailorSextantPurchase::test_city_data_makes_the_sailor_reachable);
        c.test("test_sextant_price_follows_charisma", &TestOldSailorSextantPurchase::test_sextant_price_follows_charisma);
        c.test("test_beer_costs_two_gold", &TestOldSailorSextantPurchase::test_beer_costs_two_gold);
        c.test(
            "test_opening_shows_intro_page_break_and_first_gate",
            &TestOldSailorSextantPurchase::test_opening_shows_intro_page_break_and_first_gate);
        c.test("test_declining_sea_travel_ends_the_branch", &TestOldSailorSextantPurchase::test_declining_sea_travel_ends_the_branch);
        c.test(
            "test_line_1115_matches_the_carpenter_rule_that_jumps_to_it",
            &TestOldSailorSextantPurchase::test_line_1115_matches_the_carpenter_rule_that_jumps_to_it);
        c.test("test_navigation_gate_is_inverted", &TestOldSailorSextantPurchase::test_navigation_gate_is_inverted);
        c.test(
            "test_admitting_inexperience_leads_to_the_beer", &TestOldSailorSextantPurchase::test_admitting_inexperience_leads_to_the_beer);
        c.test("test_refusing_the_beer_is_stinginess", &TestOldSailorSextantPurchase::test_refusing_the_beer_is_stinginess);
        c.test("test_beer_uses_the_generic_payment_routine", &TestOldSailorSextantPurchase::test_beer_uses_the_generic_payment_routine);
        c.test("test_beer_leads_into_the_sextant_offer", &TestOldSailorSextantPurchase::test_beer_leads_into_the_sextant_offer);
        c.test(
            "test_offer_continues_in_the_same_printed_line", &TestOldSailorSextantPurchase::test_offer_continues_in_the_same_printed_line);
        c.test("test_successful_purchase_grants_the_sextant", &TestOldSailorSextantPurchase::test_successful_purchase_grants_the_sextant);
        c.test(
            "test_purchase_unlocks_the_world_map_position_reading",
            &TestOldSailorSextantPurchase::test_purchase_unlocks_the_world_map_position_reading);
        c.test("test_declining_the_offer_costs_only_the_beer", &TestOldSailorSextantPurchase::test_declining_the_offer_costs_only_the_beer);
        c.test("test_declining_the_price_costs_only_the_beer", &TestOldSailorSextantPurchase::test_declining_the_price_costs_only_the_beer);
        c.test(
            "test_insufficient_gold_leaves_everything_unchanged",
            &TestOldSailorSextantPurchase::test_insufficient_gold_leaves_everything_unchanged);
        c.test(
            "test_beer_is_paid_even_without_gold_for_the_sextant",
            &TestOldSailorSextantPurchase::test_beer_is_paid_even_without_gold_for_the_sextant);
        c.test(
            "test_no_gold_for_the_beer_blocks_the_whole_chain",
            &TestOldSailorSextantPurchase::test_no_gold_for_the_beer_blocks_the_whole_chain);
        c.test(
            "test_second_beer_is_wasted_when_the_sextant_is_already_owned",
            &TestOldSailorSextantPurchase::test_second_beer_is_wasted_when_the_sextant_is_already_owned);
        c.test("test_flavour_keywords_follow_the_original", &TestOldSailorSextantPurchase::test_flavour_keywords_follow_the_original);
        c.test("test_unknown_keyword_falls_back", &TestOldSailorSextantPurchase::test_unknown_keyword_falls_back);
        c.test("test_farewell_closes_the_conversation", &TestOldSailorSextantPurchase::test_farewell_closes_the_conversation);
        c.test("test_insult_keeps_the_conversation_open", &TestOldSailorSextantPurchase::test_insult_keeps_the_conversation_open);
        c.test("test_enter_on_empty_buffer_says_goodbye", &TestOldSailorSextantPurchase::test_enter_on_empty_buffer_says_goodbye);
        c.test("test_gates_ignore_input_in_the_wrong_mode", &TestOldSailorSextantPurchase::test_gates_ignore_input_in_the_wrong_mode);
        c.test(
            "test_two_blank_lines_after_paying_for_beer_and_sextant",
            &TestOldSailorSextantPurchase::test_two_blank_lines_after_paying_for_beer_and_sextant);
        c.test(
            "test_every_answer_is_followed_by_one_blank_line",
            &TestOldSailorSextantPurchase::test_every_answer_is_followed_by_one_blank_line);
    });

}  // namespace ddd
