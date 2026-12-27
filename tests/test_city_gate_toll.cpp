// Uebersetzt aus tests/test_city_gate_toll.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_gate_catalog.h"
#include "game/cities/city_gate_conversation.h"
#include "game/cities/city_gate_data.h"
#include "game/cities/city_gate_service.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_npc_runtime_state.h"
#include "game/dialogue/location_dialogue_step.h"

namespace ddd {

// Mubraks Stadtzoll (ddd.twnj.prg Z. 402, 1001-1011 und die gemeinsame
// Bezahlroutine Z. 9000-9004). Analyse: docs/mubrak_city_toll_analysis.md,
// Umsetzung: docs/city_gate_toll_implementation.md.
//
// Der Kern ist nicht der Dialog, sondern dass der Weg vorher wirklich zu
// und nachher wirklich offen ist -- und zwar an beiden Sperren des Ports
// (Kartentiles samt collision-Grid UND die Wachen-NPCs).
class TestCityGateToll : public McpTestSuite {
    DDD_CLASS(TestCityGateToll, McpTestSuite)
public:
    // Z. 1010: `POKE7385,8:POKE7386,8:POKE7384,21:POKE7387,21`.
    static const TypedArray<Vector2i>& GATE_CELLS();
    static const TypedArray<Vector2i>& GUARD_CELLS();
    // Z. 25: `X=16:Y=36` -- der Startpunkt liegt im abgetrennten Vorplatz.
    static constexpr Vector2i START_POSITION = Vector2i(16, 36);
    static constexpr Int GATE_TILE = 21;
    static constexpr Int FLOOR_TILE = 8;
    static constexpr Int TOLL_PRICE = 50;

    String suite_name() override;
    Ref<CityMapData> _mubrak();
    TypedArray<Ref<CityNPCRuntimeState>> _states(Ref<CityMapData> data);
    Ref<CityGateData> _gate();
    void test_only_mubrak_has_a_gate();
    void test_guard_moves_match_the_four_pokes();
    void test_gate_is_closed_on_a_fresh_map();
    void test_side_cells_are_dead_ends_before_paying();
    void test_open_swaps_tiles_collision_and_npcs();
    void test_open_is_idempotent();
    void test_open_reports_missing_inputs();
    void test_reloading_the_map_closes_the_gate_again();
    Ref<CityGateConversation> _conversation(Int gold, Ref<CityMapData> data = nullptr);
    TypedArray<String> _lines(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_greeting_names_the_guard();
    void test_keyword_stad_asks_to_enter();
    void test_refusing_to_enter_ends_the_conversation();
    void test_refusing_the_tax_takes_the_same_exit();
    void test_payment_prompt_names_the_price();
    void test_declining_payment_returns_to_the_prompt();
    void test_too_little_gold_keeps_the_gate_shut();
    void test_paying_opens_the_gate_and_ends_the_conversation();
    void test_open_gate_only_gets_the_speech();
    void test_generic_keywords_still_answer();
    void test_farewell_ends_with_the_guard_line();
    void test_echoes_match_the_source_lines();
    void test_controller_routes_guards_to_the_gate_conversation();
    TypedArray<Ref<LocationDialogueStep>> _handle_word(Ref<CityGateConversation> conversation, String word);
    void _reach_payment(Ref<CityGateConversation> conversation);
    Int _leading_blanks(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_every_yes_no_answer_carries_the_blank_line_of_line_999();
    void test_the_paid_branch_carries_two_blank_lines();
    void test_the_first_question_carries_no_blank_line();
};

String TestCityGateToll::suite_name() {
    return "city_gate_toll"_s;
}

const TypedArray<Vector2i>& TestCityGateToll::GATE_CELLS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i(16, 35), Vector2i(17, 35)});
    return value;
}

const TypedArray<Vector2i>& TestCityGateToll::GUARD_CELLS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i(15, 35), Vector2i(18, 35)});
    return value;
}

Ref<CityMapData> TestCityGateToll::_mubrak() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> data = loader->load_city("mubrak"_s);
    if (data != nullptr) {
        TypedArray<Ref<CityNPCRuntimeState>> states;
        for (Dictionary spawn : data->get_npc_spawns()) {
            states.append(CityNPCRuntimeState::from_spawn(data->city_id, spawn));
        }
        data->set_npc_runtime_states(states);
    }
    return data;
}

TypedArray<Ref<CityNPCRuntimeState>> TestCityGateToll::_states(Ref<CityMapData> data) {
    return data->get_npc_runtime_states();
}

Ref<CityGateData> TestCityGateToll::_gate() {
    return CityGateCatalog::get_for_city("mubrak"_s);
}

// --- Stammdaten ---

void TestCityGateToll::test_only_mubrak_has_a_gate() {
    // Z. 402 steht nur in ddd.twnj.prg.
    assert_eq(CityGateCatalog::build().size(), 1);
    Ref<CityGateData> gate = _gate();
    assert_true(gate != nullptr, "Mubraks Tor fehlt im Katalog"_s);
    assert_eq(gate->city_id, "mubrak"_s);
    assert_eq(gate->keyword, "STAD"_s);
    assert_eq(gate->keyword_echo, "T"_s, "Z. 1001 beginnt mit PRINT\"T\""_s);
    assert_eq(gate->price, TOLL_PRICE, "Z. 1009: Z=50"_s);
    assert_eq(gate->guard_role, "guard"_s, "Z. 402 filtert auf H=1"_s);
    for (String city : array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "castle"_s})) {
        assert_true(CityGateCatalog::get_for_city(city) == nullptr, "%s darf kein Tor haben"_s % city);
    }
}

void TestCityGateToll::test_guard_moves_match_the_four_pokes() {
    Ref<CityGateData> gate = _gate();
    assert_eq(gate->guard_moves.size(), 2);
    TypedArray<Vector2i> from_cells;
    TypedArray<Vector2i> to_cells;
    for (Dictionary move : gate->guard_moves) {
        from_cells.append(move.get("from"_s, Vector2i::ZERO).to<Vector2i>());
        to_cells.append(move.get("to"_s, Vector2i::ZERO).to<Vector2i>());
    }
    assert_eq(from_cells, GATE_CELLS());
    assert_eq(to_cells, GUARD_CELLS());
    // Z. 1002 prueft 7385 = (16|35).
    assert_eq(gate->open_check_position, GATE_CELLS()[0]);
}

// --- Der Weg ist wirklich versperrt ---

void TestCityGateToll::test_gate_is_closed_on_a_fresh_map() {
    Ref<CityMapData> data = _mubrak();
    assert_false(CityGateService::is_open(_gate(), data));
    for (Vector2i cell : GATE_CELLS()) {
        assert_eq(data->get_tile(cell), GATE_TILE, "Wachenfeld erwartet auf %s"_s % cell);
        assert_false(data->is_walkable(cell), "%s muss versperrt sein"_s % cell);
    }
    // Der Vorplatz selbst ist begehbar -- nur der Durchgang fehlt.
    assert_true(data->is_walkable(START_POSITION));
}

void TestCityGateToll::test_side_cells_are_dead_ends_before_paying() {
    // Genau diese beiden Felder sehen im Original wie Sackgassen aus und
    // nehmen nach der Zahlung die Wachen auf.
    Ref<CityMapData> data = _mubrak();
    for (Vector2i cell : GUARD_CELLS()) {
        assert_eq(data->get_tile(cell), FLOOR_TILE);
        assert_true(data->is_walkable(cell));
        // Von dort geht es nicht weiter: rundum Mauer.
        for (Vector2i direction : array_of<Vector2i>({Vector2i::LEFT, Vector2i::RIGHT, Vector2i::UP, Vector2i::DOWN})) {
            Vector2i neighbour = cell + direction;
            if (GATE_CELLS().has(neighbour)) {
                continue;
            }
            assert_false(data->is_walkable(neighbour), "%s duerfte von %s aus nicht erreichbar sein"_s % array({neighbour, cell}));
        }
    }
}

// --- Die Freigabe ---

void TestCityGateToll::test_open_swaps_tiles_collision_and_npcs() {
    Ref<CityMapData> data = _mubrak();
    Ref<CityGateData> gate = _gate();
    Ref<CityGateService::Result> result = CityGateService::open(gate, data, _states(data));
    assert_true(result->applied, "Freigabe fehlgeschlagen: %s"_s % result->blocked_reason);
    assert_eq(result->changed_tiles, 4, "Z. 1010 setzt vier Felder"_s);
    assert_eq(result->moved_npcs, 2);
    for (Vector2i cell : GATE_CELLS()) {
        assert_eq(data->get_tile(cell), FLOOR_TILE);
        assert_eq(data->get_collision(cell), "walkable"_s, "das collision-Grid muss mitwandern"_s);
        assert_true(data->get_npc_at(cell).is_empty(), "im Tor darf keine Wache mehr stehen"_s);
        assert_true(data->is_walkable(cell), "%s muss jetzt begehbar sein"_s % cell);
    }
    for (Vector2i cell : GUARD_CELLS()) {
        assert_eq(data->get_tile(cell), GATE_TILE);
        assert_eq(data->get_collision(cell), "blocked"_s);
        assert_false(data->get_npc_at(cell).is_empty(), "hier steht jetzt eine Wache"_s);
    }
    assert_true(CityGateService::is_open(gate, data));
}

void TestCityGateToll::test_open_is_idempotent() {
    // Z. 1002 faengt den zweiten Versuch ab, bevor Z. 1010 laeuft.
    Ref<CityMapData> data = _mubrak();
    Ref<CityGateData> gate = _gate();
    CityGateService::open(gate, data, _states(data));
    Ref<CityGateService::Result> again = CityGateService::open(gate, data, _states(data));
    assert_false(again->applied);
    assert_eq(again->blocked_reason, "already_open"_s);
    assert_eq(data->get_tile(GATE_CELLS()[0]), FLOOR_TILE, "das Tor bleibt offen"_s);
}

void TestCityGateToll::test_open_reports_missing_inputs() {
    TypedArray<Ref<CityNPCRuntimeState>> empty;
    assert_eq(CityGateService::open(nullptr, _mubrak(), empty)->blocked_reason, "gate_missing"_s);
    assert_eq(CityGateService::open(_gate(), nullptr, empty)->blocked_reason, "map_missing"_s);
}

void TestCityGateToll::test_reloading_the_map_closes_the_gate_again() {
    // Gesicherte Regel 1 der Analyse: der Zoll ist Kartenzustand, kein
    // Flag. Beim Verlassen laedt das Original die Karte neu -- man zahlt
    // bei jedem Besuch erneut.
    Ref<CityMapData> data = _mubrak();
    CityGateService::open(_gate(), data, _states(data));
    assert_true(CityGateService::is_open(_gate(), data));
    Ref<CityMapData> fresh = _mubrak();
    assert_false(CityGateService::is_open(_gate(), fresh), "eine frisch geladene Karte muss wieder verschlossen sein"_s);
}

// --- Das Gespraech ---

Ref<CityGateConversation> TestCityGateToll::_conversation(Int gold, Ref<CityMapData> data) {
    Ref<CityGateConversation> conversation = make<CityGateConversation>();
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = gold;
    conversation->character_override = character;
    conversation->map_data = data != nullptr ? data : _mubrak();
    conversation->start(_gate());
    return conversation;
}

TypedArray<String> TestCityGateToll::_lines(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> lines;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            lines.append(step->text);
        }
    }
    return lines;
}

void TestCityGateToll::test_greeting_names_the_guard() {
    Ref<CityGateConversation> conversation = make<CityGateConversation>();
    conversation->character_override = make<CharacterData>();
    conversation->map_data = _mubrak();
    TypedArray<String> lines = _lines(conversation->start(_gate()));
    // Z. 280 + 297.
    assert_eq(lines[0], "DU SPRICHST"_s);
    assert_eq(lines[1], "EINE WACHE AN."_s);
    assert_true(conversation->is_active());
}

void TestCityGateToll::test_keyword_stad_asks_to_enter() {
    Ref<CityGateConversation> conversation = _conversation(100);
    TypedArray<Ref<LocationDialogueStep>> steps = _handle_word(conversation, "STAD"_s);
    assert_eq(steps[0]->text, "T"_s, "Z. 1001: aus STAD wird STADT"_s);
    TypedArray<String> lines = _lines(steps);
    // Z. 1001-1003. Die Fragezeile setzt die Rede in derselben Zeile fort.
    assert_contains(lines, "\"DAS HIER IST"_s);
    assert_contains(lines, "MUBRAK, DIE"_s);
    assert_contains(lines, "UNABHÄNGIGE"_s);
    assert_contains(lines, "STADT. WILLST DU"_s);
    assert_contains(lines, "HINEIN?"_s);
    assert_eq(conversation->mode, CityGateConversation::Mode::ENTER_CONFIRM);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::ASK);
}

void TestCityGateToll::test_refusing_to_enter_ends_the_conversation() {
    // Z. 1004 springt auf 897 -- nicht zurueck zum Schluesselwort-Prompt.
    Ref<CityGateConversation> conversation = _conversation(100);
    _handle_word(conversation, "STAD"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    TypedArray<String> lines = _lines(steps);
    assert_contains(lines, "DANN BLEIBST DU"_s);
    assert_contains(lines, "ER WENDET SICH"_s);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END);
    assert_false(conversation->is_active());
    assert_false(conversation->consume_gate_grant());
}

void TestCityGateToll::test_refusing_the_tax_takes_the_same_exit() {
    // Z. 1008: `IFU$="N"GOTO1004`.
    Ref<CityGateConversation> conversation = _conversation(100);
    _handle_word(conversation, "STAD"_s);
    conversation->handle_yes_no(true);
    assert_eq(conversation->mode, CityGateConversation::Mode::TAX_CONFIRM);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_contains(_lines(steps), "DANN BLEIBST DU"_s);
    assert_false(conversation->is_active());
}

void TestCityGateToll::test_payment_prompt_names_the_price() {
    Ref<CityGateConversation> conversation = _conversation(100);
    _handle_word(conversation, "STAD"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    TypedArray<String> lines = _lines(steps);
    // Z. 9000: `PRINT"ABER"Z"GOLD-"` -- BASIC setzt Leerzeichen um die Zahl.
    assert_contains(lines, "DAS KOSTET DICH"_s);
    assert_contains(lines, "ABER 50 GOLD-"_s);
    assert_contains(lines, "STÜCKE. WILLST"_s);
    assert_contains(lines, "DU BEZAHLEN?"_s);
    assert_eq(conversation->mode, CityGateConversation::Mode::PAYMENT_CONFIRM);
}

void TestCityGateToll::test_declining_payment_returns_to_the_prompt() {
    // Z. 9002 `GOTO400` -- das Gespraech laeuft weiter.
    Ref<CityGateConversation> conversation = _conversation(100);
    _reach_payment(conversation);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    assert_contains(_lines(steps), "NA, DANN NICHT.\""_s);
    assert_eq(conversation->mode, CityGateConversation::Mode::KEYWORD_INPUT);
    assert_true(conversation->is_active());
    assert_eq(conversation->character_override->gold, 100, "eine Ablehnung kostet nichts"_s);
    assert_false(conversation->consume_gate_grant());
}

void TestCityGateToll::test_too_little_gold_keeps_the_gate_shut() {
    // Z. 9003.
    Ref<CityGateConversation> conversation = _conversation(49);
    _reach_payment(conversation);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    TypedArray<String> lines = _lines(steps);
    assert_contains(lines, "DU HAST NICHT"_s);
    assert_eq(conversation->character_override->gold, 49, "kein Teilabzug"_s);
    assert_false(conversation->consume_gate_grant());
    assert_eq(conversation->mode, CityGateConversation::Mode::KEYWORD_INPUT);
}

void TestCityGateToll::test_paying_opens_the_gate_and_ends_the_conversation() {
    Ref<CityGateConversation> conversation = _conversation(100);
    _reach_payment(conversation);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(conversation->character_override->gold, 50, "Z. 9004: GP=GP-Z"_s);
    TypedArray<String> lines = _lines(steps);
    assert_contains(lines, "DANKE, DEIN"_s);
    assert_contains(lines, "ER WENDET SICH"_s);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END);
    assert_true(conversation->consume_gate_grant());
    assert_false(conversation->consume_gate_grant(), "die Freigabe kommt nur einmal"_s);
    assert_false(conversation->is_active());
}

void TestCityGateToll::test_open_gate_only_gets_the_speech() {
    // Z. 1002: `IFPEEK(7385)<>21GOTO400`.
    Ref<CityMapData> data = _mubrak();
    CityGateService::open(_gate(), data, _states(data));
    Ref<CityGateConversation> conversation = _conversation(100, data);
    TypedArray<Ref<LocationDialogueStep>> steps = _handle_word(conversation, "STAD"_s);
    TypedArray<String> lines = _lines(steps);
    assert_contains(lines, "STADT."_s);
    assert_false(lines.has("STADT. WILLST DU"_s), "ohne Sperre keine Zollfrage"_s);
    assert_eq(conversation->mode, CityGateConversation::Mode::KEYWORD_INPUT);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::PROMPT);
}

void TestCityGateToll::test_generic_keywords_still_answer() {
    Ref<CityGateConversation> conversation = _conversation(10);
    // Z. 1000.
    assert_contains(_lines(_handle_word(conversation, "WAEC"_s)), "\"ICH BEWACHE DIE"_s);
    // Z. 820 -- BERU fuehrt bei H=1 auf dieselbe Zeile (Z. 860).
    assert_contains(_lines(_handle_word(conversation, "NAME"_s)), "\"ICH BIN EIN"_s);
    assert_contains(_lines(_handle_word(conversation, "BERU"_s)), "\"ICH BIN EIN"_s);
    // Z. 840.
    assert_contains(_lines(_handle_word(conversation, "GESU"_s)), "\"AUSGEZEICHNET,"_s);
    // Z. 1016.
    assert_contains(_lines(_handle_word(conversation, "GOLD"_s)), "\"JA, GOLD HÄTTE"_s);
    // Z. 497-498.
    assert_contains(_lines(_handle_word(conversation, "XYZW"_s)), "\"DAZU KANN"_s);
    // Z. 449.
    assert_contains(_lines(_handle_word(conversation, "PISS"_s)), "\"DU BIST EIN"_s);
    assert_true(conversation->is_active(), "all das fuehrt zurueck zum Prompt"_s);
}

void TestCityGateToll::test_farewell_ends_with_the_guard_line() {
    // Z. 420 -> 880 -> 897.
    Ref<CityGateConversation> conversation = _conversation(10);
    TypedArray<Ref<LocationDialogueStep>> steps = _handle_word(conversation, "WIED"_s);
    assert_eq(steps[0]->text, "ERSEHEN."_s);
    TypedArray<String> lines = _lines(steps);
    assert_contains(lines, "\"ICH MUSS WEITER"_s);
    assert_contains(lines, "ER WENDET SICH"_s);
    assert_false(conversation->is_active());
}

void TestCityGateToll::test_echoes_match_the_source_lines() {
    for (TypedArray<String> pair : array_of<TypedArray<String>>(
             {array_of<String>({"STAD"_s, "T"_s}), array_of<String>({"WAEC"_s, "HTER"_s}), array_of<String>({"NAME"_s, "?"_s}),
              array_of<String>({"BERU"_s, "F?"_s}), array_of<String>({"GESU"_s, "NDHEIT?"_s}),
              array_of<String>({"WIED"_s, "ERSEHEN."_s})})) {
        Ref<CityGateConversation> conversation = _conversation(10);
        TypedArray<Ref<LocationDialogueStep>> steps = _handle_word(conversation, pair[0]);
        assert_eq(steps[0]->text, pair[1], "Echo von %s"_s % pair[0]);
    }
}

// --- Verdrahtung im Controller ---

// CityController traegt `class_name` und wird von MCP zeitweise als
// Placeholder gehalten (siehe Kopf von test_city_tablets.gd) -- geprueft
// wird deshalb die Quelle.
void TestCityGateToll::test_controller_routes_guards_to_the_gate_conversation() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/cities/city_controller.gd"_s, FileAccess::READ);
    assert_true(file != nullptr);
    String source = file->get_as_text();
    file->close();
    Int start = source.find("func _handle_talk_direction_input("_s);
    assert_true(start >= 0);
    Int next = source.find("\nfunc "_s, start + 1);
    String body = source.substr(start, next > start ? next - start : -1);
    assert_true(body.contains("CityGateCatalog.get_for_city"_s), "die Wache wird beim Ansprechen nicht auf das Tor geprueft"_s);
    assert_true(body.contains("guard_role"_s), "Z. 402 filtert auf die Rolle, nicht die Position"_s);
    assert_true(source.contains("CityGateService.open("_s), "Z. 1010 wird nie ausgefuehrt"_s);
}

TypedArray<Ref<LocationDialogueStep>> TestCityGateToll::_handle_word(Ref<CityGateConversation> conversation, String word) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = word.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(word.substr(index, 1));
    }
    return steps;
}

void TestCityGateToll::_reach_payment(Ref<CityGateConversation> conversation) {
    _handle_word(conversation, "STAD"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
}

// --- Nr. 198: die Leerzeile aus Z. 999 nach jeder J/N-Antwort ----------------

// Zaehlt die Leerzeilen, die eine Antwort einleiten. Schritt 0 ist immer
// das Echo der gedrueckten Taste (Z. 971 `PRINTU$`), ein APPEND -- gezaehlt
// wird ab dahinter, bis zur ersten Textzeile.
Int TestCityGateToll::_leading_blanks(TypedArray<Ref<LocationDialogueStep>> steps) {
    Int count = 0;
    Int index = 0;
    if (index < steps.size() && steps[index]->kind == LocationDialogueStep::Kind::APPEND) {
        index += 1;
    }
    while (index < steps.size() && steps[index]->kind == LocationDialogueStep::Kind::BLANK) {
        count += 1;
        index += 1;
    }
    return count;
}

// `twnj` Z. 970-972 endet auf `GOTO999`, und Z. 999 lautet
// `SYS5681:SYS5681:RETURN` -- nach der Projektzuordnung
// (docs/city_dialogue_text_window_plan.md Z. 39) eine Leerzeile. Sie fehlte
// in allen sechs Antwortzweigen des Zollgespraechs.
void TestCityGateToll::test_every_yes_no_answer_carries_the_blank_line_of_line_999() {
    // Z. 1003 -> "N" -> Z. 1004
    Ref<CityGateConversation> refuse_enter = _conversation(100);
    _handle_word(refuse_enter, "STAD"_s);
    assert_eq(_leading_blanks(refuse_enter->handle_yes_no(false)), 1, "Z. 1004 nach Z. 1003"_s);
    // Z. 1003 -> "J" -> Z. 1005
    Ref<CityGateConversation> to_tax = _conversation(100);
    _handle_word(to_tax, "STAD"_s);
    assert_eq(_leading_blanks(to_tax->handle_yes_no(true)), 1, "Z. 1005 nach Z. 1003"_s);
    // Z. 1008 -> "N" -> Z. 1004
    Ref<CityGateConversation> refuse_tax = _conversation(100);
    _handle_word(refuse_tax, "STAD"_s);
    refuse_tax->handle_yes_no(true);
    assert_eq(_leading_blanks(refuse_tax->handle_yes_no(false)), 1, "Z. 1004 nach Z. 1008"_s);
    // Z. 1008 -> "J" -> Z. 9000
    Ref<CityGateConversation> to_price = _conversation(100);
    _handle_word(to_price, "STAD"_s);
    to_price->handle_yes_no(true);
    assert_eq(_leading_blanks(to_price->handle_yes_no(true)), 1, "Z. 9000 nach Z. 1008"_s);
    // Z. 9001 -> "N" -> Z. 9002
    Ref<CityGateConversation> decline = _conversation(100);
    _handle_word(decline, "STAD"_s);
    decline->handle_yes_no(true);
    decline->handle_yes_no(true);
    assert_eq(_leading_blanks(decline->handle_yes_no(false)), 1, "Z. 9002 nach Z. 9001"_s);
    // Z. 9001 -> "J", aber zu wenig Gold -> Z. 9003
    Ref<CityGateConversation> poor = _conversation(10);
    _handle_word(poor, "STAD"_s);
    poor->handle_yes_no(true);
    poor->handle_yes_no(true);
    assert_eq(_leading_blanks(poor->handle_yes_no(true)), 1, "Z. 9003 nach Z. 9001"_s);
}

// Z. 1009 ist der einzige Zweig mit ZWEI Leerzeilen: eine aus `GOSUB999`,
// die zweite aus dem eigenen `SYS5681`, das dort zwischen `GOSUB9000` und
// `PRINT"{99}DANKE, DEIN"` steht.
void TestCityGateToll::test_the_paid_branch_carries_two_blank_lines() {
    Ref<CityGateConversation> conversation = _conversation(100);
    _handle_word(conversation, "STAD"_s);
    conversation->handle_yes_no(true);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(_leading_blanks(steps), 2, "Z. 1009: GOSUB999 plus ein eigenes SYS5681"_s);
    assert_contains(_lines(steps), "DANKE, DEIN"_s);
}

// Gegenprobe, ohne die der Test oben auch mit "ueberall zwei Leerzeilen"
// gruen waere: die ERSTE Frage des Gespraechs (Z. 1003) folgt auf die Rede
// aus Z. 1001-1002, nicht auf ein `GOSUB970` -- sie traegt keine.
void TestCityGateToll::test_the_first_question_carries_no_blank_line() {
    Ref<CityGateConversation> conversation = _conversation(100);
    TypedArray<Ref<LocationDialogueStep>> steps = _handle_word(conversation, "STAD"_s);
    TypedArray<String> lines = _lines(steps);
    Int intro = lines.find("STADT. WILLST DU"_s);
    Int hinein = lines.find("HINEIN?"_s);
    assert_true(intro >= 0 && hinein == intro + 1, "Z. 1003 setzt die Rede unmittelbar fort, ohne Leerzeile dazwischen"_s);
}

static const ClassBinder<TestCityGateToll> binder_TestCityGateToll(
    "TestCityGateToll", "res://tests/test_city_gate_toll.gd", [](ClassInfo& c) {
        c.test("test_only_mubrak_has_a_gate", &TestCityGateToll::test_only_mubrak_has_a_gate);
        c.test("test_guard_moves_match_the_four_pokes", &TestCityGateToll::test_guard_moves_match_the_four_pokes);
        c.test("test_gate_is_closed_on_a_fresh_map", &TestCityGateToll::test_gate_is_closed_on_a_fresh_map);
        c.test("test_side_cells_are_dead_ends_before_paying", &TestCityGateToll::test_side_cells_are_dead_ends_before_paying);
        c.test("test_open_swaps_tiles_collision_and_npcs", &TestCityGateToll::test_open_swaps_tiles_collision_and_npcs);
        c.test("test_open_is_idempotent", &TestCityGateToll::test_open_is_idempotent);
        c.test("test_open_reports_missing_inputs", &TestCityGateToll::test_open_reports_missing_inputs);
        c.test("test_reloading_the_map_closes_the_gate_again", &TestCityGateToll::test_reloading_the_map_closes_the_gate_again);
        c.test("test_greeting_names_the_guard", &TestCityGateToll::test_greeting_names_the_guard);
        c.test("test_keyword_stad_asks_to_enter", &TestCityGateToll::test_keyword_stad_asks_to_enter);
        c.test("test_refusing_to_enter_ends_the_conversation", &TestCityGateToll::test_refusing_to_enter_ends_the_conversation);
        c.test("test_refusing_the_tax_takes_the_same_exit", &TestCityGateToll::test_refusing_the_tax_takes_the_same_exit);
        c.test("test_payment_prompt_names_the_price", &TestCityGateToll::test_payment_prompt_names_the_price);
        c.test("test_declining_payment_returns_to_the_prompt", &TestCityGateToll::test_declining_payment_returns_to_the_prompt);
        c.test("test_too_little_gold_keeps_the_gate_shut", &TestCityGateToll::test_too_little_gold_keeps_the_gate_shut);
        c.test(
            "test_paying_opens_the_gate_and_ends_the_conversation",
            &TestCityGateToll::test_paying_opens_the_gate_and_ends_the_conversation);
        c.test("test_open_gate_only_gets_the_speech", &TestCityGateToll::test_open_gate_only_gets_the_speech);
        c.test("test_generic_keywords_still_answer", &TestCityGateToll::test_generic_keywords_still_answer);
        c.test("test_farewell_ends_with_the_guard_line", &TestCityGateToll::test_farewell_ends_with_the_guard_line);
        c.test("test_echoes_match_the_source_lines", &TestCityGateToll::test_echoes_match_the_source_lines);
        c.test(
            "test_controller_routes_guards_to_the_gate_conversation",
            &TestCityGateToll::test_controller_routes_guards_to_the_gate_conversation);
        c.test(
            "test_every_yes_no_answer_carries_the_blank_line_of_line_999",
            &TestCityGateToll::test_every_yes_no_answer_carries_the_blank_line_of_line_999);
        c.test("test_the_paid_branch_carries_two_blank_lines", &TestCityGateToll::test_the_paid_branch_carries_two_blank_lines);
        c.test("test_the_first_question_carries_no_blank_line", &TestCityGateToll::test_the_first_question_carries_no_blank_line);
    });

}  // namespace ddd
