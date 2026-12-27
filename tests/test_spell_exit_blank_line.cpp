// Uebersetzt aus tests/test_spell_exit_blank_line.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"

namespace ddd {

// Abweichung Nr. 304 — **vor der Haelfte der Zauberausgaenge steht eine
// Leerzeile.**
//
// Am laufenden Original gemessen (2026-09-14 und 2026-09-15, Ablaufvergleich
// J), zwoelfmal: sechs Ausgaenge auf der Weltkarte (`ddd.twna`) und
// dieselben sechs im Dungeon (`ddd.twnm`, Schatzhoehle). Gelesen wurde
// jeweils der Bildschirmspeicher, Spalten 24-39.
//
// ```
// ▶ZAUBERSPRUCH              ▶ZAUBERSPRUCH
// -WELCHER? B                -WELCHER? C
// GIFT NEUTRAL.              SCHUTZSCHILD
// DU KONZENTRIERST           KANNST DU NICHT!
// DICH...
// (LEERZEILE)                ▶ZAUBERSPRUCH
// ES GELINGT!                -WELCHER? B
//                            GIFT NEUTRAL.
//                            ZU WENIG
//                            INGREDENZIEN!
// ```
//
// ## Die Regel, und sie steht woertlich in der Quelle
//
// Der Unterschied ist ein einzelnes **fuehrendes `SYS5681`**:
//
// | Ausgang | Weltkarte | Dungeon | Leerzeile |
// |---|---|---|---|
// | `WOZU JETZT?`      | 302 `SYS5681:PRINT…` | 4060 `SYS5681:PRINT…` | **ja** |
// | `NICHT GENUG`      | 303 `SYS5681:PRINT…` | 4085 `SYS5681:PRINT…` | **ja** |
// | `GELINGT NICHT!`   | 304 `SYS5681:SYS6041:PRINT…` | 4090 dito | **ja** |
// | `ES GELINGT!`      | 306 `SYS5681:PRINT…` | 4110 `SYS5681:PRINT…` | **ja** |
// | `KANNST DU NICHT!` | 296 `PRINT…`         | 4042 `PRINT…`         | **nein** |
// | `ZU WENIG`         | 298 `PRINT…`         | 4045 `PRINT…`         | **nein** |
//
// Warum ein `SYS5681` eine Leerzeile ergibt: es rueckt eine Zeile vor,
// `PRINT` schreibt auf die aktuelle. Sowohl Z. 295/4040 (nach dem
// Zaubernamen) als auch Z. 299/4046 (nach `DICH...`) enden bereits auf
// `SYS5681` — der Cursor steht also schon auf einer frischen Zeile, und ein
// ZWEITES laesst sie leer stehen.
//
// ## Die Ausnahme
//
// Der Magierorden (`twnk` Z. 3000-3028) ist ausdruecklich ANDERS gebaut: er
// zieht Astral und Zutaten ab, BEVOR er die Konzentrationsmeldung druckt
// (Z. 3012/3014 vor Z. 3016), und **keiner** seiner Ausgaenge hat ein
// fuehrendes `SYS5681`. Dort gibt es die Leerzeile nirgends.
class TestSpellExitBlankLine : public McpTestSuite {
    DDD_CLASS(TestSpellExitBlankLine, McpTestSuite)
public:
    static constexpr Int MAG_LICHT = 1;
    static constexpr Int GIFT_NEUTRAL = 2;
    static constexpr Int WUNDERHEILUNG = 4;
    static constexpr Int BANNBRECHER = 5;

    String suite_name() override;
    Ref<CharacterData> _character(TypedArray<Int> spell_ids, Int astral = 100, Int charisma = 20, Int ingredients = 9);
    TypedArray<String> _cast(Ref<CharacterData> character, String usage_context, Int keycode);
    void test_wozu_jetzt_stands_behind_a_blank_line_on_the_world_map();
    void test_wozu_jetzt_stands_behind_a_blank_line_in_the_dungeon();
    void test_insufficient_astral_stands_behind_a_blank_line();
    void test_a_failed_roll_stands_behind_a_blank_line();
    void test_a_successful_cast_stands_behind_a_blank_line();
    void test_an_unknown_spell_gets_no_blank_line();
    void test_missing_ingredients_get_no_blank_line();
    void test_the_magic_order_has_no_blank_line_anywhere();
    void test_the_magic_order_rejections_have_no_blank_line();
};

String TestSpellExitBlankLine::suite_name() {
    return "spell_exit_blank_line"_s;
}

Ref<CharacterData> TestSpellExitBlankLine::_character(TypedArray<Int> spell_ids, Int astral, Int charisma, Int ingredients) {
    Ref<CharacterData> character = make<CharacterData>();
    character->known_spell_ids = spell_ids;
    character->astral_energy = astral;
    character->astral_energy_max = 100;
    character->charisma = charisma;
    character->vitality = 50;
    character->vitality_max = 99;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, ingredients);
    }
    return character;
}

// Ein Buchstabe im Zaubermenue des angegebenen Kontextes.
TypedArray<String> TestSpellExitBlankLine::_cast(Ref<CharacterData> character, String usage_context, Int keycode) {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, usage_context);
    return conversation->handle_keycode(keycode);
}

// --- Die vier Ausgaenge MIT Leerzeile ----------------------------------------

// Z. 302 `SYS5681:PRINT"{96}WOZU JETZT?{13}"`, erreicht ueber Z. 295
// `IFJ=1ORJ=5GOTO302`. Auf der Weltkarte gemessen mit `A` (MAG. LICHT).
void TestSpellExitBlankLine::test_wozu_jetzt_stands_behind_a_blank_line_on_the_world_map() {
    Ref<CharacterData> character = _character(array_of<Int>({MAG_LICHT}));
    assert_eq(_cast(character, SpellCastingService::CONTEXT_WORLD, KEY_A), array_of<String>({"MAG. LICHT"_s, ""_s, "WOZU JETZT?"_s}));
}

// Z. 4060, dieselbe Zeile. Im Dungeon ist MAG. LICHT ausdruecklich NICHT
// gesperrt (Z. 4041 nennt 5, 8, 12, 13, 16) — gemessen wurde dort mit `E`
// (BANNBRECHER).
void TestSpellExitBlankLine::test_wozu_jetzt_stands_behind_a_blank_line_in_the_dungeon() {
    Ref<CharacterData> character = _character(array_of<Int>({BANNBRECHER}));
    assert_eq(_cast(character, SpellCastingService::CONTEXT_DUNGEON, KEY_E), array_of<String>({"BANNBRECHER"_s, ""_s, "WOZU JETZT?"_s}));
}

// Z. 303/4085 `SYS5681:PRINT"NICHT GENUG":SYS5681:PRINT"ASTRALENERGIE!"`.
// Die Astralpruefung steht hinter der Konzentrationsmeldung (Z. 307/4150),
// der Vorspann ist also schon gedruckt.
void TestSpellExitBlankLine::test_insufficient_astral_stands_behind_a_blank_line() {
    for (String usage_context : array_of<String>({SpellCastingService::CONTEXT_WORLD, SpellCastingService::CONTEXT_DUNGEON})) {
        Ref<CharacterData> character = _character(array_of<Int>({GIFT_NEUTRAL}), 1);
        assert_eq(
            _cast(character, usage_context, KEY_B),
            array_of<String>({"GIFT NEUTRAL."_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "NICHT GENUG"_s, "ASTRALENERGIE!"_s}),
            "Kontext %s"_s % usage_context);
    }
}

// Z. 304/4090 `SYS5681:SYS6041:PRINT"GELINGT NICHT!"`. Charisma 0 laesst
// jeden Wurf misslingen (`IFFNR(20)>CH`), das braucht keinen Startwert fuer
// den Wuerfler.
void TestSpellExitBlankLine::test_a_failed_roll_stands_behind_a_blank_line() {
    for (String usage_context : array_of<String>({SpellCastingService::CONTEXT_WORLD, SpellCastingService::CONTEXT_DUNGEON})) {
        Ref<CharacterData> character = _character(array_of<Int>({GIFT_NEUTRAL}), 100, 0);
        assert_eq(
            _cast(character, usage_context, KEY_B),
            array_of<String>({"GIFT NEUTRAL."_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "GELINGT NICHT!"_s}),
            "Kontext %s"_s % usage_context);
    }
}

// Z. 306/4110 `SYS5681:PRINT"{9F}ES GELINGT!{13}"`. Charisma 20 laesst jeden
// Wurf gelingen (`FNR(20)` liefert hoechstens 20).
void TestSpellExitBlankLine::test_a_successful_cast_stands_behind_a_blank_line() {
    for (String usage_context : array_of<String>({SpellCastingService::CONTEXT_WORLD, SpellCastingService::CONTEXT_DUNGEON})) {
        Ref<CharacterData> character = _character(array_of<Int>({GIFT_NEUTRAL}));
        assert_eq(
            _cast(character, usage_context, KEY_B),
            array_of<String>({"GIFT NEUTRAL."_s, "DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "ES GELINGT!"_s}),
            "Kontext %s"_s % usage_context);
    }
}

// --- Die zwei Ausgaenge OHNE Leerzeile ---------------------------------------
//
// Ohne diese beiden waere das Pruefmass wertlos: eine Leerzeile, die man
// ueberall einzieht, bestaende jede Pruefung der vier Tests oben.

// Z. 296/4042 `PRINT"{96}KANNST DU NICHT!{13}"` — kein fuehrendes `SYS5681`.
void TestSpellExitBlankLine::test_an_unknown_spell_gets_no_blank_line() {
    for (String usage_context : array_of<String>({SpellCastingService::CONTEXT_WORLD, SpellCastingService::CONTEXT_DUNGEON})) {
        Ref<CharacterData> character = _character(array_of<Int>({GIFT_NEUTRAL}));
        assert_eq(
            _cast(character, usage_context, KEY_D), array_of<String>({"WUNDERHEILUNG"_s, "KANNST DU NICHT!"_s}),
            "Kontext %s"_s % usage_context);
    }
}

// Z. 298/4045 `PRINT"{96}ZU WENIG{13}":SYS5681:PRINT"INGREDENZIEN!{13}"` —
// das `SYS5681` steht ZWISCHEN den beiden Zeilen, nicht davor.
void TestSpellExitBlankLine::test_missing_ingredients_get_no_blank_line() {
    for (String usage_context : array_of<String>({SpellCastingService::CONTEXT_WORLD, SpellCastingService::CONTEXT_DUNGEON})) {
        Ref<CharacterData> character = _character(array_of<Int>({GIFT_NEUTRAL}), 100, 20, 0);
        assert_eq(
            _cast(character, usage_context, KEY_B), array_of<String>({"GIFT NEUTRAL."_s, "ZU WENIG"_s, "INGREDENZIEN!"_s}),
            "Kontext %s"_s % usage_context);
    }
}

// --- Die Ausnahme: der Magierorden -------------------------------------------

// `twnk` Z. 3016-3020:
//
//     3016 PRINT"{81}DU KONZENTRIERST{13}":SYS5681:PRINT"DICH...{13}
//     3018 SYS5681:IFRND(TI)*20+1>CHTHENPRINT"{96}GELINGT NICHT!{13}":GOTO100
//     3020 PRINT"{9F}ES GELINGT!{13}"
//
// Das `SYS5681` in Z. 3018 folgt unmittelbar auf das `{13}` von Z. 3016 und
// faellt damit mit ihm zu EINEM Umbruch zusammen; `ES GELINGT!` in Z. 3020
// hat ueberhaupt keines. Am Sonderort steht also nirgends eine Leerzeile —
// und der Zaubername fehlt dort ebenfalls (Z. 3000 nennt ihn im Fliesstext).
void TestSpellExitBlankLine::test_the_magic_order_has_no_blank_line_anywhere() {
    Ref<CharacterData> character = _character(array_of<Int>({BANNBRECHER}), 100, 21);
    Ref<SpellCastRequest> request = make<SpellCastRequest>();
    request->spell_id = BANNBRECHER;
    request->caster_id = "player"_s;
    request->usage_context = SpellCastingService::CONTEXT_MAGIC_ORDER;
    request->astral_before = character->astral_energy;
    request->known_spell_ids = character->known_spell_ids.duplicate();
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(request, character, make<RandomNumberGenerator>());
    assert_true(result->success, "mit CHARME 21 kann er nicht misslingen"_s);
    assert_eq(result->messages, array_of<String>({"DU KONZENTRIERST"_s, "DICH..."_s, "ES GELINGT!"_s}));
}

// Und die Abweisungen des Sonderorts genauso: Z. 3006/3008/3010 drucken
// ohne fuehrendes `SYS5681`.
void TestSpellExitBlankLine::test_the_magic_order_rejections_have_no_blank_line() {
    Ref<CharacterData> character = _character(TypedArray<Int>());
    Ref<SpellCastRequest> request = make<SpellCastRequest>();
    request->spell_id = BANNBRECHER;
    request->caster_id = "player"_s;
    request->usage_context = SpellCastingService::CONTEXT_MAGIC_ORDER;
    request->astral_before = character->astral_energy;
    request->known_spell_ids = character->known_spell_ids.duplicate();
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(request, character, make<RandomNumberGenerator>());
    assert_eq(result->blocked_reason, "spell_not_known"_s);
    assert_eq(result->messages, array_of<String>({"DU KANNST DEN"_s, "SPRUCH NICHT!"_s}));
}

static const ClassBinder<TestSpellExitBlankLine> binder_TestSpellExitBlankLine(
    "TestSpellExitBlankLine", "res://tests/test_spell_exit_blank_line.gd", [](ClassInfo& c) {
        c.test(
            "test_wozu_jetzt_stands_behind_a_blank_line_on_the_world_map",
            &TestSpellExitBlankLine::test_wozu_jetzt_stands_behind_a_blank_line_on_the_world_map);
        c.test(
            "test_wozu_jetzt_stands_behind_a_blank_line_in_the_dungeon",
            &TestSpellExitBlankLine::test_wozu_jetzt_stands_behind_a_blank_line_in_the_dungeon);
        c.test(
            "test_insufficient_astral_stands_behind_a_blank_line",
            &TestSpellExitBlankLine::test_insufficient_astral_stands_behind_a_blank_line);
        c.test("test_a_failed_roll_stands_behind_a_blank_line", &TestSpellExitBlankLine::test_a_failed_roll_stands_behind_a_blank_line);
        c.test(
            "test_a_successful_cast_stands_behind_a_blank_line",
            &TestSpellExitBlankLine::test_a_successful_cast_stands_behind_a_blank_line);
        c.test("test_an_unknown_spell_gets_no_blank_line", &TestSpellExitBlankLine::test_an_unknown_spell_gets_no_blank_line);
        c.test("test_missing_ingredients_get_no_blank_line", &TestSpellExitBlankLine::test_missing_ingredients_get_no_blank_line);
        c.test("test_the_magic_order_has_no_blank_line_anywhere", &TestSpellExitBlankLine::test_the_magic_order_has_no_blank_line_anywhere);
        c.test(
            "test_the_magic_order_rejections_have_no_blank_line",
            &TestSpellExitBlankLine::test_the_magic_order_rejections_have_no_blank_line);
    });

}  // namespace ddd
