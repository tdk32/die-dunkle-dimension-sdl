// Uebersetzt aus tests/test_ingredient_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/ingredient_catalog.h"
#include "game/magic/ingredient_service.h"

namespace ddd {

class TestIngredientService : public McpTestSuite {
    DDD_CLASS(TestIngredientService, McpTestSuite)
public:
    // Originaltabelle aus ddd.code.prg ab Ladeadresse $C540, gelesen ueber
    // PEEK(50495+J) fuer J=1..16 (twna Z. 297, twnm/twnp Z. 4044).
    //
    // UMGESTELLT 2026-08-23 auf die G64 (Projektregel in AGENTS.md). Die
    // Referenzauflage traegt hier
    //
    //     09 0C 14 0E B0 19 32 A2 05 49 11 13 34 38 A1 C1
    //
    // und vertauscht in zehn der sechzehn Masken BLUTFLECHTE (Bit 3) mit
    // ZIRBELKRAUT (Bit 4). Dass die G64 recht hat, zeigen die REZEPTTEXTE der
    // Magierorden, die in beiden Auflagen fast gleich lauten: sie decken sich
    // mit elf der sechzehn G64-Masken und nur mit fuenf der Referenzmasken.
    // Der deutlichste Fall ist SCHUTZSCHILD -- `twnk` Z. 2211-2212 nennt in
    // BEIDEN Auflagen "SCHWEFEL, GINSENG UND BLUTFLECHTE", und das ist die
    // G64-Maske $0D; die Referenzmaske $14 (Ginseng + Zirbelkraut) widerspricht
    // ihrem eigenen Text.
    static const TypedArray<Int>& ORIGINAL_SPELL_INGREDIENT_MASKS();

    String suite_name() override;
    void test_original_ingredient_order_and_names();
    void test_character_ingredient_quantities_are_capped();
    void test_consume_required_is_atomic_when_missing();
    void test_spell_ingredient_table_matches_original_bitmasks();
    void test_all_sixteen_spells_have_an_ingredient_entry();
    void test_the_two_similar_ingredients_sit_where_the_g64_puts_them();
    void test_bannbrecher_consumes_the_g64_ingredients();
    void test_bannbrecher_no_longer_accepts_the_reference_ingredient();
};

String TestIngredientService::suite_name() {
    return "ingredient_service"_s;
}

void TestIngredientService::test_original_ingredient_order_and_names() {
    assert_eq(IngredientCatalog::get_ingredient_name(0), "SCHWEFEL"_s);
    assert_eq(IngredientCatalog::get_ingredient_name(7), "ALRAUNE"_s);
}

void TestIngredientService::test_character_ingredient_quantities_are_capped() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 120);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ALRAUNE), 99);
    character->add_ingredient(IngredientCatalog::ALRAUNE, 5);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ALRAUNE), 99);
}

void TestIngredientService::test_consume_required_is_atomic_when_missing() {
    Ref<CharacterData> character = make<CharacterData>();
    // Eine der drei Zutaten des BANNBRECHERs, die anderen beiden fehlen.
    character->set_ingredient_quantity(IngredientCatalog::BLUTFLECHTE, 1);
    bool consumed = IngredientService::consume_required(character, 5);
    assert_false(consumed);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::BLUTFLECHTE), 1);
}

const TypedArray<Int>& TestIngredientService::ORIGINAL_SPELL_INGREDIENT_MASKS() {
    static const TypedArray<Int> value =
        array_of<Int>({0x11, 0x0C, 0x0D, 0x0E, 0xA8, 0x19, 0x2A, 0xA2, 0x05, 0x51, 0x09, 0x0B, 0x2C, 0x38, 0xA1, 0xC1});
    return value;
}

void TestIngredientService::test_spell_ingredient_table_matches_original_bitmasks() {
    for (Int index = 0, index_end = ORIGINAL_SPELL_INGREDIENT_MASKS().size(); index < index_end; ++index) {
        Int spell_id = index + 1;
        Int mask = ORIGINAL_SPELL_INGREDIENT_MASKS()[index];
        TypedArray<Int> expected;
        for (Int ingredient_id = 0; ingredient_id < IngredientCatalog::INGREDIENT_COUNT; ++ingredient_id) {
            if (((mask >> ingredient_id) & 1) != 0) {
                expected.append(ingredient_id);
            }
        }
        TypedArray<Int> actual = IngredientService::required_for_spell(spell_id);
        actual.sort();
        assert_eq(actual, expected, "Zauber %d, Maske $%02X"_s % array({spell_id, mask}));
    }
}

void TestIngredientService::test_all_sixteen_spells_have_an_ingredient_entry() {
    for (Int spell_id = 1; spell_id < 17; ++spell_id) {
        assert_false(IngredientService::required_for_spell(spell_id).is_empty(), "Zauber %d ohne Zutaten"_s % spell_id);
    }
}

// UMGEDREHT 2026-08-23: hier stand, dass die Zauber 1/2/4/10 BLUTFLECHTE
// und kein ZIRBELKRAUT brauchen -- das war die Referenzauflage. Mit den
// G64-Masken gilt es fuer 2 und 4 weiter, fuer 1 und 10 dagegen genau
// umgekehrt. Der Test bleibt stehen und prueft jetzt beide Richtungen; so
// faellt auf, wenn die Tabelle wieder kippt.
void TestIngredientService::test_the_two_similar_ingredients_sit_where_the_g64_puts_them() {
    for (Int spell_id : array_of<Int>({2, 4})) {
        TypedArray<Int> required = IngredientService::required_for_spell(spell_id);
        assert_true(required.has(IngredientCatalog::BLUTFLECHTE), "Zauber %d braucht BLUTFLECHTE"_s % spell_id);
        assert_false(required.has(IngredientCatalog::ZIRBELKRAUT), "Zauber %d braucht kein ZIRBELKRAUT"_s % spell_id);
    }
    // MAG. LICHT ($11) und GIFT U. GALLE ($51) andersherum -- ihre
    // Rezepttexte nennen in beiden Auflagen ZIRBELKRAUT.
    for (Int spell_id : array_of<Int>({1, 10})) {
        TypedArray<Int> required = IngredientService::required_for_spell(spell_id);
        assert_true(required.has(IngredientCatalog::ZIRBELKRAUT), "Zauber %d braucht ZIRBELKRAUT"_s % spell_id);
        assert_false(required.has(IngredientCatalog::BLUTFLECHTE), "Zauber %d braucht keine BLUTFLECHTE"_s % spell_id);
    }
}

// Der BANNBRECHER verbraucht in der G64 BLUTFLECHTE statt ZIRBELKRAUT
// (Maske $A8 statt $B0) -- und das deckt sich mit seinem eigenen
// Rezepttext, der in beiden Auflagen "BLUT-/FLECHTE, TOTEN-/BLUME UND DIE
// SELTENE ALRAUNE" lautet.
//
// Die drei Sonderdialoge (twnk/twnl/twnq Z. 3010) pruefen im Original fest
// PEEK(49340)/49341/49343 = Indizes 4/5/7 und wurden von der G64 beim
// Tausch uebersehen. Im Port faellt das nicht auf: er hat diese Pruefung
// nie getrennt gefuehrt, sondern liest die Maske
// (SpellCastingService.ingredients_sufficient ueber
// IngredientService.required_for_spell). Gepruefte und verbrauchte Zutat
// sind damit automatisch dieselbe.
void TestIngredientService::test_bannbrecher_consumes_the_g64_ingredients() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_ingredient_quantity(IngredientCatalog::BLUTFLECHTE, 1);
    character->set_ingredient_quantity(IngredientCatalog::TOTENBLUME, 1);
    character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 1);
    assert_true(IngredientService::consume_required(character, 5));
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::BLUTFLECHTE), 0);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::TOTENBLUME), 0);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ALRAUNE), 0);
}

// Gegenprobe: mit der Zutat der Referenzauflage gelingt er nicht mehr.
void TestIngredientService::test_bannbrecher_no_longer_accepts_the_reference_ingredient() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_ingredient_quantity(IngredientCatalog::ZIRBELKRAUT, 1);
    character->set_ingredient_quantity(IngredientCatalog::TOTENBLUME, 1);
    character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 1);
    assert_false(IngredientService::consume_required(character, 5));
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ZIRBELKRAUT), 1, "ein misslungener Verbrauch nimmt gar nichts"_s);
}

static const ClassBinder<TestIngredientService> binder_TestIngredientService(
    "TestIngredientService", "res://tests/test_ingredient_service.gd", [](ClassInfo& c) {
        c.test("test_original_ingredient_order_and_names", &TestIngredientService::test_original_ingredient_order_and_names);
        c.test("test_character_ingredient_quantities_are_capped", &TestIngredientService::test_character_ingredient_quantities_are_capped);
        c.test("test_consume_required_is_atomic_when_missing", &TestIngredientService::test_consume_required_is_atomic_when_missing);
        c.test(
            "test_spell_ingredient_table_matches_original_bitmasks",
            &TestIngredientService::test_spell_ingredient_table_matches_original_bitmasks);
        c.test(
            "test_all_sixteen_spells_have_an_ingredient_entry", &TestIngredientService::test_all_sixteen_spells_have_an_ingredient_entry);
        c.test(
            "test_the_two_similar_ingredients_sit_where_the_g64_puts_them",
            &TestIngredientService::test_the_two_similar_ingredients_sit_where_the_g64_puts_them);
        c.test("test_bannbrecher_consumes_the_g64_ingredients", &TestIngredientService::test_bannbrecher_consumes_the_g64_ingredients);
        c.test(
            "test_bannbrecher_no_longer_accepts_the_reference_ingredient",
            &TestIngredientService::test_bannbrecher_no_longer_accepts_the_reference_ingredient);
    });

}  // namespace ddd
