// Uebersetzt aus tests/test_peep_show.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_tile_catalog.h"
#include "game/cities/peep_show_conversation.h"
#include "game/cities/peep_show_service.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/vision/viewport_visibility.h"
#include "game/vision/viewport_visibility_service.h"

namespace ddd {

// Die Peep-Show-Luke in Mubrak (ddd.twnj.prg Z. 277, 1110-1114) -- Schritt 3
// der Tafel-Quest, siehe docs/peep_show_hatch_implementation.md und
// docs/tablet_quest_analysis.md Abschnitt 5.
//
// Der Kern ist nicht der Dialog, sondern der Nachweis, dass die Kabine ohne
// Muenze wirklich dunkel ist und erst durch die drei geoeffneten Wandfelder
// sichtbar wird. Deshalb rechnet ein Teil der Tests direkt gegen
// ViewportVisibilityService statt gegen den Renderer.
class TestPeepShow : public McpTestSuite {
    DDD_CLASS(TestPeepShow, McpTestSuite)
public:
    // Z. 1112: die drei Luken liegen auf Kartenzeile 4.
    static const TypedArray<Vector2i>& HATCH_POSITIONS();
    // Die rechte Luke wird von Sueden angesprochen -- Z. 234/210 lassen keinen
    // anderen Weg zu, links und rechts der Luke steht Wand.
    static constexpr Vector2i PLAYER_AT_RIGHT_HATCH = Vector2i(32, 5);
    // Der Buchstabenblock der siebten Tafel (Tile 43).
    static constexpr Vector2i TABLET_CELL = Vector2i(33, 1);
    // Die "Show" hinter der mittleren Luke (Tile 31).
    static constexpr Vector2i SHOW_CELL = Vector2i(29, 1);

    String suite_name() override;
    Ref<CityMapData> _mubrak();
    void test_three_hatches_are_tile_32();
    void test_cabin_row_is_wall_and_holds_the_tablet();
    void test_is_hatch_only_in_mubrak();
    void test_opened_positions_follow_the_original_formula();
    void test_coin_needs_at_least_one_gold();
    void test_tablet_is_hidden_without_a_coin();
    void test_open_hatch_reveals_the_tablet();
    void test_middle_hatch_shows_the_show_not_the_tablet();
    void test_map_data_restores_the_wall();
    void test_question_uses_the_original_print_lines();
    void test_no_answer_returns_without_a_word();
    void test_yes_without_gold_returns_without_a_word();
    void test_yes_costs_one_gold_and_grants_the_view();
    void test_second_answer_is_ignored();
    void test_controller_wires_the_hatch_before_the_npc_lookup();
    void test_mubrak_tile_43_carries_the_tablet_glyph();
    void test_tile_table_overrides_are_city_specific();
    Dictionary _tile_catalog();
    TypedArray<Int> _character_indices(Dictionary catalog, String city_id, Int tile_id);
    Int _count_tile(Ref<CityMapData> data, Int tile_value);
    Ref<CharacterData> _character_with_gold(Int gold);
    void test_two_blank_lines_follow_the_answer();
};

String TestPeepShow::suite_name() {
    return "peep_show"_s;
}

const TypedArray<Vector2i>& TestPeepShow::HATCH_POSITIONS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i(26, 4), Vector2i(29, 4), Vector2i(32, 4)});
    return value;
}

Ref<CityMapData> TestPeepShow::_mubrak() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    return loader->load_city("mubrak"_s);
}

// --- Die Karte selbst ---

void TestPeepShow::test_three_hatches_are_tile_32() {
    Ref<CityMapData> data = _mubrak();
    assert_true(data != nullptr, "Mubrak-Karte fehlt"_s);
    for (Vector2i position : HATCH_POSITIONS()) {
        assert_eq(data->get_tile(position), PeepShowService::HATCH_TILE_VALUE, "Luke fehlt auf %s"_s % position);
    }
    assert_eq(_count_tile(data, PeepShowService::HATCH_TILE_VALUE), HATCH_POSITIONS().size(), "Mubrak hat genau drei Luken"_s);
    // Tile 32 kommt in keiner anderen Stadtkarte vor -- Z. 277 steht nur in
    // ddd.twnj.prg.
    for (String city : array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "castle"_s})) {
        Ref<CityMapData> other = make<CityMapLoader>()->load_city(city);
        assert_true(other != nullptr, "Karte fehlt: %s"_s % city);
        assert_eq(_count_tile(other, PeepShowService::HATCH_TILE_VALUE), 0, "%s darf keine Luke haben"_s % city);
    }
}

void TestPeepShow::test_cabin_row_is_wall_and_holds_the_tablet() {
    Ref<CityMapData> data = _mubrak();
    // Z. 1113 setzt die drei Felder auf 9 zurueck -- der Ausgangswert.
    for (Vector2i position : PeepShowService::opened_positions(PLAYER_AT_RIGHT_HATCH.x)) {
        assert_eq(data->get_tile(position), PeepShowService::CLOSED_TILE_VALUE, "Wandfeld erwartet auf %s"_s % position);
    }
    assert_eq(data->get_tile(TABLET_CELL), 43, "Tile 43 traegt die Tontafel"_s);
    assert_eq(data->get_tile(SHOW_CELL), 31, "Tile 31 ist die eigentliche Show"_s);
}

// --- PeepShowService ---

void TestPeepShow::test_is_hatch_only_in_mubrak() {
    Ref<CityMapData> data = _mubrak();
    assert_true(PeepShowService::is_hatch(data, HATCH_POSITIONS()[2]));
    assert_false(PeepShowService::is_hatch(data, PLAYER_AT_RIGHT_HATCH), "das Feld VOR der Luke ist keine Luke"_s);
    assert_false(PeepShowService::is_hatch(data, Vector2i(-1, -1)), "ausserhalb der Karte darf nichts gefunden werden"_s);
    assert_false(PeepShowService::is_hatch(nullptr, HATCH_POSITIONS()[0]));
    // Dieselbe Position in einer anderen Stadt bleibt wirkungslos.
    Ref<CityMapData> trisdic = make<CityMapLoader>()->load_city("trisdic"_s);
    assert_false(PeepShowService::is_hatch(trisdic, HATCH_POSITIONS()[2]));
}

void TestPeepShow::test_opened_positions_follow_the_original_formula() {
    // `POKE6248+X+I` mit Kartenbasis 6144 und Breite 35 ergibt Zeile 3,
    // Spalten X-1 bis X+1 -- fuer die rechte Luke also (31|3),(32|3),(33|3).
    assert_eq(PeepShowService::opened_positions(32), array_of<Vector2i>({Vector2i(31, 3), Vector2i(32, 3), Vector2i(33, 3)}));
    assert_eq(PeepShowService::opened_positions(29), array_of<Vector2i>({Vector2i(28, 3), Vector2i(29, 3), Vector2i(30, 3)}));
    assert_eq(PeepShowService::opened_positions(26).size(), PeepShowService::OPENED_CELL_COUNT);
}

void TestPeepShow::test_coin_needs_at_least_one_gold() {
    // Z. 1111 `ORGP=.`: nur "gar kein Gold" blockiert, nicht "zu wenig".
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 0;
    assert_false(PeepShowService::can_insert_coin(character));
    character->gold = 1;
    assert_true(PeepShowService::can_insert_coin(character));
    assert_false(PeepShowService::can_insert_coin(nullptr));
}

// --- Die Sichtsperre: darum geht es ueberhaupt ---

void TestPeepShow::test_tablet_is_hidden_without_a_coin() {
    Ref<CityMapData> data = _mubrak();
    Ref<ViewportVisibility> sight = ViewportVisibilityService::compute_for_city(data, PLAYER_AT_RIGHT_HATCH);
    assert_false(sight->is_visible(TABLET_CELL), "ohne Muenze muss die Tafel hinter der Wand liegen"_s);
    assert_false(sight->is_visible(SHOW_CELL));
    // Die Wand selbst ist sichtbar -- verschattet wird, was dahinter liegt.
    assert_true(sight->is_visible(HATCH_POSITIONS()[2]), "die Luke selbst bleibt sichtbar"_s);
}

void TestPeepShow::test_open_hatch_reveals_the_tablet() {
    Ref<CityMapData> data = _mubrak();
    for (Vector2i position : PeepShowService::opened_positions(PLAYER_AT_RIGHT_HATCH.x)) {
        data->set_tile(position, PeepShowService::OPEN_TILE_VALUE);
    }
    Ref<ViewportVisibility> sight = ViewportVisibilityService::compute_for_city(data, PLAYER_AT_RIGHT_HATCH);
    assert_true(sight->is_visible(TABLET_CELL), "mit geoeffneter Luke muss die Tafel zu sehen sein"_s);
}

void TestPeepShow::test_middle_hatch_shows_the_show_not_the_tablet() {
    // Der Witz der Szene (Z. 1112: die Spalte entscheidet): wer fuer die Show
    // zahlt, bekommt die Show. Nur die rechte Luke fuehrt zur Quest.
    Ref<CityMapData> data = _mubrak();
    for (Vector2i position : PeepShowService::opened_positions(29)) {
        data->set_tile(position, PeepShowService::OPEN_TILE_VALUE);
    }
    Ref<ViewportVisibility> sight = ViewportVisibilityService::compute_for_city(data, Vector2i(29, 5));
    assert_true(sight->is_visible(SHOW_CELL), "die mittlere Kabine zeigt Tile 31"_s);
    assert_false(sight->is_visible(TABLET_CELL), "die Tafel darf durch die mittlere Luke nicht sichtbar werden"_s);
}

void TestPeepShow::test_map_data_restores_the_wall() {
    // Z. 1113 schliesst noch in derselben Zeile wieder. `collision` bleibt
    // dabei unberuehrt -- ein Durchgang entsteht nie.
    Ref<CityMapData> data = _mubrak();
    TypedArray<Vector2i> positions = PeepShowService::opened_positions(PLAYER_AT_RIGHT_HATCH.x);
    TypedArray<Int> before;
    for (Vector2i position : positions) {
        before.append(data->get_tile(position));
        assert_eq(data->get_collision(position), "blocked"_s);
    }
    for (Vector2i position : positions) {
        data->set_tile(position, PeepShowService::OPEN_TILE_VALUE);
        assert_eq(data->get_collision(position), "blocked"_s, "das geoeffnete Feld darf nicht begehbar werden"_s);
    }
    for (Int index = 0, index_end = positions.size(); index < index_end; ++index) {
        data->set_tile(positions[index], before[index]);
    }
    for (Int index = 0, index_end = positions.size(); index < index_end; ++index) {
        assert_eq(data->get_tile(positions[index]), before[index]);
    }
}

// --- Der Wortwechsel ---

void TestPeepShow::test_question_uses_the_original_print_lines() {
    Ref<PeepShowConversation> conversation = make<PeepShowConversation>();
    conversation->character_override = _character_with_gold(5);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    TypedArray<String> lines;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            lines.append(step->text);
        }
    }
    assert_eq(lines, array_of<String>({"WILLST DU EINE"_s, "MÜNZE EIN-"_s, "WERFEN?"_s}));
    // Z. 1110 faerbt mit {9E} -- gelb, also NARRATOR.
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            assert_eq(step->role, LocationDialogueStep::Role::NARRATOR);
        }
    }
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::ASK);
    assert_eq(steps[steps.size() - 1]->allowed_keys(), LocationDialogueStep::ASK_YES_NO);
}

void TestPeepShow::test_no_answer_returns_without_a_word() {
    Ref<PeepShowConversation> conversation = make<PeepShowConversation>();
    Ref<CharacterData> character = _character_with_gold(5);
    conversation->character_override = character;
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(false);
    // Z. 1111 `GOTO100`: das getippte "N", zwei Leerzeilen (Nr. 478), Ende.
    assert_eq(steps.size(), 4);
    assert_eq(steps[0]->text, "N"_s);
    assert_eq(steps[-1]->kind, LocationDialogueStep::Kind::END);
    assert_eq(character->gold, 5, "eine Ablehnung kostet nichts"_s);
    assert_false(conversation->consume_view_grant());
    assert_false(conversation->is_active());
}

void TestPeepShow::test_yes_without_gold_returns_without_a_word() {
    // Derselbe Ausgang wie "N" -- Z. 1111 prueft beides in einer Zeile.
    Ref<PeepShowConversation> conversation = make<PeepShowConversation>();
    Ref<CharacterData> character = _character_with_gold(0);
    conversation->character_override = character;
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(steps[0]->text, "J"_s);
    assert_eq(steps[-1]->kind, LocationDialogueStep::Kind::END);
    assert_eq(character->gold, 0);
    assert_false(conversation->consume_view_grant(), "ohne Gold kein Bild"_s);
}

void TestPeepShow::test_yes_costs_one_gold_and_grants_the_view() {
    Ref<PeepShowConversation> conversation = make<PeepShowConversation>();
    Ref<CharacterData> character = _character_with_gold(3);
    conversation->character_override = character;
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(character->gold, 2, "Z. 1112 bucht genau eine Muenze ab"_s);
    assert_eq(PeepShowService::COIN_PRICE, 1);
    TypedArray<String> lines;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            lines.append(step->text);
        }
    }
    assert_eq(lines, array_of<String>({"ZEHN SEKUNDEN!"_s}));
    assert_true(conversation->consume_view_grant());
    assert_false(conversation->consume_view_grant(), "das Bild kommt nur einmal"_s);
    assert_false(conversation->is_active());
}

void TestPeepShow::test_second_answer_is_ignored() {
    Ref<PeepShowConversation> conversation = make<PeepShowConversation>();
    Ref<CharacterData> character = _character_with_gold(3);
    conversation->character_override = character;
    conversation->start();
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> again = conversation->handle_yes_no(true);
    assert_true(again.is_empty(), "nach dem einen Gate ist Schluss"_s);
    assert_eq(character->gold, 2, "kein zweiter Abzug"_s);
}

// --- Verdrahtung im Controller ---

// CityController traegt `class_name` und wird von MCP zeitweise als
// Placeholder gehalten (siehe Kopf von test_city_tablets.gd) -- geprueft
// wird deshalb die Quelle, der laufende Nachweis steht in der Doku.
void TestPeepShow::test_controller_wires_the_hatch_before_the_npc_lookup() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/cities/city_controller.gd"_s, FileAccess::READ);
    assert_true(file != nullptr);
    String source = file->get_as_text();
    file->close();
    Int start = source.find("func _handle_talk_direction_input("_s);
    assert_true(start >= 0);
    Int next = source.find("\nfunc "_s, start + 1);
    String body = source.substr(start, next > start ? next - start : -1);
    Int hatch_index = body.find("PeepShowService.is_hatch"_s);
    Int npc_index = body.find("get_speaker_at"_s);
    assert_true(hatch_index >= 0, "die Luke wird beim Ansprechen nicht geprueft"_s);
    assert_true(npc_index >= 0);
    assert_true(hatch_index < npc_index, "Z. 277 faengt die Luke ab, bevor die Rollenzuweisung anlaeuft"_s);
    // Waehrend der Warteschleife (Z. 1114) nimmt das Original nichts an.
    assert_true(source.contains("_is_showing_peep_show"_s), "die Wartezeit muss die Eingabe sperren"_s);
}

// --- Der Atlas: ohne die Tabellen-POKEs zeigt die Kabine keine Tafel ---

// ddd.twnj.prg Z. 11005 (`FORI=.TO3:...:POKE51499+256*I,226+I+144*(I>1)`)
// setzt die vier Zeichen von Tile 43 in Mubrak auf $E2/$E3/$54/$55 -- die
// Glyphe "R". Der Grundzustand der gemeinsamen Tabelle in ddd.code.prg
// traegt dort etwas ganz anderes, siehe
// tools/extract_city_maps.py::TILE_TABLE_OVERRIDES.
void TestPeepShow::test_mubrak_tile_43_carries_the_tablet_glyph() {
    Dictionary catalog = _tile_catalog();
    assert_eq(_character_indices(catalog, "mubrak"_s, 43), array_of<Int>({0xE2, 0xE3, 0x54, 0x55}));
    // Tile 31 (die Show) stammt aus derselben Zeile.
    assert_eq(_character_indices(catalog, "mubrak"_s, 31), array_of<Int>({0x5A, 0x5B, 0x5C, 0x5D}));
    // Z. 11003: die Luke selbst ist viermal Zeichen 59.
    assert_eq(_character_indices(catalog, "mubrak"_s, 32), array_of<Int>({59, 59, 59, 59}));
}

void TestPeepShow::test_tile_table_overrides_are_city_specific() {
    // Ohne die Overrides waeren alle Staedte zeichengleich. Tile 43 zeigt,
    // dass Mubrak eine eigene Zuordnung hat -- Trisdic pokt sie nicht um und
    // behaelt den Grundzustand.
    Dictionary catalog = _tile_catalog();
    [&] {
        const TypedArray<Int> part1 = _character_indices(catalog, "mubrak"_s, 43);
        const TypedArray<Int> part2 = _character_indices(catalog, "trisdic"_s, 43);
        return assert_ne(part1, part2, "Mubraks Tile 43 muss sich vom Grundzustand unterscheiden"_s);
    }();
    // Z. 11000: die Farbe von Tile 9 (Wand) steht in Mubrak auf 15.
    Dictionary mubrak_tiles = catalog["cities"_s]["mubrak"_s]["tiles"_s].to<Dictionary>();
    assert_eq(to_int(mubrak_tiles["9"_s].to<Dictionary>().get("color_index"_s, -1)), 15);
}

Dictionary TestPeepShow::_tile_catalog() {
    Ref<FileAccess> file = FileAccess::open(CityTileCatalog::CATALOG_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Tile-Katalog fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    assert_true(is<Dictionary>(parsed), "Tile-Katalog ist kein Objekt"_s);
    return parsed.to<Dictionary>();
}

TypedArray<Int> TestPeepShow::_character_indices(Dictionary catalog, String city_id, Int tile_id) {
    Dictionary cities = catalog.get("cities"_s, Dictionary()).to<Dictionary>();
    Dictionary tiles = cities.get(city_id, Dictionary()).to<Dictionary>().get("tiles"_s, Dictionary()).to<Dictionary>();
    Dictionary entry = tiles.get(str(tile_id), Dictionary()).to<Dictionary>();
    TypedArray<Int> indices;
    for (Variant value : each<Variant>(entry.get("character_indices"_s, Array()))) {
        indices.append(to_int(value));
    }
    return indices;
}

Int TestPeepShow::_count_tile(Ref<CityMapData> data, Int tile_value) {
    Int count = 0;
    for (Int y = 0, y_end = data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = data->width; x < x_end; ++x) {
            if (data->get_tile(Vector2i(x, y)) == tile_value) {
                count += 1;
            }
        }
    }
    return count;
}

Ref<CharacterData> TestPeepShow::_character_with_gold(Int gold) {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = gold;
    return character;
}

// Abweichung Nr. 478 (`twnj` Z. 1111 `GOSUB970` -> Z. 999): hinter der Antwort
// stehen zwei Leerzeilen, bei `J` vor `ZEHN SEKUNDEN!`, bei `N` vor dem Cursor.
void TestPeepShow::test_two_blank_lines_follow_the_answer() {
    for (bool answer : array_of<bool>({true, false})) {
        Ref<PeepShowConversation> conversation = make<PeepShowConversation>();
        conversation->character_override = _character_with_gold(3);
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(answer);
        assert_eq(steps[1]->kind, LocationDialogueStep::Kind::BLANK);
        assert_eq(steps[2]->kind, LocationDialogueStep::Kind::BLANK);
        assert_true(steps[3]->kind != LocationDialogueStep::Kind::BLANK);
    }
}

static const ClassBinder<TestPeepShow> binder_TestPeepShow("TestPeepShow", "res://tests/test_peep_show.gd", [](ClassInfo& c) {
    c.test("test_three_hatches_are_tile_32", &TestPeepShow::test_three_hatches_are_tile_32);
    c.test("test_cabin_row_is_wall_and_holds_the_tablet", &TestPeepShow::test_cabin_row_is_wall_and_holds_the_tablet);
    c.test("test_is_hatch_only_in_mubrak", &TestPeepShow::test_is_hatch_only_in_mubrak);
    c.test("test_opened_positions_follow_the_original_formula", &TestPeepShow::test_opened_positions_follow_the_original_formula);
    c.test("test_coin_needs_at_least_one_gold", &TestPeepShow::test_coin_needs_at_least_one_gold);
    c.test("test_tablet_is_hidden_without_a_coin", &TestPeepShow::test_tablet_is_hidden_without_a_coin);
    c.test("test_open_hatch_reveals_the_tablet", &TestPeepShow::test_open_hatch_reveals_the_tablet);
    c.test("test_middle_hatch_shows_the_show_not_the_tablet", &TestPeepShow::test_middle_hatch_shows_the_show_not_the_tablet);
    c.test("test_map_data_restores_the_wall", &TestPeepShow::test_map_data_restores_the_wall);
    c.test("test_question_uses_the_original_print_lines", &TestPeepShow::test_question_uses_the_original_print_lines);
    c.test("test_no_answer_returns_without_a_word", &TestPeepShow::test_no_answer_returns_without_a_word);
    c.test("test_yes_without_gold_returns_without_a_word", &TestPeepShow::test_yes_without_gold_returns_without_a_word);
    c.test("test_yes_costs_one_gold_and_grants_the_view", &TestPeepShow::test_yes_costs_one_gold_and_grants_the_view);
    c.test("test_second_answer_is_ignored", &TestPeepShow::test_second_answer_is_ignored);
    c.test("test_controller_wires_the_hatch_before_the_npc_lookup", &TestPeepShow::test_controller_wires_the_hatch_before_the_npc_lookup);
    c.test("test_mubrak_tile_43_carries_the_tablet_glyph", &TestPeepShow::test_mubrak_tile_43_carries_the_tablet_glyph);
    c.test("test_tile_table_overrides_are_city_specific", &TestPeepShow::test_tile_table_overrides_are_city_specific);
    c.test("test_two_blank_lines_follow_the_answer", &TestPeepShow::test_two_blank_lines_follow_the_answer);
});

}  // namespace ddd
