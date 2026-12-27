// Uebersetzt aus tests/test_mount_purchase_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"
#include "game/world/travel_state.h"

namespace ddd {

// Die beiden Reittierkaeufe beim Stallburschen: Pferd in Ackbah
// (`ddd.twng.prg` Z. 422, 1200-1222, 6015) und Einhorn in Gaht
// (`ddd.twnf.prg` Z. 422, 1200-1222, 6015). Derselbe Block, andere
// Konstanten -- siehe docs/horse_purchase_analysis.md.
//
// Vier Faehigkeiten des Regelschemas entstanden dafuer neu:
// `requires_attribute` (Z. 1208 `IFGE<9`), die charismaabhaengige
// Preisformel in `cost` samt `{gold}`-Platzhalter (Z. 1220 `Z=320-CH*10`),
// `ends_conversation` (Z. 1222 `GOTO897` statt `GOTO400`) und
// `move_player_to` (Z. 1222 `X=29:Y=36`, die SPIELERposition).
//
// Beritten macht der Kauf niemanden. Das tut erst der zweite Stadtausgang
// (Z. 6015), zu dem die Versetzung den Kaeufer stellt.
class TestMountPurchaseConversation : public McpTestSuite {
    DDD_CLASS(TestMountPurchaseConversation, McpTestSuite)
public:
    static constexpr Int HORSE_SLOT = TravelState::Mode::HORSE;
    static constexpr Int UNICORN_SLOT = TravelState::Mode::MOUNT;
    inline static const String ACKBAH_STABLEHAND = "ackbah_stablehand_01"_s;
    inline static const String GAHT_STABLEHAND = "gaht_stablehand_01"_s;

    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000, Int dexterity = 12, Int charisma = 12);
    Ref<NpcKeywordConversation> _conversation(Ref<GameStateData> state, String npc_id, String location_id);
    Ref<NpcKeywordConversation> _ackbah(Ref<GameStateData> state);
    Ref<NpcKeywordConversation> _gaht(Ref<GameStateData> state);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    String _joined(TypedArray<Ref<LocationDialogueStep>> steps);
    bool _has_kind(TypedArray<Ref<LocationDialogueStep>> steps, Int kind);
    TypedArray<Ref<LocationDialogueStep>> _type_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    void test_pfer_offers_the_horse();
    void test_declining_the_offer_changes_nothing_and_keeps_talking();
    void test_dexterity_below_nine_blocks_the_horse();
    void test_dexterity_of_exactly_nine_passes();
    void test_horse_price_follows_charisma();
    void test_declining_the_price_changes_nothing();
    void test_buying_without_enough_gold_is_blocked();
    void test_buying_the_horse_ends_the_conversation_and_moves_the_player();
    void test_only_the_successful_purchase_moves_the_player();
    void test_gaht_sells_the_unicorn_with_its_own_constants();
    void test_gaht_needs_more_dexterity_than_ackbah();
    void test_gaht_unicorn_is_only_offered_on_foot();
    void test_ackbah_horse_has_no_travel_mode_condition();
    void test_both_stablehands_are_talkable_and_have_a_rule();
    void test_stable_exits_carry_the_travel_mode();
    void test_the_purchase_target_is_a_dead_end_in_front_of_the_stable_exit();
};

String TestMountPurchaseConversation::suite_name() {
    return "mount_purchase_conversation"_s;
}

Ref<GameStateData> TestMountPurchaseConversation::_state(Int gold, Int dexterity, Int charisma) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    state->character->dexterity = dexterity;
    state->character->charisma = charisma;
    return state;
}

Ref<NpcKeywordConversation> TestMountPurchaseConversation::_conversation(Ref<GameStateData> state, String npc_id, String location_id) {
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(npc_id, location_id, "Stallbursche"_s, state->character, state);
    conversation->start();
    return conversation;
}

Ref<NpcKeywordConversation> TestMountPurchaseConversation::_ackbah(Ref<GameStateData> state) {
    return _conversation(state, ACKBAH_STABLEHAND, "ackbah"_s);
}

Ref<NpcKeywordConversation> TestMountPurchaseConversation::_gaht(Ref<GameStateData> state) {
    return _conversation(state, GAHT_STABLEHAND, "gaht"_s);
}

TypedArray<String> TestMountPurchaseConversation::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

String TestMountPurchaseConversation::_joined(TypedArray<Ref<LocationDialogueStep>> steps) {
    return " "_s.join(PackedStringArray(_texts(steps)));
}

bool TestMountPurchaseConversation::_has_kind(TypedArray<Ref<LocationDialogueStep>> steps, Int kind) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == kind) {
            return true;
        }
    }
    return false;
}

TypedArray<Ref<LocationDialogueStep>> TestMountPurchaseConversation::_type_keyword(
    Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

// Z. 1200-1206: das Angebot ist die erste Reaktion auf PFERD.
void TestMountPurchaseConversation::test_pfer_offers_the_horse() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    String lines = _joined(_type_keyword(conversation, "PFER"_s));
    assert_contains(lines, "JA, WIR WÜSTEN-"_s);
    assert_contains(lines, "HERRLICHEN TIERE"_s);
    assert_contains(lines, "ERWERBEN?"_s);
    assert_eq(state->character->gold, 1000, "Vor der Bestaetigung darf nichts abgebucht werden"_s);
}

// Z. 1206 `IFU$="N"THENPRINT"SCHADE.%":GOTO400` -- zurueck zum Prompt,
// das Gespraech laeuft weiter.
void TestMountPurchaseConversation::test_declining_the_offer_changes_nothing_and_keeps_talking() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    _type_keyword(conversation, "PFER"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_contains(_joined(steps), "SCHADE."_s);
    assert_true(_has_kind(steps, LocationDialogueStep::Kind::PROMPT), "GOTO400 fuehrt zurueck zum Schluesselwort-Prompt"_s);
    assert_true(conversation->is_active);
    assert_eq(state->character->gold, 1000);
    assert_false(state->travel_state->owns_vehicle(HORSE_SLOT));
}

// Z. 1208/1210 `IFGE<9`: die Sperre greift NACH der J/N-Frage und VOR der
// Bezahlung -- der Preis wird gar nicht erst genannt.
void TestMountPurchaseConversation::test_dexterity_below_nine_blocks_the_horse() {
    Ref<GameStateData> state = _state(1000, 8);
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    _type_keyword(conversation, "PFER"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    String lines = _joined(steps);
    assert_contains(lines, "DU BIST ABER ZU"_s);
    assert_contains(lines, "SIE ZU REITEN."_s);
    assert_contains(lines, "UNGESCHICKT, UM"_s);
    assert_eq(lines.find("GOLD-"_s), -1, "Wer zu ungeschickt ist, erfaehrt den Preis nicht"_s);
    assert_true(_has_kind(steps, LocationDialogueStep::Kind::PROMPT), "Z. 1210 endet auf GOTO400"_s);
    assert_true(conversation->is_active);
    assert_eq(state->character->gold, 1000);
    assert_false(state->travel_state->owns_vehicle(HORSE_SLOT));
}

// Z. 1208: GE=9 ist der erste erlaubte Wert, die Sperre ist `<9`.
void TestMountPurchaseConversation::test_dexterity_of_exactly_nine_passes() {
    Ref<GameStateData> state = _state(1000, 9);
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    _type_keyword(conversation, "PFER"_s);
    assert_contains(_joined(conversation->handle_yes_no(true)), "GOLD-"_s);
}

// Z. 1220 `Z=320-CH*10`: der Preis haengt am Charisma und muss deshalb zur
// Laufzeit in die Zeile aus Z. 9000 eingesetzt werden.
void TestMountPurchaseConversation::test_horse_price_follows_charisma() {
    for (TypedArray<Int> charisma_and_price :
         array_of<TypedArray<Int>>({array_of<Int>({18, 140}), array_of<Int>({12, 200}), array_of<Int>({8, 240})})) {
        Int charisma = charisma_and_price[0];
        Int price = charisma_and_price[1];
        Ref<GameStateData> state = _state(1000, 12, charisma);
        Ref<NpcKeywordConversation> conversation = _ackbah(state);
        _type_keyword(conversation, "PFER"_s);
        String lines = _joined(conversation->handle_yes_no(true));
        assert_contains(lines, "ABER %d GOLD-"_s % price, "Charisma %d muss %d Gold kosten"_s % array({charisma, price}));
        assert_contains(lines, "DU BEZAHLEN?"_s);
    }
}

// Z. 9002 `PRINT"NA, DANN NICHT.%":GOTO400`.
void TestMountPurchaseConversation::test_declining_the_price_changes_nothing() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    _type_keyword(conversation, "PFER"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_contains(_joined(steps), "NA, DANN NICHT."_s);
    assert_true(conversation->is_active);
    assert_eq(state->character->gold, 1000);
    assert_false(state->travel_state->owns_vehicle(HORSE_SLOT));
}

// Z. 9003: zu wenig Gold blockiert, ohne etwas zu veraendern -- und ohne
// das Gespraech zu beenden.
void TestMountPurchaseConversation::test_buying_without_enough_gold_is_blocked() {
    Ref<GameStateData> state = _state(199);
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    _type_keyword(conversation, "PFER"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_contains(_joined(steps), "GENUG GOLD!"_s);
    assert_true(conversation->is_active, "Nur der Erfolgspfad springt auf GOTO897"_s);
    assert_eq(state->character->gold, 199);
    assert_false(state->travel_state->owns_vehicle(HORSE_SLOT));
}

// Z. 1220/1222: bezahlen, "SUCH DIR EINES AUS", Slot 2 verstaut, Spieler
// auf (29|36), und das Gespraech ist vorbei (GOTO897).
void TestMountPurchaseConversation::test_buying_the_horse_ends_the_conversation_and_moves_the_player() {
    Ref<GameStateData> state = _state(1000);
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    _type_keyword(conversation, "PFER"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    String lines = _joined(steps);
    assert_contains(lines, "SUCH DIR EINES"_s);
    // Z. 897 haengt den Punkt an die offene Zeile aus Z. 1220 an.
    assert_contains(lines, "AUS."_s);
    assert_contains(lines, "ER WENDET SICH"_s);
    assert_contains(lines, "AB."_s);
    assert_false(_has_kind(steps, LocationDialogueStep::Kind::PROMPT), "Nach GOTO897 darf kein Schluesselwort-Prompt folgen"_s);
    assert_true(_has_kind(steps, LocationDialogueStep::Kind::END));
    assert_false(conversation->is_active);
    assert_true(conversation->state->completed);
    assert_eq(state->character->gold, 800, "Charisma 12 -> 320-120 = 200 Gold"_s);
    assert_true(state->travel_state->owns_vehicle(HORSE_SLOT));
    assert_eq(
        state->travel_state->vehicle_positions[HORSE_SLOT], TravelState::STOWED,
        "Z. 1222 pokt Slot 2 auf 255/255 -- verstaut, nicht auf der Karte abgelegt"_s);
    // Z. 1222 fasst 49157 nicht an: der Kauf allein setzt niemanden aufs Pferd.
    assert_true(state->travel_state->is_on_foot());
    assert_true(conversation->state->has_pending_player_position);
    assert_eq(conversation->state->pending_player_position, Vector2i(29, 36));
}

// Weder ein "N" noch die Gewandtheitssperre duerfen den Spieler versetzen.
void TestMountPurchaseConversation::test_only_the_successful_purchase_moves_the_player() {
    Ref<GameStateData> declined = _state();
    Ref<NpcKeywordConversation> declined_conversation = _ackbah(declined);
    _type_keyword(declined_conversation, "PFER"_s);
    declined_conversation->handle_yes_no(true);
    declined_conversation->handle_yes_no(false);
    assert_false(declined_conversation->state->has_pending_player_position);
    Ref<GameStateData> clumsy = _state(1000, 8);
    Ref<NpcKeywordConversation> clumsy_conversation = _ackbah(clumsy);
    _type_keyword(clumsy_conversation, "PFER"_s);
    clumsy_conversation->handle_yes_no(true);
    assert_false(clumsy_conversation->state->has_pending_player_position);
}

// Z. 1200-1222 in `twnf`: derselbe Block mit GE<12 und Z=900-CH*25.
void TestMountPurchaseConversation::test_gaht_sells_the_unicorn_with_its_own_constants() {
    Ref<GameStateData> state = _state(1000, 12, 18);
    Ref<NpcKeywordConversation> conversation = _gaht(state);
    String offer = _joined(_type_keyword(conversation, "EINH"_s));
    assert_contains(offer, "JA, WIR ELFEN"_s);
    assert_contains(offer, "BENUTZEN SIE ALS"_s);
    String price_lines = _joined(conversation->handle_yes_no(true));
    assert_contains(price_lines, "ABER 450 GOLD-"_s, "Z. 1220 `Z=900-CH*25`, Charisma 18"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_contains(_joined(steps), "SUCH DIR EINES"_s);
    assert_false(conversation->is_active);
    assert_eq(state->character->gold, 550);
    assert_true(state->travel_state->owns_vehicle(UNICORN_SLOT));
    assert_eq(state->travel_state->vehicle_positions[UNICORN_SLOT], TravelState::STOWED);
    assert_eq(conversation->state->pending_player_position, Vector2i(6, 36));
}

// Z. 1208 in `twnf` sperrt bei GE<12, nicht bei GE<9 wie in Ackbah.
void TestMountPurchaseConversation::test_gaht_needs_more_dexterity_than_ackbah() {
    Ref<GameStateData> state = _state(1000, 11, 18);
    Ref<NpcKeywordConversation> conversation = _gaht(state);
    _type_keyword(conversation, "EINH"_s);
    assert_contains(_joined(conversation->handle_yes_no(true)), "SIE ZU REITEN."_s);
    assert_eq(state->character->gold, 1000);
}

// Z. 422 `IFH=9ANDN$="EINH"ANDPEEK(49157)=1GOTO1200`: das Einhorn ist nur
// zu Fuss ansprechbar. Wer schon reitet, bekommt die Absage aus Z. 440 --
// dieselbe wie bei einem voellig unbekannten Wort.
void TestMountPurchaseConversation::test_gaht_unicorn_is_only_offered_on_foot() {
    Ref<GameStateData> state = _state(1000, 18, 18);
    state->travel_state->mode = TravelState::Mode::HORSE;
    Ref<NpcKeywordConversation> conversation = _gaht(state);
    String lines = _joined(_type_keyword(conversation, "EINH"_s));
    assert_contains(lines, "DAZU KANN"_s);
    assert_contains(lines, "ICH DIR NICHTS"_s);
    assert_eq(state->character->gold, 1000);
}

// Der Pferdekauf in Ackbah kennt diese Bedingung NICHT (Z. 422 in `twng`
// endet nach `N$="PFER"`) -- ein Reiter darf sich dort ein neues Pferd
// kaufen.
void TestMountPurchaseConversation::test_ackbah_horse_has_no_travel_mode_condition() {
    Ref<GameStateData> state = _state(1000);
    state->travel_state->mode = TravelState::Mode::SHIP;
    Ref<NpcKeywordConversation> conversation = _ackbah(state);
    assert_contains(_joined(_type_keyword(conversation, "PFER"_s)), "JA, WIR WÜSTEN-"_s);
}

// Datenkonsistenz: ohne ansprechbaren Stallburschen mit Regel waere der
// Kauf im Spiel nicht erreichbar.
void TestMountPurchaseConversation::test_both_stablehands_are_talkable_and_have_a_rule() {
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    for (TypedArray<String> entry : array_of<TypedArray<String>>(
             {array_of<String>({"ackbah"_s, ACKBAH_STABLEHAND, "PFER"_s}), array_of<String>({"gaht"_s, GAHT_STABLEHAND, "EINH"_s})})) {
        String city_id = entry[0];
        String npc_id = entry[1];
        String keyword = entry[2];
        Ref<FileAccess> file = FileAccess::open("res://data/cities/%s.json"_s % city_id, FileAccess::READ);
        assert_true(file != nullptr, "%s.json konnte nicht geoeffnet werden"_s % city_id);
        Variant city = JSON::parse_string(file->get_as_text());
        file->close();
        assert_true(is<Dictionary>(city), "%s.json ist kein Objekt"_s % city_id);
        bool found = false;
        for (Variant npc : each<Variant>(city.to<Dictionary>().get("npc_spawns"_s, Array()))) {
            if (to_string(invoke(npc, "get"_s, "npc_id"_s, ""_s)) != npc_id) {
                continue;
            }
            found = true;
            assert_true(truthy(invoke(npc, "get"_s, "interaction_supported"_s, false)), "%s ist nicht ansprechbar"_s % npc_id);
            assert_false(
                invoke(invoke(npc, "get"_s, "speaker_header"_s, Array()), "is_empty"_s).to<bool>(),
                "%s hat keine Sprecherkopfzeile"_s % npc_id);
        }
        assert_true(found, "%s fehlt in %s.json"_s % array({npc_id, city_id}));
        assert_true(catalog->has_binding(city_id, npc_id, keyword), "%s hat keine %s-Regel"_s % array({npc_id, keyword}));
    }
}

// Z. 6015: der zweite Stadtausgang setzt die Fortbewegungsart. Er steht in
// genau zwei der 18 Ortstreiber und liegt jeweils direkt suedlich der
// Position, auf die Z. 1222 den Kaeufer stellt.
void TestMountPurchaseConversation::test_stable_exits_carry_the_travel_mode() {
    for (Array entry : array_of<Array>(
             {array({"ackbah"_s, Vector2i(29, 37), TravelState::Mode::HORSE}),
              array({"gaht"_s, Vector2i(6, 37), TravelState::Mode::MOUNT})})) {
        String city_id = entry[0].to<String>();
        Vector2i exit_cell = entry[1].to<Vector2i>();
        Int expected_mode = entry[2].to<Int>();
        Ref<CityMapLoader> loader = make<CityMapLoader>();
        Ref<CityMapData> map_data = loader->load_city(city_id);
        assert_true(map_data != nullptr, loader->last_error);
        assert_true(map_data->is_exit(exit_cell), "%s: %s ist kein Ausgang"_s % array({city_id, exit_cell}));
        assert_eq(map_data->get_exit_travel_mode(exit_cell), expected_mode);
        // Das Stadttor daneben laesst die Fortbewegungsart in Ruhe.
        assert_eq(map_data->get_exit_travel_mode(map_data->get_entry_position() + Vector2i(0, 1)), 0);
    }
}

// Die Versetzung fuehrt in eine Sackgasse: nach Norden steht der
// Stallbursche selbst (Kachel 16), nach Sueden liegt der Ausgang. Ohne den
// Kauf ist das Feld gar nicht erreichbar -- deshalb kann niemand das
// Reittier umsonst mitnehmen.
void TestMountPurchaseConversation::test_the_purchase_target_is_a_dead_end_in_front_of_the_stable_exit() {
    for (Array entry : array_of<Array>({array({"ackbah"_s, Vector2i(29, 36)}), array({"gaht"_s, Vector2i(6, 36)})})) {
        String city_id = entry[0].to<String>();
        Vector2i target = entry[1].to<Vector2i>();
        Ref<CityMapLoader> loader = make<CityMapLoader>();
        Ref<CityMapData> map_data = loader->load_city(city_id);
        assert_true(map_data != nullptr, loader->last_error);
        assert_true(map_data->is_walkable(target), "%s: %s ist nicht begehbar"_s % array({city_id, target}));
        assert_false(map_data->is_walkable(target + Vector2i(0, -1)), "%s: nach Norden steht der Stallbursche"_s % city_id);
        assert_false(map_data->is_walkable(target + Vector2i(-1, 0)), "%s: nach Westen ist Wand"_s % city_id);
        assert_false(map_data->is_walkable(target + Vector2i(1, 0)), "%s: nach Osten ist Wand"_s % city_id);
        assert_true(map_data->is_exit(target + Vector2i(0, 1)), "%s: nach Sueden liegt der Stallausgang"_s % city_id);
    }
}

static const ClassBinder<TestMountPurchaseConversation> binder_TestMountPurchaseConversation(
    "TestMountPurchaseConversation", "res://tests/test_mount_purchase_conversation.gd", [](ClassInfo& c) {
        c.test("test_pfer_offers_the_horse", &TestMountPurchaseConversation::test_pfer_offers_the_horse);
        c.test(
            "test_declining_the_offer_changes_nothing_and_keeps_talking",
            &TestMountPurchaseConversation::test_declining_the_offer_changes_nothing_and_keeps_talking);
        c.test("test_dexterity_below_nine_blocks_the_horse", &TestMountPurchaseConversation::test_dexterity_below_nine_blocks_the_horse);
        c.test("test_dexterity_of_exactly_nine_passes", &TestMountPurchaseConversation::test_dexterity_of_exactly_nine_passes);
        c.test("test_horse_price_follows_charisma", &TestMountPurchaseConversation::test_horse_price_follows_charisma);
        c.test("test_declining_the_price_changes_nothing", &TestMountPurchaseConversation::test_declining_the_price_changes_nothing);
        c.test("test_buying_without_enough_gold_is_blocked", &TestMountPurchaseConversation::test_buying_without_enough_gold_is_blocked);
        c.test(
            "test_buying_the_horse_ends_the_conversation_and_moves_the_player",
            &TestMountPurchaseConversation::test_buying_the_horse_ends_the_conversation_and_moves_the_player);
        c.test(
            "test_only_the_successful_purchase_moves_the_player",
            &TestMountPurchaseConversation::test_only_the_successful_purchase_moves_the_player);
        c.test(
            "test_gaht_sells_the_unicorn_with_its_own_constants",
            &TestMountPurchaseConversation::test_gaht_sells_the_unicorn_with_its_own_constants);
        c.test("test_gaht_needs_more_dexterity_than_ackbah", &TestMountPurchaseConversation::test_gaht_needs_more_dexterity_than_ackbah);
        c.test("test_gaht_unicorn_is_only_offered_on_foot", &TestMountPurchaseConversation::test_gaht_unicorn_is_only_offered_on_foot);
        c.test(
            "test_ackbah_horse_has_no_travel_mode_condition",
            &TestMountPurchaseConversation::test_ackbah_horse_has_no_travel_mode_condition);
        c.test(
            "test_both_stablehands_are_talkable_and_have_a_rule",
            &TestMountPurchaseConversation::test_both_stablehands_are_talkable_and_have_a_rule);
        c.test("test_stable_exits_carry_the_travel_mode", &TestMountPurchaseConversation::test_stable_exits_carry_the_travel_mode);
        c.test(
            "test_the_purchase_target_is_a_dead_end_in_front_of_the_stable_exit",
            &TestMountPurchaseConversation::test_the_purchase_target_is_a_dead_end_in_front_of_the_stable_exit);
    });

}  // namespace ddd
