// Uebersetzt aus tests/test_dragon_lair_combat_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dragon_lair/dragon_lair_combat_service.h"
#include "game/dragon_lair/dragon_lair_encounter_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Deckt DragonLairCombatService ab (Riesenlindwurm-Kampf im Drachenhort,
// siehe docs/giant_lindworm_special_battle_analysis.md).
class TestDragonLairCombatService : public McpTestSuite {
    DDD_CLASS(TestDragonLairCombatService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID);
    Ref<DragonLairEncounterState> _battle_state(Int column = 2, TypedArray<Int> heads = TypedArray<Int>());
    void test_create_heads_returns_three_full_hp_heads();
    void test_all_heads_defeated_when_all_hp_zero();
    void test_attack_without_zauberschwinge_cannot_hurt_dragon_and_does_not_consume_turn();
    void test_attack_at_gap_column_reports_off_target_daneben();
    void test_the_two_daneben_branches_have_different_wording();
    void test_a_living_head_at_the_same_column_does_not_report_daneben();
    void test_attack_at_pillar_column_reports_off_target_daneben();
    void test_attack_outside_battle_row_reports_off_target_daneben();
    void test_attack_on_already_severed_head_reports_off_target();
    void test_guaranteed_hits_eventually_sever_a_head();
    void test_zero_attack_never_hits();
    void test_dragon_breath_does_no_damage_when_all_heads_defeated();
    Vector2i _breath_damage_span(Int heads_alive, Int rounds, Int seed_value);
    void test_dragon_breath_reaches_both_ends_of_the_span_per_head();
    void test_the_span_grows_with_every_additional_head();
    void test_dragon_breath_can_inhale_without_damage();
    void test_every_hit_reports_how_badly_the_head_is_hurt();
    void test_the_status_ladder_follows_the_original_thresholds();
    void test_the_head_line_carries_no_invented_article();
    void test_the_fire_breath_names_its_damage();
    void test_inhaling_names_no_damage();
    void test_the_damage_line_fits_the_window_at_maximum();
};

String TestDragonLairCombatService::suite_name() {
    return "dragon_lair_combat_service"_s;
}

Ref<CharacterData> TestDragonLairCombatService::_character(Int attack, Int weapon_id) {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = attack;
    character->equipped_weapon_id = weapon_id;
    return character;
}

Ref<DragonLairEncounterState> TestDragonLairCombatService::_battle_state(Int column, TypedArray<Int> heads) {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = column;
    if (!heads.is_empty()) {
        state->heads = heads;
    }
    return state;
}

void TestDragonLairCombatService::test_create_heads_returns_three_full_hp_heads() {
    TypedArray<Int> heads = DragonLairCombatService::create_heads();
    assert_eq(heads.size(), DragonLairCombatService::HEAD_COUNT);
    for (Int hp : heads) {
        assert_eq(hp, DragonLairCombatService::HEAD_MAX_HP);
    }
    assert_false(DragonLairCombatService::is_all_heads_defeated(heads));
}

void TestDragonLairCombatService::test_all_heads_defeated_when_all_hp_zero() {
    TypedArray<Int> heads = array_of<Int>({0, 0, 0});
    assert_true(DragonLairCombatService::is_all_heads_defeated(heads));
    heads.set(1, 1);
    assert_false(DragonLairCombatService::is_all_heads_defeated(heads));
}

void TestDragonLairCombatService::test_attack_without_zauberschwinge_cannot_hurt_dragon_and_does_not_consume_turn() {
    Ref<CharacterData> character = _character(20, 0);
    Ref<DragonLairEncounterState> state = _battle_state(2);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_eq(result["messages"_s], DragonLairCombatService::MSG_WRONG_WEAPON_LINES(), "Z. 301/302 an den PRINT-Grenzen"_s);
    assert_false(truthy(result["consumes_turn"_s]));
    assert_eq(state->heads[0], DragonLairCombatService::HEAD_MAX_HP);
}

void TestDragonLairCombatService::test_attack_at_gap_column_reports_off_target_daneben() {
    // Original Zeile 320: Kampfreihe, aber X nicht in {2,4,6} -> DANEBEN.
    Ref<CharacterData> character = _character(20);
    Ref<DragonLairEncounterState> state = _battle_state(3);  // Luecke zwischen linkem und mittlerem Kopf
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_true(result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_OFF_TARGET));
    assert_true(truthy(result["consumes_turn"_s]));
}

// Abweichung Nr. 135. Das Original hat ZWEI DANEBEN-Zweige mit
// unterschiedlichem Wortlaut:
//
// ```basic
// 320 IFY>9OR(X<>2ANDX<>4ANDX<>6)GOTO316
// 316 SYS5681:PRINT"{91}{9E}DANEBEN!{13}
// 322 K=X/2-1:IFM(K)=.THENSYS5681:PRINT"{91}{9E}DANEBEN"D$SPC(X+X+1)"..."
// ```
//
// Z. 316 (falsche Spalte/Reihe) hat das Ausrufezeichen und schliesst die
// Zeile mit `{13}`. Z. 322 (Kopf schon abgeschlagen) hat **beides nicht** --
// die Zeile bleibt offen, weil dahinter die Grafik des gefallenen Kopfes
// gezeichnet wird. Der Port kannte bis zum 2026-08-21 nur eine Fassung.
void TestDragonLairCombatService::test_the_two_daneben_branches_have_different_wording() {
    assert_ne(
        DragonLairCombatService::MSG_OFF_TARGET, DragonLairCombatService::MSG_HEAD_ALREADY_DEAD,
        "Z. 316 und Z. 322 drucken nicht dasselbe"_s);
    Ref<CharacterData> character = _character(20);
    TypedArray<Int> dead_head = array_of<Int>({0, DragonLairCombatService::HEAD_MAX_HP, DragonLairCombatService::HEAD_MAX_HP});
    Ref<DragonLairEncounterState> state = _battle_state(2, dead_head);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_true(
        result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_HEAD_ALREADY_DEAD),
        "Z. 322: %s"_s % array({result["messages"_s]}));
    assert_false(result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_OFF_TARGET), "nicht der Zweig aus Z. 316"_s);
}

// Bewegliches Pruefmass zum Test darueber: DERSELBE Angriff auf einen
// LEBENDEN Kopf an derselben Stelle nimmt den anderen Weg. Ohne diesen
// Gegenfall waere die Pruefung auch dann gruen, wenn jeder Angriff im
// Zweig aus Z. 322 landete.
void TestDragonLairCombatService::test_a_living_head_at_the_same_column_does_not_report_daneben() {
    Ref<CharacterData> character = _character(20);
    Ref<DragonLairEncounterState> state = _battle_state(2);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_false(
        result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_HEAD_ALREADY_DEAD),
        "lebender Kopf: %s"_s % array({result["messages"_s]}));
}

void TestDragonLairCombatService::test_attack_at_pillar_column_reports_off_target_daneben() {
    Ref<CharacterData> character = _character(20);
    Ref<DragonLairEncounterState> state = _battle_state(7);  // oestlicher Kettenpfosten, kein Kopf
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_true(result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_OFF_TARGET));
}

void TestDragonLairCombatService::test_attack_outside_battle_row_reports_off_target_daneben() {
    Ref<CharacterData> character = _character(20);
    Ref<DragonLairEncounterState> state = _battle_state(4);
    state->row = DragonLairEncounterState::RETREAT_ROW;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_true(result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_OFF_TARGET));
}

// Z. 322 -- der Zweig fuer den bereits abgeschlagenen Kopf. Er meldet
// `DANEBEN` OHNE Ausrufezeichen, anders als Z. 316 (Abweichung Nr. 135).
void TestDragonLairCombatService::test_attack_on_already_severed_head_reports_off_target() {
    Ref<CharacterData> character = _character();
    TypedArray<Int> heads = array_of<Int>({0, 100, 100});
    Ref<DragonLairEncounterState> state = _battle_state(2, heads);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
    assert_true(result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_HEAD_ALREADY_DEAD));
}

void TestDragonLairCombatService::test_guaranteed_hits_eventually_sever_a_head() {
    Ref<CharacterData> character = _character(20);  // Trefferwurf 1..20 <= 20 trifft immer.
    Ref<DragonLairEncounterState> state = _battle_state(2);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    bool severed = false;
    for (Int i = 0; i < 60; ++i) {
        Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
        Array messages = result["messages"_s].to<Array>();
        assert_false(messages.has(DragonLairCombatService::MSG_WRONG_WEAPON_LINES()[0]));
        assert_false(messages.has(DragonLairCombatService::MSG_MISS));
        if (messages.has(DragonLairCombatService::MSG_HEAD_SEVERED)) {
            severed = true;
            break;
        }
    }
    assert_true(severed, "Bei garantierten Treffern sollte ein Kopf innerhalb von 60 Angriffen abgeschlagen werden"_s);
    assert_eq(state->heads[0], 0);
}

void TestDragonLairCombatService::test_zero_attack_never_hits() {
    Ref<CharacterData> character = _character(0);
    Ref<DragonLairEncounterState> state = _battle_state(2);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    for (Int i = 0; i < 30; ++i) {
        Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
        assert_true(result["messages"_s].to<Array>().has(DragonLairCombatService::MSG_MISS));
    }
    assert_eq(state->heads[0], DragonLairCombatService::HEAD_MAX_HP);
}

void TestDragonLairCombatService::test_dragon_breath_does_no_damage_when_all_heads_defeated() {
    TypedArray<Int> heads = array_of<Int>({0, 0, 0});
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    Dictionary breath = DragonLairCombatService::dragon_breath(heads, rng);
    assert_eq(to_int(breath["damage"_s]), 0);
    assert_true(breath["messages"_s].to<Array>().is_empty());
}

// Die beobachtete Schadensspanne bei `heads_alive` lebenden Koepfen,
// ueber `rounds` Runden mit festem Seed. Luftholen (Schaden 0) zaehlt
// nicht mit -- es ist kein Wurf, sondern der andere Zweig aus Z. 2012.
Vector2i TestDragonLairCombatService::_breath_damage_span(Int heads_alive, Int rounds, Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Int lowest = 999;
    Int highest = 0;
    for (Int i = 0, i_end = rounds; i < i_end; ++i) {
        TypedArray<Int> heads = array_of<Int>({0, 0, 0});
        for (Int index = 0, index_end = heads_alive; index < index_end; ++index) {
            heads.set(index, 100);
        }
        Int damage = to_int(DragonLairCombatService::dragon_breath(heads, rng)["damage"_s]);
        if (damage <= 0) {
            continue;
        }
        lowest = mini(lowest, damage);
        highest = maxi(highest, damage);
    }
    return Vector2i(lowest, highest);
}

// Z. 2044 `K=0:FORI=1TOZZ:K=K+FNR(5)+3:NEXT` -- je lebendem Kopf ein
// eigener Wurf `FNR(5)+3`, also 4..8. Bei `ZZ` Koepfen damit 4*ZZ..8*ZZ.
//
// Bis zum 2026-08-22 pruefte dieser Test ein **Maximum gegen ein
// Intervall** (`max_damage_one_head <= 8`) und liess die Untergrenze des
// Einkopffalls voellig aus (Abweichung Nr. 157). Waere der Wurf
// `randi_range(1, 4) + 3`, waere das Maximum 7 gewesen -- und der Test
// gruen. Jetzt muss **jede** Grenze tatsaechlich vorkommen.
void TestDragonLairCombatService::test_dragon_breath_reaches_both_ends_of_the_span_per_head() {
    for (Int heads_alive : array_of<Int>({1, 2, 3})) {
        Vector2i span = _breath_damage_span(heads_alive, 2000, 11);
        assert_eq(span.x, 4 * heads_alive, "kleinster Schaden bei %d Kopf/Koepfen"_s % heads_alive);
        assert_eq(span.y, 8 * heads_alive, "groesster Schaden bei %d Kopf/Koepfen"_s % heads_alive);
    }
}

// Bewegliches Pruefmass daneben: die drei Spannen muessen sich
// voneinander unterscheiden. Ohne diesen Gegenfall bliebe der Test oben
// auch dann gruen, wenn `ZZ` gar nicht mehr in die Schleife einginge und
// der Dienst eine feste Spanne lieferte -- solange sie zufaellig passte.
void TestDragonLairCombatService::test_the_span_grows_with_every_additional_head() {
    Vector2i one = _breath_damage_span(1, 2000, 11);
    Vector2i two = _breath_damage_span(2, 2000, 11);
    Vector2i three = _breath_damage_span(3, 2000, 11);
    assert_true(one.y < two.y && two.y < three.y, "Obergrenzen muessen wachsen: %d / %d / %d"_s % array({one.y, two.y, three.y}));
    assert_true(one.x < two.x && two.x < three.x, "Untergrenzen muessen wachsen: %d / %d / %d"_s % array({one.x, two.x, three.x}));
    // Und der Zuwachs ist je Kopf derselbe -- eine Summe, kein Faktor.
    assert_eq(two.y - one.y, three.y - two.y, "gleicher Zuwachs je Kopf"_s);
}

void TestDragonLairCombatService::test_dragon_breath_can_inhale_without_damage() {
    TypedArray<Int> heads = DragonLairCombatService::create_heads();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(42);
    bool any_inhale = false;
    for (Int i = 0; i < 100; ++i) {
        Dictionary breath = DragonLairCombatService::dragon_breath(heads, rng);
        if (truthy(invoke(breath["messages"_s], "has"_s, DragonLairCombatService::MSG_DRAGON_INHALES_LINES()[0]))) {
            any_inhale = true;
            break;
        }
    }
    assert_true(any_inhale, "Bei 25% Chance sollte ueber 100 Versuche mindestens ein Luftholen auftreten"_s);
}

// Z. 336 `PRINT"{99}DRACHENKOPF IST{13}"` und Z. 340-344/350: nach JEDEM
// Treffer meldet das Original, wie schwer der Kopf jetzt verletzt ist.
// Der Port kannte bis zum 2026-08-21 nur den Sonderfall "abgeschlagen"
// (Abweichung Nr. 129) -- der Spieler sah nie, ob ein Kopf kurz vorm
// Fallen war oder gerade erst angekratzt.
void TestDragonLairCombatService::test_every_hit_reports_how_badly_the_head_is_hurt() {
    Ref<CharacterData> character = _character(20);
    Ref<DragonLairEncounterState> state = _battle_state(2);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    TypedArray<String> seen;
    for (Int i = 0; i < 60; ++i) {
        Dictionary result = DragonLairCombatService::attack_head(character, state->heads, state, rng);
        Array messages = result["messages"_s].to<Array>();
        if (messages.has(DragonLairCombatService::MSG_MISS) || messages.has(DragonLairCombatService::MSG_OFF_TARGET)
            || messages.has(DragonLairCombatService::MSG_PARRIED)) {
            continue;
        }
        assert_true(
            messages.has(DragonLairCombatService::MSG_HEAD_STATUS_PREFIX), "Z. 336 kommt nach jedem Treffer: %s"_s % array({messages}));
        seen.append(to_string(messages[messages.size() - 1]));
        if (state->heads[0] <= 0) {
            break;
        }
    }
    // Ein Kopf faellt von 100 in Schritten von hoechstens 16 -- unterwegs
    // muss die Staffel mehrere Stufen durchlaufen haben.
    assert_gt(seen.size(), 4, "zu wenige Treffer gewuerfelt: %s"_s % array({seen}));
    assert_eq(seen[seen.size() - 1], DragonLairCombatService::MSG_HEAD_SEVERED);
    assert_contains(seen, "KAUM ANGEKRATZT."_s);
}

// Bewegliches Pruefmass: die Staffel muss sich mit der Vitalitaet BEWEGEN.
// Ein Test, der nur "irgendeine Zustandszeile kommt" prueft, waere auch bei
// einer festen Zeile gruen. Schwellen aus Z. 340-344, Kopfstart 100.
void TestDragonLairCombatService::test_the_status_ladder_follows_the_original_thresholds() {
    assert_eq(DragonLairCombatService::head_status_line(100), "KAUM ANGEKRATZT."_s);
    assert_eq(DragonLairCombatService::head_status_line(81), "KAUM ANGEKRATZT."_s);
    assert_eq(DragonLairCombatService::head_status_line(80), "LEICHT VERLETZT."_s, "Z. 340 prueft >80, nicht >=80"_s);
    assert_eq(DragonLairCombatService::head_status_line(61), "LEICHT VERLETZT."_s);
    assert_eq(DragonLairCombatService::head_status_line(60), "VERWUNDET."_s);
    assert_eq(DragonLairCombatService::head_status_line(41), "VERWUNDET."_s);
    assert_eq(DragonLairCombatService::head_status_line(40), "SCHWER VERLETZT."_s);
    assert_eq(DragonLairCombatService::head_status_line(21), "SCHWER VERLETZT."_s);
    assert_eq(DragonLairCombatService::head_status_line(20), "KAUM AM LEBEN."_s);
    assert_eq(DragonLairCombatService::head_status_line(1), "KAUM AM LEBEN."_s);
}

// Die Kopfzeile traegt kein "DER": Z. 336 druckt "DRACHENKOPF IST", der
// Port hatte "DER DRACHENKOPF IST ABGESCHLAGEN!" als einen Satz.
void TestDragonLairCombatService::test_the_head_line_carries_no_invented_article() {
    assert_eq(DragonLairCombatService::MSG_HEAD_STATUS_PREFIX, "DRACHENKOPF IST"_s);
    assert_eq(DragonLairCombatService::MSG_HEAD_SEVERED, "ABGESCHLAGEN!"_s);
    assert_false(DragonLairCombatService::MSG_HEAD_STATUS_PREFIX.begins_with("DER "_s));
}

// Abweichung Nr. 154. Der Feueratem nennt seinen Schaden:
//
//     2044 K=0:FORI=1TOZZ:K=K+FNR(5)+3:NEXT:SYS5681:SYS5681:PRINT"{99}DU ERLEIDEST"K;
//     2046 POKE829,1:SYS5681:PRINT"SCHADENSPUNKTE!{13}":HP=HP-K:IFHP<1THENHP=0
//
// Der Port rechnete ihn aus, zog ihn ab und nannte ihn nie -- bei drei
// Koepfen bis zu 24 Punkte je Zug, ohne ein Wort dazu.
void TestDragonLairCombatService::test_the_fire_breath_names_its_damage() {
    Ref<CharacterData> character = _character(20);
    bool found = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<DragonLairEncounterState> state = _battle_state(2);
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Dictionary breath = DragonLairCombatService::dragon_breath(state->heads, rng);
        Int damage = to_int(breath["damage"_s]);
        if (damage <= 0) {
            continue;
        }
        Array messages = breath["messages"_s].to<Array>();
        assert_true(messages.has("DU ERLEIDEST %d"_s % damage), "Z. 2044: %s"_s % array({messages}));
        assert_true(messages.has("SCHADENSPUNKTE!"_s), "Z. 2046"_s);
        found = true;
        break;
    }
    assert_true(found, "in 200 Wuerfen muss der Drache einmal Feuer speien"_s);
    assert_true(character != nullptr);
}

// Das bewegliche Pruefmass: beim LUFTHOLEN gibt es keinen Schaden und
// deshalb auch keine Zahl. Z. 2044 wird in diesem Zweig nie erreicht --
// Z. 2012 endet auf `GOTO2050`. Ohne diesen Gegenfall waere der Test
// darueber auch dann gruen, wenn der Port die Zeilen immer anhaengte.
void TestDragonLairCombatService::test_inhaling_names_no_damage() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<DragonLairEncounterState> state = _battle_state(2);
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Dictionary breath = DragonLairCombatService::dragon_breath(state->heads, rng);
        if (to_int(breath["damage"_s]) > 0) {
            continue;
        }
        Array messages = breath["messages"_s].to<Array>();
        assert_false(messages.has("SCHADENSPUNKTE!"_s), "Luftholen schadet nicht: %s"_s % array({messages}));
        found = true;
        break;
    }
    assert_true(found, "in 200 Wuerfen muss der Drache einmal nur Luft holen"_s);
}

// Jede Zeile muss ins 16 Zeichen breite Fenster passen -- auch die
// groesste moegliche Zahl (drei Koepfe, je 4-8 Punkte).
void TestDragonLairCombatService::test_the_damage_line_fits_the_window_at_maximum() {
    for (Int damage : array_of<Int>({1, 9, 10, 24})) {
        for (String line : DragonLairCombatService::damage_lines(damage)) {
            assert_true(
                line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "'%s' ist %d Zeichen breit"_s % array({line, line.length()}));
        }
    }
}

static const ClassBinder<TestDragonLairCombatService> binder_TestDragonLairCombatService(
    "TestDragonLairCombatService", "res://tests/test_dragon_lair_combat_service.gd", [](ClassInfo& c) {
        c.test(
            "test_create_heads_returns_three_full_hp_heads", &TestDragonLairCombatService::test_create_heads_returns_three_full_hp_heads);
        c.test("test_all_heads_defeated_when_all_hp_zero", &TestDragonLairCombatService::test_all_heads_defeated_when_all_hp_zero);
        c.test(
            "test_attack_without_zauberschwinge_cannot_hurt_dragon_and_does_not_consume_turn",
            &TestDragonLairCombatService::test_attack_without_zauberschwinge_cannot_hurt_dragon_and_does_not_consume_turn);
        c.test(
            "test_attack_at_gap_column_reports_off_target_daneben",
            &TestDragonLairCombatService::test_attack_at_gap_column_reports_off_target_daneben);
        c.test(
            "test_the_two_daneben_branches_have_different_wording",
            &TestDragonLairCombatService::test_the_two_daneben_branches_have_different_wording);
        c.test(
            "test_a_living_head_at_the_same_column_does_not_report_daneben",
            &TestDragonLairCombatService::test_a_living_head_at_the_same_column_does_not_report_daneben);
        c.test(
            "test_attack_at_pillar_column_reports_off_target_daneben",
            &TestDragonLairCombatService::test_attack_at_pillar_column_reports_off_target_daneben);
        c.test(
            "test_attack_outside_battle_row_reports_off_target_daneben",
            &TestDragonLairCombatService::test_attack_outside_battle_row_reports_off_target_daneben);
        c.test(
            "test_attack_on_already_severed_head_reports_off_target",
            &TestDragonLairCombatService::test_attack_on_already_severed_head_reports_off_target);
        c.test("test_guaranteed_hits_eventually_sever_a_head", &TestDragonLairCombatService::test_guaranteed_hits_eventually_sever_a_head);
        c.test("test_zero_attack_never_hits", &TestDragonLairCombatService::test_zero_attack_never_hits);
        c.test(
            "test_dragon_breath_does_no_damage_when_all_heads_defeated",
            &TestDragonLairCombatService::test_dragon_breath_does_no_damage_when_all_heads_defeated);
        c.test(
            "test_dragon_breath_reaches_both_ends_of_the_span_per_head",
            &TestDragonLairCombatService::test_dragon_breath_reaches_both_ends_of_the_span_per_head);
        c.test(
            "test_the_span_grows_with_every_additional_head", &TestDragonLairCombatService::test_the_span_grows_with_every_additional_head);
        c.test("test_dragon_breath_can_inhale_without_damage", &TestDragonLairCombatService::test_dragon_breath_can_inhale_without_damage);
        c.test(
            "test_every_hit_reports_how_badly_the_head_is_hurt",
            &TestDragonLairCombatService::test_every_hit_reports_how_badly_the_head_is_hurt);
        c.test(
            "test_the_status_ladder_follows_the_original_thresholds",
            &TestDragonLairCombatService::test_the_status_ladder_follows_the_original_thresholds);
        c.test(
            "test_the_head_line_carries_no_invented_article", &TestDragonLairCombatService::test_the_head_line_carries_no_invented_article);
        c.test("test_the_fire_breath_names_its_damage", &TestDragonLairCombatService::test_the_fire_breath_names_its_damage);
        c.test("test_inhaling_names_no_damage", &TestDragonLairCombatService::test_inhaling_names_no_damage);
        c.test(
            "test_the_damage_line_fits_the_window_at_maximum",
            &TestDragonLairCombatService::test_the_damage_line_fits_the_window_at_maximum);
    });

}  // namespace ddd
