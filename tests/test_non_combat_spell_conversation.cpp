// Uebersetzt aus tests/test_non_combat_spell_conversation.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/magic/ingredient_catalog.h"
#include "game/magic/ingredient_service.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

class TestNonCombatSpellConversation : public McpTestSuite {
    DDD_CLASS(TestNonCombatSpellConversation, McpTestSuite)
public:
    static constexpr Int WUNDERHEILUNG = 4;
    static constexpr Int BANNBRECHER = 5;

    String suite_name() override;
    Ref<CharacterData> _character(TypedArray<Int> spell_ids, Int astral = 100, Int charisma = 21);
    void test_open_and_abort_costs_nothing();
    void test_unknown_spell_is_blocked_without_astral_change();
    void test_wunderheilung_uses_three_digit_input();
    void test_wunderheilung_zero_spends_only_base_cost_after_success();
    void test_bannbrecher_special_requires_confirmation();
    void test_mag_licht_general_context_is_controlled_block();
    void test_mag_licht_lights_the_dungeon_for_hundred_steps();
    void test_a_combat_spell_outside_combat_still_costs_its_ingredients();
    void test_mag_licht_consumes_ingredients_from_the_original_mask();
    void test_mag_licht_is_blocked_in_dungeon_combat();
    void test_mag_licht_has_no_already_lit_block();
    void test_the_prompt_keeps_the_trailing_space_of_the_original_line();
    void test_the_pressed_letter_is_echoed_onto_the_prompt_line();
    void test_an_invalid_key_echoes_nothing();
    void test_a_blocked_spell_still_prints_its_name_first();
    void test_a_cast_prints_the_concentration_lines_before_the_outcome();
    void test_insufficient_astral_still_costs_the_ingredients();
    void test_an_unknown_spell_costs_no_ingredients();
    void test_wunderheilung_asks_only_after_the_roll_succeeded();
    void test_a_failed_wunderheilung_never_asks_for_an_amount();
    void test_the_three_digits_heal_without_a_further_message();
    void test_the_amount_field_fills_from_the_left();
    void test_backspace_clears_the_whole_amount();
    void test_backspace_on_an_empty_amount_does_nothing();
    bool _contains_line(TypedArray<String> lines, String needle);
    void test_the_letter_prompt_times_out_with_keiner();
    void test_the_heal_amount_prompt_never_times_out();
    void test_the_bannbrecher_confirmation_never_times_out();
};

String TestNonCombatSpellConversation::suite_name() {
    return "non_combat_spell_conversation"_s;
}

Ref<CharacterData> TestNonCombatSpellConversation::_character(TypedArray<Int> spell_ids, Int astral, Int charisma) {
    Ref<CharacterData> character = make<CharacterData>();
    character->known_spell_ids = spell_ids;
    character->astral_energy = astral;
    character->astral_energy_max = 100;
    character->charisma = charisma;
    character->vitality = 50;
    character->vitality_max = 99;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
    return character;
}

void TestNonCombatSpellConversation::test_open_and_abort_costs_nothing() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}), 30);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> messages = conversation->handle_keycode(KEY_ESCAPE);
    assert_true(messages.has("KEINER"_s));
    assert_eq(character->astral_energy, 30);
    assert_false(conversation->is_active);
}

void TestNonCombatSpellConversation::test_unknown_spell_is_blocked_without_astral_change() {
    Ref<CharacterData> character = _character(TypedArray<Int>(), 30);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> messages = conversation->handle_keycode(KEY_D);
    assert_true(messages.has("KANNST DU NICHT!"_s));
    assert_eq(character->astral_energy, 30);
}

void TestNonCombatSpellConversation::test_wunderheilung_uses_three_digit_input() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}), 50);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    conversation->handle_keycode(KEY_0);
    conversation->handle_keycode(KEY_1);
    conversation->handle_keycode(KEY_2);
    assert_eq(character->vitality, 62);
    assert_eq(character->astral_energy, 28);
    assert_false(conversation->is_active);
}

void TestNonCombatSpellConversation::test_wunderheilung_zero_spends_only_base_cost_after_success() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}), 50);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    conversation->handle_keycode(KEY_0);
    conversation->handle_keycode(KEY_0);
    conversation->handle_keycode(KEY_0);
    assert_eq(character->vitality, 50);
    assert_eq(character->astral_energy, 40);
}

void TestNonCombatSpellConversation::test_bannbrecher_special_requires_confirmation() {
    Ref<CharacterData> character = _character(array_of<Int>({BANNBRECHER}), 100);
    Ref<CityMapData> map_data = make<CityMapData>();
    map_data->city_id = "white_circle"_s;
    map_data->width = 35;
    map_data->height = 35;
    for (Int _i = 0; _i < 35; ++_i) {
        PackedInt32Array row;
        for (Int _j = 0; _j < 35; ++_j) {
            row.append(1);
        }
        map_data->tiles.append(row);
    }
    for (Int offset = 118; offset < 127; ++offset) {
        map_data->tiles[idiv(offset, map_data->width)].set(imod(offset, map_data->width), 0);
    }
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start_bannbrecher_special(character, "white_circle"_s, map_data);
    conversation->handle_keycode(KEY_J);
    assert_eq(map_data->tiles[3][13], 11);
    assert_eq(map_data->tiles[3][21], 11);
    assert_eq(character->astral_energy, 70);
    assert_false(conversation->is_active);
}

// Original twna Z. 295: `IFJ=1ORJ=5GOTO302` -- auf der Weltkarte ist MAG.
// LICHT vor jeder Pruefung gesperrt, also auch kostenlos.
void TestNonCombatSpellConversation::test_mag_licht_general_context_is_controlled_block() {
    Ref<CharacterData> character = _character(array_of<Int>({1}), 100);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> messages = conversation->handle_keycode(KEY_A);
    assert_true(messages.has("WOZU JETZT?"_s));
    assert_eq(character->astral_energy, 100);
}

// Original twnm/twnp Z. 4041 sperrt 5/8/12/13/16, NICHT ID 1; Z. 4120-4128
// setzt 2 Astral, Erfolgswurf gegen Charisma und dann `F=100`.
void TestNonCombatSpellConversation::test_mag_licht_lights_the_dungeon_for_hundred_steps() {
    Ref<CharacterData> character = _character(array_of<Int>({1}), 100);
    Ref<DungeonRuntimeState> dungeon_state = make<DungeonRuntimeState>();
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start(character, SpellCastingService::CONTEXT_DUNGEON, ""_s, nullptr, dungeon_state);
    TypedArray<String> messages = conversation->handle_keycode(KEY_A);
    assert_true(messages.has("ES GELINGT!"_s));
    assert_eq(character->astral_energy, 98);
    assert_eq(dungeon_state->light_remaining, 100);
    assert_true(DungeonLightService::is_lit(dungeon_state));
}

// Nr. 384: ein Kampfzauber ausserhalb des Kampfes scheitert erst in seiner
// eigenen Zeile (twna Z. 322, twnm Z. 4251 `IFKP=.`) -- die Zutaten sind weg,
// das Astral bleibt. Die vier Zauber aus Z. 4041 kosten im Dungeon nichts.
void TestNonCombatSpellConversation::test_a_combat_spell_outside_combat_still_costs_its_ingredients() {
    for (String context : array_of<String>({SpellCastingService::CONTEXT_WORLD, SpellCastingService::CONTEXT_DUNGEON})) {
        Ref<CharacterData> character = _character(array_of<Int>({3, 8}), 100);
        TypedArray<Int> before = character->ingredient_quantities.duplicate();
        Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
        conversation->start(character, context, ""_s, nullptr, make<DungeonRuntimeState>());
        assert_eq(
            conversation->handle_keycode(KEY_C),
            array_of<String>({"SCHUTZSCHILD"_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "WOZU JETZT?"_s}));
        assert_true(character->ingredient_quantities != before);
        assert_eq(character->astral_energy, 100);
    }
    Ref<CharacterData> hero = _character(array_of<Int>({8}), 100);
    TypedArray<Int> stock = hero->ingredient_quantities.duplicate();
    Ref<NonCombatSpellConversation> menu = make<NonCombatSpellConversation>();
    menu->start(hero, SpellCastingService::CONTEXT_DUNGEON, ""_s, nullptr, make<DungeonRuntimeState>());
    menu->handle_keycode(KEY_H);
    assert_eq(hero->ingredient_quantities, stock);
}

// Es gibt keinen zweiten Lichtzaehler mehr: ohne Dungeon-Lichtzustand
// bleibt der Zauber wirkungslos, statt heimlich am Charakter zu haengen.
void TestNonCombatSpellConversation::test_mag_licht_consumes_ingredients_from_the_original_mask() {
    Ref<CharacterData> character = _character(array_of<Int>({1}), 100);
    Ref<DungeonRuntimeState> dungeon_state = make<DungeonRuntimeState>();
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start(character, SpellCastingService::CONTEXT_DUNGEON, ""_s, nullptr, dungeon_state);
    conversation->handle_keycode(KEY_A);
    // MAG. LICHT verbraucht SCHWEFEL und ZIRBELKRAUT (G64-Maske $11); die
    // Referenzauflage nahm hier BLUTFLECHTE ($09) -- ihr eigener Rezepttext
    // nennt aber in beiden Auflagen "SCHWEFEL UND ZIRBELKRAUT"
    // (twnk Z. 2032/2033). Umgestellt 2026-08-23, siehe AGENTS.md.
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::SCHWEFEL), 8);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ZIRBELKRAUT), 8);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::BLUTFLECHTE), 9);
}

// Original twnm/twnp Z. 4121: `IFH=1GOTO4060` -- im Dungeonkampf `WOZU
// JETZT?`. Das passiert NACH dem Zutatenverbrauch (Z. 4047), aber vor dem
// Astralabzug (Z. 4124).
void TestNonCombatSpellConversation::test_mag_licht_is_blocked_in_dungeon_combat() {
    Ref<CharacterData> character = _character(array_of<Int>({1}), 100);
    Ref<DungeonRuntimeState> dungeon_state = make<DungeonRuntimeState>();
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start(character, SpellCastingService::CONTEXT_DUNGEON, ""_s, nullptr, dungeon_state, true);
    TypedArray<String> messages = conversation->handle_keycode(KEY_A);
    assert_true(messages.has("WOZU JETZT?"_s));
    assert_eq(messages, array_of<String>({"MAG. LICHT"_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "WOZU JETZT?"_s}));
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::SCHWEFEL), 8);
    assert_eq(conversation->state->last_result->blocked_reason, "magic_light_in_dungeon_combat"_s);
    assert_eq(character->astral_energy, 100);
    assert_eq(dungeon_state->light_remaining, 0);
}

// Keine "ist doch schon hell"-Sperre (Analyse Abschnitt 2.3): der Zauber
// laeuft auch bei brennender Fackel durch und setzt den Zaehler neu.
void TestNonCombatSpellConversation::test_mag_licht_has_no_already_lit_block() {
    Ref<CharacterData> character = _character(array_of<Int>({1}), 100);
    Ref<DungeonRuntimeState> dungeon_state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_torch(dungeon_state);
    dungeon_state->light_remaining = 12;
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start(character, SpellCastingService::CONTEXT_DUNGEON, ""_s, nullptr, dungeon_state);
    TypedArray<String> messages = conversation->handle_keycode(KEY_A);
    assert_true(messages.has("ES GELINGT!"_s));
    assert_eq(dungeon_state->light_remaining, 100);
}

// --- Was das Original vor jeder Pruefung druckt ---

// Z. 291/4000: `PRINT"ZAUBERSPRUCH":SYS5681:PRINT"{9E}-WELCHER? "`. Der
// Leerraum gehoert zur Originalzeile UND ist der Farbschluessel in
// IngameScreen._LINE_COLOR_OVERRIDES -- ohne ihn bleibt die Zeile weiss.
void TestNonCombatSpellConversation::test_the_prompt_keeps_the_trailing_space_of_the_original_line() {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    TypedArray<String> lines = conversation->start(_character(array_of<Int>({1})), SpellCastingService::CONTEXT_DUNGEON);
    assert_eq(lines, array_of<String>({"ZAUBERSPRUCH"_s, "-WELCHER? "_s}));
    assert_true(IngameScreen::_LINE_COLOR_OVERRIDES().has(lines[1]), "die Eingabeaufforderung muss gelb sein"_s);
}

// Z. 295/4040 `PRINTU$;` -- der gedrueckte Buchstabe haengt sich an die
// stehende Eingabezeile. Er ist deshalb KEINE eigene Meldungszeile.
void TestNonCombatSpellConversation::test_the_pressed_letter_is_echoed_onto_the_prompt_line() {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(_character(array_of<Int>({1})), SpellCastingService::CONTEXT_DUNGEON);
    conversation->handle_keycode(KEY_A);
    assert_eq(conversation->state->pending_echo, "A"_s);
}

// Eine ungueltige Taste ergibt "KEINER" (Z. 294/4030) -- und keinen
// Widerhall, denn das Original druckt `U$` erst hinter der Bereichspruefung.
void TestNonCombatSpellConversation::test_an_invalid_key_echoes_nothing() {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(_character(array_of<Int>({1})), SpellCastingService::CONTEXT_DUNGEON);
    TypedArray<String> lines = conversation->handle_keycode(KEY_1);
    assert_eq(lines, array_of<String>({"KEINER"_s}));
    assert_eq(conversation->state->pending_echo, ""_s);
}

// Z. 295/4040 druckt den Zaubernamen auf eine eigene Zeile, VOR jeder
// Pruefung -- auch ein abgewiesener Zauber wird also erst genannt.
void TestNonCombatSpellConversation::test_a_blocked_spell_still_prints_its_name_first() {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    // MAG. LICHT ist ausserhalb des Dungeons gesperrt (twna Z. 295).
    conversation->start(_character(array_of<Int>({1})), SpellCastingService::CONTEXT_WORLD);
    // Die Leerzeile dazwischen ist Nr. 304 -- Z. 302 beginnt mit einem
    // zweiten `SYS5681`.
    assert_eq(conversation->handle_keycode(KEY_A), array_of<String>({"MAG. LICHT"_s, ""_s, "WOZU JETZT?"_s}));
}

// Z. 299/4046: die zwei Konzentrationszeilen stehen zwischen Zutatenpruefung
// und Zutatenverbrauch -- also vor JEDEM Ausgang, den der Zauber danach
// nimmt.
void TestNonCombatSpellConversation::test_a_cast_prints_the_concentration_lines_before_the_outcome() {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(7);
    Ref<CharacterData> character = _character(array_of<Int>({2}));
    character->charisma = 20;
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> lines = conversation->handle_keycode(KEY_B);
    assert_eq(lines[0], "GIFT NEUTRAL."_s);
    assert_eq(lines[1], "DU KONZENTRIERST"_s);
    assert_eq(lines[2], "DICH..."_s);
    // Nr. 304: Z. 306 beginnt mit einem zweiten `SYS5681` -- dazwischen
    // steht eine Leerzeile.
    assert_eq(lines[3], ""_s);
    assert_eq(lines[4], "ES GELINGT!"_s);
}

// Z. 4047 verbraucht die Zutaten VOR der Sprungtabelle -- also vor der
// Astralpruefung in Z. 4085/303. Wer zu wenig Astral hat, verliert sie
// trotzdem, und die Konzentrationsmeldung stand schon da.
void TestNonCombatSpellConversation::test_insufficient_astral_still_costs_the_ingredients() {
    Ref<CharacterData> character = _character(array_of<Int>({2}));
    character->astral_energy = 1;
    TypedArray<Int> required = IngredientService::required_for_spell(2);
    assert_false(required.is_empty(), "GIFT NEUTRAL. braucht Zutaten"_s);
    Int before = character->get_ingredient_quantity(required[0]);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> lines = conversation->handle_keycode(KEY_B);
    // Die Leerzeile ist Nr. 304 (Z. 303 `SYS5681:PRINT"NICHT GENUG"`).
    assert_eq(lines, array_of<String>({"GIFT NEUTRAL."_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "NICHT GENUG"_s, "ASTRALENERGIE!"_s}));
    assert_eq(character->get_ingredient_quantity(required[0]), before - 1);
    assert_eq(character->astral_energy, 1, "Astral wird dabei NICHT abgezogen"_s);
}

// Gegenprobe zur Reihenfolge: was VOR der Konzentrationsmeldung abgewiesen
// wird (Z. 4042 Kenntnis), kostet weiterhin nichts.
void TestNonCombatSpellConversation::test_an_unknown_spell_costs_no_ingredients() {
    Ref<CharacterData> character = _character(array_of<Int>({2}));
    TypedArray<Int> required = IngredientService::required_for_spell(4);
    assert_false(required.is_empty());
    Int before = character->get_ingredient_quantity(required[0]);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> lines = conversation->handle_keycode(KEY_D);
    assert_eq(lines, array_of<String>({"WUNDERHEILUNG"_s, "KANNST DU NICHT!"_s}));
    assert_eq(character->get_ingredient_quantity(required[0]), before);
}

// --- WUNDERHEILUNG fragt erst nach dem Wurf ---

// Z. 4200-4202 (bzw. `twna` Z. 312-314): erst `GOSUB4100` (10 Astral ab),
// dann `IFFNR(20)>CHGOTO4090`, und ERST hinter `GOSUB4110` ("ES GELINGT!")
// kommt `-WIEVIEL?`. Der Port hat frueher zuerst gefragt.
void TestNonCombatSpellConversation::test_wunderheilung_asks_only_after_the_roll_succeeded() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}));
    character->vitality = 10;
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(7);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> lines = conversation->handle_keycode(KEY_D);
    assert_eq(lines, array_of<String>({"WUNDERHEILUNG"_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "ES GELINGT!"_s, "-WIEVIEL? 000"_s}));
    assert_eq(character->astral_energy, 90, "die 10 Basispunkte sind schon weg"_s);
    assert_true(conversation->is_active, "das Gespraech wartet jetzt auf die Ziffern"_s);
}

// Ein misslungener Wurf fragt gar nicht mehr -- die Meldung endet auf
// "GELINGT NICHT!" (Z. 4090), und das Gespraech ist zu.
void TestNonCombatSpellConversation::test_a_failed_wunderheilung_never_asks_for_an_amount() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}), 100, 1);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(3);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> lines = conversation->handle_keycode(KEY_D);
    assert_eq(lines[lines.size() - 1], "GELINGT NICHT!"_s);
    assert_false(_contains_line(lines, "-WIEVIEL?"_s));
    assert_false(conversation->is_active);
    assert_eq(character->astral_energy, 90, "die 10 Basispunkte sind trotzdem weg"_s);
}

// Die drei Ziffern heilen danach ohne weitere Meldung (Z. 4218/4220 drucken
// nichts, Z. 4214 ist nur der Klang). Zurueck kommt nur die fertige
// Mengenzeile selbst -- Z. 4210 `PRINT"{05}"U$;` druckt auch die dritte
// Ziffer (Abweichung Nr. 305; bis dahin kam hier `[]`, und auf dem Schirm
// blieb die Zeile nach der zweiten Ziffer stehen).
void TestNonCombatSpellConversation::test_the_three_digits_heal_without_a_further_message() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}));
    character->vitality = 10;
    character->vitality_max = 99;
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(7);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    conversation->handle_keycode(KEY_0);
    conversation->handle_keycode(KEY_1);
    assert_eq(conversation->handle_keycode(KEY_2), array_of<String>({"-WIEVIEL? 012"_s}));
    assert_false(conversation->is_active);
    assert_eq(character->vitality, 22, "12 Punkte geheilt"_s);
    assert_eq(character->astral_energy, 78, "10 Grundkosten plus 12 Punkte"_s);
}

// Z. 4204/4210: die Nullen stehen schon da, die getippte Ziffer ueberschreibt
// sie von LINKS. Nach der ersten Ziffer steht `700`, nicht `007` -- sonst
// wuerde die Anzeige der Gewichtung `10^(2-I)` aus Z. 4210 widersprechen.
void TestNonCombatSpellConversation::test_the_amount_field_fills_from_the_left() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}));
    character->vitality = 10;
    character->vitality_max = 99;
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(7);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    assert_eq(conversation->handle_keycode(KEY_7), array_of<String>({"-WIEVIEL? 700"_s}));
    assert_eq(conversation->handle_keycode(KEY_1), array_of<String>({"-WIEVIEL? 710"_s}));
}

// Z. 4206 `IFU$=CHR$(20)THENPRINTLEFT$("{9D}{9D}",I);:GOTO4204` -- das
// Sprungziel setzt `J=0` und startet `FORI=0TO2` neu. Die Ruecktaste loescht
// also die ganze Zahl, nicht die letzte Ziffer.
void TestNonCombatSpellConversation::test_backspace_clears_the_whole_amount() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}));
    character->vitality = 10;
    character->vitality_max = 99;
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(7);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    conversation->handle_keycode(KEY_1);
    conversation->handle_keycode(KEY_2);
    assert_eq(conversation->handle_keycode(KEY_BACKSPACE), array_of<String>({"-WIEVIEL? 000"_s}));
    assert_true(conversation->is_active, "die Abfrage laeuft weiter, sie beginnt nur von vorn"_s);
    // Danach zaehlen wieder drei frische Ziffern: 012 statt 12 + eine dritte.
    conversation->handle_keycode(KEY_0);
    conversation->handle_keycode(KEY_1);
    conversation->handle_keycode(KEY_2);
    assert_false(conversation->is_active);
    assert_eq(character->vitality, 22, "12 Punkte geheilt"_s);
}

// Auf leerem Feld ist die Ruecktaste folgenlos -- Z. 4206 springt zwar nach
// Z. 4204, aber dort steht schon `000`.
void TestNonCombatSpellConversation::test_backspace_on_an_empty_amount_does_nothing() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}));
    character->vitality = 10;
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(7);
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    assert_eq(conversation->handle_keycode(KEY_BACKSPACE), TypedArray<String>());
    assert_true(conversation->is_active);
}

bool TestNonCombatSpellConversation::_contains_line(TypedArray<String> lines, String needle) {
    for (String line : lines) {
        if (line.contains(needle)) {
            return true;
        }
    }
    return false;
}

// --- Zeitablauf der Buchstabenabfrage (twna Z. 292, Nr. 100) -------------
//
//     291 PRINT"ZAUBERSPRUCH":SYS5681:PRINT"-WELCHER? ";:Z=0
//     292 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO292
//     294 PRINT"KEINER":RETURN
//
// `Z=Z+1` steht in DERSELBEN Zeile wie das Sprungziel -- der Zähler läuft
// also wirklich hoch. Nach 600 Durchläufen antwortet die Abfrage "KEINER",
// ganz ohne Tastendruck.

void TestNonCombatSpellConversation::test_the_letter_prompt_times_out_with_keiner() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}), 30);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    TypedArray<String> messages = conversation->timeout();
    assert_true(messages.has("KEINER"_s), "Z. 294"_s);
    assert_false(conversation->is_active);
    assert_eq(character->astral_energy, 30, "der Zeitablauf kostet keine Astralenergie"_s);
}

// Bewegliches Prüfmaß: die Mengenabfrage der WUNDERHEILUNG (Z. 315-318)
// hat KEINEN Zähler -- `GETU$:IFU$<"0"ORU$>"9"GOTO316` springt auf sich
// selbst. Sie darf deshalb nicht ablaufen.
void TestNonCombatSpellConversation::test_the_heal_amount_prompt_never_times_out() {
    Ref<CharacterData> character = _character(array_of<Int>({WUNDERHEILUNG}), 100, 20);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    assert_eq(
        conversation->state->mode, NonCombatSpellConversationState::Mode::AWAITING_HEAL_AMOUNT, "Vorbedingung: die Mengenabfrage steht"_s);
    TypedArray<String> messages = conversation->timeout();
    assert_true(messages.is_empty(), "Z. 316 hat keinen Zaehler"_s);
    assert_true(conversation->is_active, "die Abfrage bleibt stehen"_s);
}

// Und die Ja/Nein-Abfrage des Bannbrechers (Z. 3004 -> `GOSUB970`,
// `971 GETU$:...:GOTO971`) genauso.
void TestNonCombatSpellConversation::test_the_bannbrecher_confirmation_never_times_out() {
    Ref<CharacterData> character = _character(array_of<Int>({BANNBRECHER}), 100);
    Ref<CityMapData> map_data = make<CityMapData>();
    map_data->city_id = "white_circle"_s;
    map_data->width = 35;
    map_data->height = 35;
    for (Int _i = 0; _i < 35; ++_i) {
        PackedInt32Array row;
        for (Int _j = 0; _j < 35; ++_j) {
            row.append(1);
        }
        map_data->tiles.append(row);
    }
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start_bannbrecher_special(character, "white_circle"_s, map_data);
    assert_eq(
        conversation->state->mode, NonCombatSpellConversationState::Mode::BANNBRECHER_CONFIRMATION,
        "Vorbedingung: die Ja/Nein-Abfrage steht"_s);
    TypedArray<String> messages = conversation->timeout();
    assert_true(messages.is_empty());
    assert_true(conversation->is_active);
}

static const ClassBinder<TestNonCombatSpellConversation> binder_TestNonCombatSpellConversation(
    "TestNonCombatSpellConversation", "res://tests/test_non_combat_spell_conversation.gd", [](ClassInfo& c) {
        c.test("test_open_and_abort_costs_nothing", &TestNonCombatSpellConversation::test_open_and_abort_costs_nothing);
        c.test(
            "test_unknown_spell_is_blocked_without_astral_change",
            &TestNonCombatSpellConversation::test_unknown_spell_is_blocked_without_astral_change);
        c.test("test_wunderheilung_uses_three_digit_input", &TestNonCombatSpellConversation::test_wunderheilung_uses_three_digit_input);
        c.test(
            "test_wunderheilung_zero_spends_only_base_cost_after_success",
            &TestNonCombatSpellConversation::test_wunderheilung_zero_spends_only_base_cost_after_success);
        c.test(
            "test_bannbrecher_special_requires_confirmation",
            &TestNonCombatSpellConversation::test_bannbrecher_special_requires_confirmation);
        c.test(
            "test_mag_licht_general_context_is_controlled_block",
            &TestNonCombatSpellConversation::test_mag_licht_general_context_is_controlled_block);
        c.test(
            "test_mag_licht_lights_the_dungeon_for_hundred_steps",
            &TestNonCombatSpellConversation::test_mag_licht_lights_the_dungeon_for_hundred_steps);
        c.test(
            "test_a_combat_spell_outside_combat_still_costs_its_ingredients",
            &TestNonCombatSpellConversation::test_a_combat_spell_outside_combat_still_costs_its_ingredients);
        c.test(
            "test_mag_licht_consumes_ingredients_from_the_original_mask",
            &TestNonCombatSpellConversation::test_mag_licht_consumes_ingredients_from_the_original_mask);
        c.test("test_mag_licht_is_blocked_in_dungeon_combat", &TestNonCombatSpellConversation::test_mag_licht_is_blocked_in_dungeon_combat);
        c.test("test_mag_licht_has_no_already_lit_block", &TestNonCombatSpellConversation::test_mag_licht_has_no_already_lit_block);
        c.test(
            "test_the_prompt_keeps_the_trailing_space_of_the_original_line",
            &TestNonCombatSpellConversation::test_the_prompt_keeps_the_trailing_space_of_the_original_line);
        c.test(
            "test_the_pressed_letter_is_echoed_onto_the_prompt_line",
            &TestNonCombatSpellConversation::test_the_pressed_letter_is_echoed_onto_the_prompt_line);
        c.test("test_an_invalid_key_echoes_nothing", &TestNonCombatSpellConversation::test_an_invalid_key_echoes_nothing);
        c.test(
            "test_a_blocked_spell_still_prints_its_name_first",
            &TestNonCombatSpellConversation::test_a_blocked_spell_still_prints_its_name_first);
        c.test(
            "test_a_cast_prints_the_concentration_lines_before_the_outcome",
            &TestNonCombatSpellConversation::test_a_cast_prints_the_concentration_lines_before_the_outcome);
        c.test(
            "test_insufficient_astral_still_costs_the_ingredients",
            &TestNonCombatSpellConversation::test_insufficient_astral_still_costs_the_ingredients);
        c.test("test_an_unknown_spell_costs_no_ingredients", &TestNonCombatSpellConversation::test_an_unknown_spell_costs_no_ingredients);
        c.test(
            "test_wunderheilung_asks_only_after_the_roll_succeeded",
            &TestNonCombatSpellConversation::test_wunderheilung_asks_only_after_the_roll_succeeded);
        c.test(
            "test_a_failed_wunderheilung_never_asks_for_an_amount",
            &TestNonCombatSpellConversation::test_a_failed_wunderheilung_never_asks_for_an_amount);
        c.test(
            "test_the_three_digits_heal_without_a_further_message",
            &TestNonCombatSpellConversation::test_the_three_digits_heal_without_a_further_message);
        c.test("test_the_amount_field_fills_from_the_left", &TestNonCombatSpellConversation::test_the_amount_field_fills_from_the_left);
        c.test("test_backspace_clears_the_whole_amount", &TestNonCombatSpellConversation::test_backspace_clears_the_whole_amount);
        c.test(
            "test_backspace_on_an_empty_amount_does_nothing",
            &TestNonCombatSpellConversation::test_backspace_on_an_empty_amount_does_nothing);
        c.test(
            "test_the_letter_prompt_times_out_with_keiner", &TestNonCombatSpellConversation::test_the_letter_prompt_times_out_with_keiner);
        c.test("test_the_heal_amount_prompt_never_times_out", &TestNonCombatSpellConversation::test_the_heal_amount_prompt_never_times_out);
        c.test(
            "test_the_bannbrecher_confirmation_never_times_out",
            &TestNonCombatSpellConversation::test_the_bannbrecher_confirmation_never_times_out);
    });

}  // namespace ddd
