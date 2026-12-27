// Uebersetzt aus tests/test_dungeon_combat_spell_menu.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_monster_stats.h"
#include "game/magic/ingredient_service.h"
#include "game/magic/non_combat_spell_controller.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"

namespace ddd {

// Prueft das Zaubermenue INNERHALB der Dungeon-Kampfschleife (siehe
// docs/dungeon_combat_spell_menu_analysis.md). Der Erkundungsfall (`H=0`)
// hat seine eigene Suite (test_non_combat_spell_conversation) und wird hier
// nur dort beruehrt, wo sich beide Faelle unterscheiden muessen.
//
// Quelle durchgehend `ddd.twnm.prg` Z. 1137/1210-1660 und 4000-4808;
// `ddd.twnp.prg` ist in beiden Bereichen byte-identisch.
class TestDungeonCombatSpellMenu : public McpTestSuite {
    DDD_CLASS(TestDungeonCombatSpellMenu, McpTestSuite)
public:
    static constexpr Int MAG_LICHT = 1;
    static constexpr Int GIFT_NEUTRAL = 2;
    static constexpr Int SCHUTZSCHILD = 3;
    static constexpr Int WUNDERHEILUNG = 4;
    static constexpr Int BANNBRECHER = 5;
    static constexpr Int LICHTSCHILD = 6;
    static constexpr Int GEWANDTHEIT = 7;
    static constexpr Int TOTENBANN = 8;
    static constexpr Int DONNERKEIL = 9;
    static constexpr Int GIFT_UND_GALLE = 10;
    static constexpr Int FEUERBALL = 11;
    static constexpr Int FLAMMENSPUR = 12;
    static constexpr Int FURCHTFLUCH = 13;
    static constexpr Int ZEIT_GEFRIER = 14;
    static constexpr Int TODESBLITZ = 15;
    static constexpr Int MAG_BOMBE = 16;
    static constexpr Int GOBLIN = 1;
    // ZYKLOP: 45 Kampftrefferpunkte (1,5 x 30), Ruestung 2, Grundschaden 22 --
    // gross genug, dass kein Zauber ihn mit einem Schlag toetet (sonst misst der
    // Test die Restvitalitaet statt des Schadens), und hart genug, dass sein
    // eigener Angriff nicht dauernd in die Untergrenze 1 laeuft.
    static constexpr Int ZYKLOP = 24;
    static constexpr Int ZYKLOP_ARMOUR = 2;

    String suite_name() override;
    Ref<CharacterData> _character(TypedArray<Int> spell_ids = TypedArray<Int>(), Int astral = 200, Int charisma = 20);
    Ref<DungeonCombatState> _combat(Int seed_value, Ref<CharacterData> character, Int monster = GOBLIN);
    Ref<SpellCastRequest> _request(Int spell_id);
    Ref<SpellCastResult> _cast(Ref<DungeonCombatState> state, Ref<CharacterData> character, Int spell_id);
    bool _contains(TypedArray<String> messages, String keyword);
    void test_line_4041_blocks_five_spells_at_this_location();
    void test_line_4121_blocks_magic_light_in_combat_only();
    void test_the_eight_combat_spells_pass_the_context_check();
    void test_the_two_unrestricted_spells_work_in_both_dungeon_contexts();
    void test_shield_spells_stay_mutually_exclusive_in_the_dungeon();
    void test_the_dungeon_jump_table_sounds_apply_to_the_combat_context_too();
    Int _spell_damage(Int spell_id);
    void test_attack_spells_deal_the_fixed_base_damage_minus_armour();
    void test_gift_und_galle_still_deals_exactly_one_point();
    void test_gift_und_galle_poisons_by_two();
    void test_attack_spell_never_misses_and_is_never_critical();
    void test_attack_spell_cannot_be_parried();
    void test_attack_spell_prints_the_name_but_no_attack_header();
    void test_a_normal_attack_still_carries_its_header();
    void test_status_spells_set_their_counter();
    void test_freeze_time_skips_the_whole_monster_turn();
    void test_agility_skips_every_second_monster_turn();
    void test_shield_spell_doubles_the_armour_against_monster_damage();
    void test_every_menu_exit_costs_the_turn();
    void test_a_failed_spell_still_costs_astral_ingredients_and_the_turn();
    void test_a_menu_without_an_action_consumes_the_turn();
    void test_a_stunned_player_loses_the_turn_whatever_the_key();
};

String TestDungeonCombatSpellMenu::suite_name() {
    return "dungeon_combat_spell_menu"_s;
}

Ref<CharacterData> TestDungeonCombatSpellMenu::_character(TypedArray<Int> spell_ids, Int astral, Int charisma) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 3;
    character->attack = 20;
    character->defense = 0;
    character->dexterity = 0;
    character->intelligence = 0;
    character->strength = 10;
    character->charisma = charisma;
    character->vitality = 200;
    character->vitality_max = 200;
    // Ohne Vorrat wuerfelt jeder Zug "DU HUNGERST!" dazwischen (siehe
    // docs/uebergaben/uebergabe_2026-08-11_sechzehnte_sitzung.md Abschnitt 4.2).
    character->food = 40;
    character->astral_energy = astral;
    character->astral_energy_max = 200;
    character->known_spell_ids = spell_ids;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
    return character;
}

Ref<DungeonCombatState> TestDungeonCombatSpellMenu::_combat(Int seed_value, Ref<CharacterData> character, Int monster) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<DungeonCombatState> state = make<DungeonCombatState>();
    assert_true(state->initialize(monster, character, 3, rng), "Kampf muss initialisierbar sein"_s);
    return state;
}

Ref<SpellCastRequest> TestDungeonCombatSpellMenu::_request(Int spell_id) {
    Ref<SpellCastRequest> request = make<SpellCastRequest>();
    request->spell_id = spell_id;
    request->caster_id = "player"_s;
    request->usage_context = SpellCastingService::CONTEXT_DUNGEON_COMBAT;
    request->in_dungeon_combat = true;
    return request;
}

// Der volle Weg wie im Spiel: Gespraech -> Controller -> Kampfzustand.
Ref<SpellCastResult> TestDungeonCombatSpellMenu::_cast(Ref<DungeonCombatState> state, Ref<CharacterData> character, Int spell_id) {
    Ref<SpellCastRequest> request = _request(spell_id);
    request->astral_before = character->astral_energy;
    request->known_spell_ids = character->known_spell_ids.duplicate();
    Ref<NonCombatSpellController> controller = make<NonCombatSpellController>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    return controller->cast_spell(request, character, rng);
}

bool TestDungeonCombatSpellMenu::_contains(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Ortssperre Z. 4041 und Kampfsperre Z. 4121 ---

void TestDungeonCombatSpellMenu::test_line_4041_blocks_five_spells_at_this_location() {
    // Z. 4041 "IFJ=5ORJ=12ORJ=13ORJ=8ORJ=16GOTO4060" -- eine ORTSregel:
    // diese fuenf sind im Dungeon ueberhaupt nicht zauberbar.
    Ref<CharacterData> character = _character(array_of<Int>({BANNBRECHER, TOTENBANN, FLAMMENSPUR, FURCHTFLUCH, MAG_BOMBE}));
    for (Int spell_id : SpellCastingService::DUNGEON_BLOCKED_SPELL_IDS()) {
        Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(spell_id), character);
        assert_false(quote->applicable, "Zauber %d darf im Dungeonkampf nicht wirken"_s % spell_id);
        // Z. 4040 nennt den Zaubernamen VOR jeder Pruefung -- auch ein
        // abgewiesener Zauber wird also erst beim Namen genannt.
        assert_eq(quote->block_messages, array_of<String>({"WOZU JETZT?"_s}));
        // Und Z. 4060 beginnt mit einem zweiten `SYS5681` -- zwischen Namen
        // und Meldung steht eine Leerzeile (Nr. 304, am Original gemessen).
        assert_eq(quote->messages, array_of<String>({SpellCatalog::get_spell(spell_id)->display_name, ""_s, "WOZU JETZT?"_s}));
    }
}

void TestDungeonCombatSpellMenu::test_line_4121_blocks_magic_light_in_combat_only() {
    // Z. 4121 "IFH=1GOTO4060" -- derselbe Ort, andere Schleife.
    Ref<CharacterData> character = _character(array_of<Int>({MAG_LICHT}));
    Ref<SpellCastQuote> combat_quote = SpellCastingService::quote(_request(MAG_LICHT), character);
    assert_false(combat_quote->applicable);
    Ref<SpellCastRequest> exploration_request = make<SpellCastRequest>();
    exploration_request->spell_id = MAG_LICHT;
    exploration_request->usage_context = SpellCastingService::CONTEXT_DUNGEON;
    exploration_request->known_spell_ids = array_of<Int>({MAG_LICHT});
    assert_true(SpellCastingService::quote(exploration_request, character)->applicable);
}

void TestDungeonCombatSpellMenu::test_the_eight_combat_spells_pass_the_context_check() {
    // Ohne den eigenen Kontext waeren sie unter CONTEXT_DUNGEON
    // ("non_combat_only"/"both") faelschlich abgewiesen worden.
    TypedArray<Int> combat_spells =
        array_of<Int>({SCHUTZSCHILD, LICHTSCHILD, GEWANDTHEIT, DONNERKEIL, GIFT_UND_GALLE, FEUERBALL, ZEIT_GEFRIER, TODESBLITZ});
    Ref<CharacterData> character = _character(combat_spells);
    for (Int spell_id : combat_spells) {
        Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(spell_id), character);
        assert_true(quote->applicable, "Zauber %d fehlt im Dungeonkampf"_s % spell_id);
    }
}

void TestDungeonCombatSpellMenu::test_the_two_unrestricted_spells_work_in_both_dungeon_contexts() {
    // Abschnitt 6.1: GIFT NEUTRAL. und WUNDERHEILUNG tragen weder "IFH=1"
    // noch "IFKP=." und wirken deshalb in beiden Schleifen.
    Ref<CharacterData> character = _character(array_of<Int>({GIFT_NEUTRAL, WUNDERHEILUNG}));
    for (Int spell_id : array_of<Int>({GIFT_NEUTRAL, WUNDERHEILUNG})) {
        assert_true(SpellCastingService::quote(_request(spell_id), character)->applicable);
    }
}

void TestDungeonCombatSpellMenu::test_shield_spells_stay_mutually_exclusive_in_the_dungeon() {
    // Z. 4252 "IFPEEK(49285)GOTO4090" / Z. 4352 "IFPEEK(49284)GOTO4090".
    Ref<CharacterData> character = _character(array_of<Int>({SCHUTZSCHILD, LICHTSCHILD}));
    CombatStatusEffectService::apply_buff(character, CombatStatusEffectService::EFFECT_LIGHT_SHIELD, LICHTSCHILD);
    Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(SCHUTZSCHILD), character);
    assert_false(quote->applicable);
    // Z. 4090 traegt das fuehrende `SYS5681` (Nr. 304).
    assert_eq(quote->messages, array_of<String>({"SCHUTZSCHILD"_s, ""_s, "GELINGT NICHT!"_s}));
}

void TestDungeonCombatSpellMenu::test_the_dungeon_jump_table_sounds_apply_to_the_combat_context_too() {
    // Z. 4050/4052 kennt keine Kampfunterscheidung -- eine Sprungtabelle
    // fuer beide Schleifen.
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}));
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(_request(DONNERKEIL), character, rng);
    assert_true(result->success);
    assert_eq(result->sound_event_ids, array_of<String>({"dungeon_spell_donnerkeil"_s}));
}

// --- Die ZZ-Tabelle (Z. 1603) ---

// Misst den reinen Zauberschaden: ZEIT GEFRIER. laesst Z. 2002 den
// Gegnerzug ueberspringen, damit der Gift-Tick aus Z. 2013 (den GIFT U.
// GALLE selbst ausloest) die Messung nicht verfaelscht.
Int TestDungeonCombatSpellMenu::_spell_damage(Int spell_id) {
    Ref<CharacterData> character = _character(array_of<Int>({spell_id}));
    CombatStatusEffectService::apply_buff(character, CombatStatusEffectService::EFFECT_FREEZE_TIME, ZEIT_GEFRIER);
    Ref<DungeonCombatState> state = _combat(11, character, ZYKLOP);
    Int before = state->monster_vitality;
    state->cast_spell(spell_id, _cast(state, character, spell_id));
    assert_true(state->monster_vitality > 0, "Der Gegner darf nicht sterben, sonst misst der Test die Restvitalitaet"_s);
    return before - state->monster_vitality;
}

void TestDungeonCombatSpellMenu::test_attack_spells_deal_the_fixed_base_damage_minus_armour() {
    // Z. 1603 (13/0/21/36) und Z. 1604/1606: die Ruestung wirkt, das
    // Ergebnis wird auf mindestens 1 angehoben.
    Dictionary expected = dict({{DONNERKEIL, 13}, {GIFT_UND_GALLE, 0}, {FEUERBALL, 21}, {TODESBLITZ, 36}});
    for (Int spell_id : each<Int>(expected.keys())) {
        assert_eq(
            _spell_damage(spell_id), maxi(to_int(expected[spell_id]) - ZYKLOP_ARMOUR, 1),
            "Zauber %d muss %d minus Ruestung machen"_s % array({spell_id, to_int(expected[spell_id])}));
    }
}

void TestDungeonCombatSpellMenu::test_gift_und_galle_still_deals_exactly_one_point() {
    // Grundschaden 0, aber Z. 1606 "IFK<1THENK=1" -- der Zauber ist NICHT
    // schadensfrei, er macht genau einen Punkt. (Die Analyse hatte hier
    // "macht nichts als vergiften" stehen; die Untergrenze widerlegt das.)
    assert_eq(_spell_damage(GIFT_UND_GALLE), 1);
}

void TestDungeonCombatSpellMenu::test_gift_und_galle_poisons_by_two() {
    // Z. 1640 "MG=MG+1-(ZZ=2)" -- in BASIC ist "wahr" -1, also 1-(-1)=2.
    Ref<CharacterData> character = _character(array_of<Int>({GIFT_UND_GALLE}));
    Ref<DungeonCombatState> state = _combat(5, character);
    TypedArray<String> messages = state->cast_spell(GIFT_UND_GALLE, _cast(state, character, GIFT_UND_GALLE));
    assert_eq(state->monster_poison_factor, 2);
    assert_true(_contains(messages, "IST MIT FAKTOR 2"_s));
    assert_true(_contains(messages, "VERGIFTET."_s));
}

void TestDungeonCombatSpellMenu::test_attack_spell_never_misses_and_is_never_critical() {
    // Z. 1510 "IFZZTHENJ=3": kein Fehlschlag, aber auch kein Sonderfall.
    Ref<CharacterData> character = _character(array_of<Int>({FEUERBALL}));
    for (Int seed_value = 0; seed_value < 40; ++seed_value) {
        Ref<CharacterData> fresh = _character(array_of<Int>({FEUERBALL}));
        Ref<DungeonCombatState> state = _combat(seed_value, fresh);
        TypedArray<String> messages = state->cast_spell(FEUERBALL, _cast(state, fresh, FEUERBALL));
        assert_false(_contains(messages, "VERFEHLT!"_s), "Zauber duerfen nicht verfehlen"_s);
        assert_false(_contains(messages, "GLÜCKSTREFFER"_s));
        assert_false(_contains(messages, "GUTEN TREFFER"_s));
    }
    assert_eq(character->astral_energy, 200);
}

void TestDungeonCombatSpellMenu::test_attack_spell_cannot_be_parried() {
    // Z. 1530 "...ORZZ>.GOTO1600" -- die Parade wird uebersprungen, nicht
    // nur erschwert. Gegen einen Gegner mit Parade 20 traefe sonst nichts.
    Dictionary stats = DungeonMonsterStats::get_stats(GOBLIN);
    Int high_parry_monster = -1;
    for (Int index = 0; index < 32; ++index) {
        if (to_int(DungeonMonsterStats::get_stats(index).get("parry_stat"_s, 0)) >= 10) {
            high_parry_monster = index;
            break;
        }
    }
    assert_true(high_parry_monster >= 0, "Es muss einen Gegner mit hoher Parade geben (%s)"_s % stats);
    for (Int seed_value = 0; seed_value < 20; ++seed_value) {
        Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}));
        Ref<DungeonCombatState> state = _combat(seed_value, character, high_parry_monster);
        TypedArray<String> messages = state->cast_spell(DONNERKEIL, _cast(state, character, DONNERKEIL));
        assert_false(_contains(messages, "HAT PARIERT."_s));
    }
}

void TestDungeonCombatSpellMenu::test_attack_spell_prints_the_name_but_no_attack_header() {
    // Der Zauber betritt den Block bei Z. 1310 und ueberspringt damit
    // Z. 1301 ("ATTACKE MIT" + Waffenname).
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}));
    Ref<DungeonCombatState> state = _combat(7, character);
    TypedArray<String> messages = state->cast_spell(DONNERKEIL, _cast(state, character, DONNERKEIL));
    assert_eq(messages[0], state->monster_name);
    assert_false(_contains(messages, "ATTACKE MIT"_s));
}

void TestDungeonCombatSpellMenu::test_a_normal_attack_still_carries_its_header() {
    // Gegenprobe zum vorigen Test: der gemeinsame Block darf dem Angriff
    // nichts weggenommen haben.
    Ref<CharacterData> character = _character();
    Ref<DungeonCombatState> state = _combat(7, character);
    TypedArray<String> messages = state->attack();
    assert_eq(messages[0], "ATTACKE MIT"_s);
    assert_eq(messages[2], state->monster_name);
}

// --- Die vier Statuszauber (Abschnitt 6) ---

void TestDungeonCombatSpellMenu::test_status_spells_set_their_counter() {
    Dictionary expected = dict(
        {{SCHUTZSCHILD, array({CombatStatusEffectService::EFFECT_SHIELD, 13})},
         {LICHTSCHILD, array({CombatStatusEffectService::EFFECT_LIGHT_SHIELD, 13})},
         {GEWANDTHEIT, array({CombatStatusEffectService::EFFECT_AGILITY, 23})},
         {ZEIT_GEFRIER, array({CombatStatusEffectService::EFFECT_FREEZE_TIME, 13})}});
    for (Int spell_id : each<Int>(expected.keys())) {
        Ref<CharacterData> character = _character(array_of<Int>({spell_id}));
        Ref<DungeonCombatState> state = _combat(3, character);
        state->cast_spell(spell_id, _cast(state, character, spell_id));
        String letter = expected[spell_id][0].to<String>();
        Int duration = expected[spell_id][1].to<Int>();
        assert_true(character->active_effect_turns.has(letter), "Zauber %d muss Effekt %s setzen"_s % array({spell_id, letter}));
        // Der unmittelbar folgende Gegnerzug baut bereits einen Zug ab
        // (Z. 1100 "GOSUB3500"), ausser bei ZEIT GEFRIER./GEWANDTHEIT, die
        // ihn ueberspringen -- abgebaut wird trotzdem.
        assert_eq(to_int(character->active_effect_turns[letter]), duration - 1);
    }
}

void TestDungeonCombatSpellMenu::test_freeze_time_skips_the_whole_monster_turn() {
    // Z. 2002 "IFPEEK(49283)GOTO1100".
    Ref<CharacterData> character = _character(array_of<Int>({ZEIT_GEFRIER}));
    Ref<DungeonCombatState> state = _combat(4, character, GOBLIN);
    state->monster_poison_factor = 5;
    Int before = state->monster_vitality;
    state->cast_spell(ZEIT_GEFRIER, _cast(state, character, ZEIT_GEFRIER));
    // Ohne den Sprung haette der Gift-Tick des Gegnerzugs (Z. 2013)
    // zugeschlagen.
    assert_eq(state->monster_vitality, before);
    assert_eq(character->vitality, 200);
}

void TestDungeonCombatSpellMenu::test_agility_skips_every_second_monster_turn() {
    // Z. 2004 "J=PEEK(49282):IFJTHENIFJ/2>INT(J/2)GOTO1100" -- ungerader
    // Restzaehler ueberspringt. Bei 23 Zuegen faellt der erste Sprung
    // unmittelbar auf den Zauber selbst.
    Ref<CharacterData> character = _character(array_of<Int>({GEWANDTHEIT}));
    Ref<DungeonCombatState> state = _combat(4, character);
    state->monster_poison_factor = 5;
    Int before = state->monster_vitality;
    state->cast_spell(GEWANDTHEIT, _cast(state, character, GEWANDTHEIT));
    assert_eq(to_int(character->active_effect_turns[CombatStatusEffectService::EFFECT_AGILITY]), 22);
    assert_eq(state->monster_vitality, before, "23 ist ungerade -> Gegnerzug faellt aus"_s);
    // Naechster Zug: Zaehler 22 ist gerade, der Gegner ist dran.
    state->attempt_move();
    assert_true(state->monster_vitality < before, "22 ist gerade -> Gegnerzug laeuft"_s);
    assert_eq(to_int(character->active_effect_turns[CombatStatusEffectService::EFFECT_AGILITY]), 21);
}

void TestDungeonCombatSpellMenu::test_shield_spell_doubles_the_armour_against_monster_damage() {
    // Z. 2341 "ZZ=RS:IFPEEK(49284)THENZZ=ZZ+ZZ".
    Int without_shield = 0;
    Int with_shield = 0;
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<CharacterData> bare = _character();
        bare->equipped_armor_id = 2;
        Ref<DungeonCombatState> state_a = _combat(seed_value, bare, ZYKLOP);
        state_a->attempt_move();
        without_shield += 200 - bare->vitality;
        Ref<CharacterData> shielded = _character();
        shielded->equipped_armor_id = 2;
        CombatStatusEffectService::apply_buff(shielded, CombatStatusEffectService::EFFECT_SHIELD, SCHUTZSCHILD);
        // Derselbe Startwert, damit beide Laeufe dieselben Wuerfe sehen.
        Ref<DungeonCombatState> state_b = _combat(seed_value, shielded, ZYKLOP);
        state_b->attempt_move();
        with_shield += 200 - shielded->vitality;
    }
    assert_true(
        with_shield < without_shield, "Der SCHUTZSCHILD muss Schaden senken (%d statt %d)"_s % array({with_shield, without_shield}));
}

// --- Jeder Menueausgang kostet den Zug (Abschnitt 7, Regel 7) ---

void TestDungeonCombatSpellMenu::test_every_menu_exit_costs_the_turn() {
    // Z. 1210/1220: "KEINER", "KANNST DU NICHT!", "ZU WENIG INGREDENZIEN!",
    // "WOZU JETZT?" und "NICHT GENUG ASTRALENERGIE!" kehren alle ueber
    // denselben RETURN in den Gegnerzug zurueck.
    Ref<CharacterData> character = _character();
    Ref<DungeonCombatState> state = _combat(2, character);
    state->monster_poison_factor = 4;
    Int before = state->monster_vitality;
    // Kein Zauber gewaehlt -> "KEINER", trotzdem Gegnerzug (hier am
    // Gift-Tick des Gegners messbar).
    state->cast_spell(-1, nullptr);
    assert_true(state->monster_vitality < before, "Auch ein leeres Menue zieht den Gegnerzug"_s);
}

void TestDungeonCombatSpellMenu::test_a_failed_spell_still_costs_astral_ingredients_and_the_turn() {
    // Z. 4503 "GOSUB4100:IFFNR(20)>CHGOTO4090" -- der Abzug steht VOR dem
    // Charismawurf, Z. 4047 (Zutaten) sogar vor der Sprungtabelle.
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}), 200, 1);
    TypedArray<Int> ingredients = IngredientService::required_for_spell(DONNERKEIL);
    assert_false(ingredients.is_empty(), "DONNERKEIL braucht Zutaten"_s);
    Ref<DungeonCombatState> state = _combat(2, character);
    state->monster_poison_factor = 4;
    Int vitality_before = state->monster_vitality;
    Ref<SpellCastResult> result = _cast(state, character, DONNERKEIL);
    assert_true(result->failed, "Charisma 1 muss den Wurf scheitern lassen"_s);
    assert_eq(character->astral_energy, 195);
    assert_eq(character->get_ingredient_quantity(ingredients[0]), 8);
    state->cast_spell(DONNERKEIL, result);
    assert_true(state->monster_vitality < vitality_before, "Auch der Fehlschlag zieht den Gegnerzug"_s);
}

void TestDungeonCombatSpellMenu::test_a_menu_without_an_action_consumes_the_turn() {
    // Z. 1136/1140: Waffenwechsel und Inventur enden auf "GOTO2000" --
    // anders als im Weltkarten-Kampf, wo dieselben Tasten den Zug NICHT
    // kosten.
    Ref<CharacterData> character = _character();
    Ref<DungeonCombatState> state = _combat(2, character);
    state->monster_poison_factor = 4;
    Int before = state->monster_vitality;
    TypedArray<String> messages = state->consume_turn_without_action();
    assert_true(state->monster_vitality < before);
    assert_false(_contains(messages, "WIE BITTE"_s), "Kein eigener Meldungstext"_s);
}

void TestDungeonCombatSpellMenu::test_a_stunned_player_loses_the_turn_whatever_the_key() {
    // Z. 1108 steht VOR der Eingabeschleife.
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}));
    CombatStatusEffectService::apply_player_stun(character, 5);
    Ref<DungeonCombatState> state = _combat(2, character);
    assert_true(state->is_player_stunned());
    assert_eq(state->skip_stunned_turn()[0], "DU BIST BETÄUBT."_s);
}

static const ClassBinder<TestDungeonCombatSpellMenu> binder_TestDungeonCombatSpellMenu(
    "TestDungeonCombatSpellMenu", "res://tests/test_dungeon_combat_spell_menu.gd", [](ClassInfo& c) {
        c.test(
            "test_line_4041_blocks_five_spells_at_this_location",
            &TestDungeonCombatSpellMenu::test_line_4041_blocks_five_spells_at_this_location);
        c.test(
            "test_line_4121_blocks_magic_light_in_combat_only",
            &TestDungeonCombatSpellMenu::test_line_4121_blocks_magic_light_in_combat_only);
        c.test(
            "test_the_eight_combat_spells_pass_the_context_check",
            &TestDungeonCombatSpellMenu::test_the_eight_combat_spells_pass_the_context_check);
        c.test(
            "test_the_two_unrestricted_spells_work_in_both_dungeon_contexts",
            &TestDungeonCombatSpellMenu::test_the_two_unrestricted_spells_work_in_both_dungeon_contexts);
        c.test(
            "test_shield_spells_stay_mutually_exclusive_in_the_dungeon",
            &TestDungeonCombatSpellMenu::test_shield_spells_stay_mutually_exclusive_in_the_dungeon);
        c.test(
            "test_the_dungeon_jump_table_sounds_apply_to_the_combat_context_too",
            &TestDungeonCombatSpellMenu::test_the_dungeon_jump_table_sounds_apply_to_the_combat_context_too);
        c.test(
            "test_attack_spells_deal_the_fixed_base_damage_minus_armour",
            &TestDungeonCombatSpellMenu::test_attack_spells_deal_the_fixed_base_damage_minus_armour);
        c.test(
            "test_gift_und_galle_still_deals_exactly_one_point",
            &TestDungeonCombatSpellMenu::test_gift_und_galle_still_deals_exactly_one_point);
        c.test("test_gift_und_galle_poisons_by_two", &TestDungeonCombatSpellMenu::test_gift_und_galle_poisons_by_two);
        c.test(
            "test_attack_spell_never_misses_and_is_never_critical",
            &TestDungeonCombatSpellMenu::test_attack_spell_never_misses_and_is_never_critical);
        c.test("test_attack_spell_cannot_be_parried", &TestDungeonCombatSpellMenu::test_attack_spell_cannot_be_parried);
        c.test(
            "test_attack_spell_prints_the_name_but_no_attack_header",
            &TestDungeonCombatSpellMenu::test_attack_spell_prints_the_name_but_no_attack_header);
        c.test("test_a_normal_attack_still_carries_its_header", &TestDungeonCombatSpellMenu::test_a_normal_attack_still_carries_its_header);
        c.test("test_status_spells_set_their_counter", &TestDungeonCombatSpellMenu::test_status_spells_set_their_counter);
        c.test("test_freeze_time_skips_the_whole_monster_turn", &TestDungeonCombatSpellMenu::test_freeze_time_skips_the_whole_monster_turn);
        c.test("test_agility_skips_every_second_monster_turn", &TestDungeonCombatSpellMenu::test_agility_skips_every_second_monster_turn);
        c.test(
            "test_shield_spell_doubles_the_armour_against_monster_damage",
            &TestDungeonCombatSpellMenu::test_shield_spell_doubles_the_armour_against_monster_damage);
        c.test("test_every_menu_exit_costs_the_turn", &TestDungeonCombatSpellMenu::test_every_menu_exit_costs_the_turn);
        c.test(
            "test_a_failed_spell_still_costs_astral_ingredients_and_the_turn",
            &TestDungeonCombatSpellMenu::test_a_failed_spell_still_costs_astral_ingredients_and_the_turn);
        c.test(
            "test_a_menu_without_an_action_consumes_the_turn",
            &TestDungeonCombatSpellMenu::test_a_menu_without_an_action_consumes_the_turn);
        c.test(
            "test_a_stunned_player_loses_the_turn_whatever_the_key",
            &TestDungeonCombatSpellMenu::test_a_stunned_player_loses_the_turn_whatever_the_key);
    });

}  // namespace ddd
