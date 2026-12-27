// Uebersetzt aus tests/test_dungeon_combat_state.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_monster_graphics.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Prueft die eigenstaendige Dungeon-Kampflogik (siehe
// docs/dungeon_combat_screen_analysis.md). Schwerpunkt: die Unterschiede
// zum Weltkarten-Kampf -- keine Bewegung, genau ein Gegner, eigene
// Textumbrueche, eigene Wahrscheinlichkeiten.
class TestDungeonCombatState : public McpTestSuite {
    DDD_CLASS(TestDungeonCombatState, McpTestSuite)
public:
    static constexpr Int GOBLIN = 1;
    static constexpr Int ZAUBERER = 11;  // Magieangriff (Z. 2030)
    static constexpr Int KOBOLD = 19;    // Nahrungsdiebstahl (Z. 2040)
    static constexpr Int SCHLEIM = 3;    // Tabellenwert 20 -- gross genug, damit sich die
    // beiden Nenner der Fluchtschwelle mit ganzen
    // Zahlen unterscheiden lassen (Nr. 138)
    static constexpr Int SANDVIPER = 4;  // special_ability_id 1 -> Gift (Z. 2420)
    static constexpr Int ZYKLOP = 24;
    static constexpr Int HOEHLENSPINNE = 16;  // special_ability_id 2 -> Betaeubung (Z. 2410)

    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int defense = 0, Int dexterity = 0);
    Ref<DungeonCombatState> _combat(Int seed_value, Int monster = GOBLIN, Ref<CharacterData> character = nullptr);
    bool _contains(TypedArray<String> messages, String keyword);
    void test_combat_vitality_is_one_and_a_half_times_the_table_value();
    void test_encounter_message_matches_the_original_opening();
    void test_monster_graphic_and_color_are_resolved();
    void test_movement_is_refused_with_the_original_message();
    void test_refused_movement_still_costs_the_turn();
    void test_unknown_command_reports_wie_bitte();
    void test_injury_text_is_split_across_two_lines();
    void test_critical_hit_uses_the_single_line_dungeon_wording();
    void test_normal_hit_flashes_colour_five();
    void test_kill_grants_experience_gold_and_victory_block();
    void test_gold_depends_on_dungeon_level_not_on_the_monster();
    void test_a_deeper_level_widens_the_gold_range();
    void test_player_defeat_ends_the_combat();
    void test_player_flee_reports_the_original_retreat_block();
    void test_player_flee_deducts_the_original_table_penalty();
    void test_player_flee_uses_the_experience_table_like_the_g64();
    void test_player_flee_penalty_cannot_push_experience_below_zero();
    void test_monster_flight_ends_the_combat_like_a_victory();
    void test_kobold_steals_food_instead_of_attacking();
    void test_spellcaster_monster_can_stun_the_player();
    void test_poison_monster_raises_the_poison_level_on_a_hit();
    void test_stun_monster_stuns_the_player_on_a_hit();
    void test_high_dexterity_prevents_the_hit_side_effect();
    void test_monster_without_special_ability_has_no_hit_side_effect();
    void test_stunned_player_cannot_act();
    void test_monster_hit_message_uses_the_dungeon_line_break();
    void test_the_injury_ladder_measures_against_the_table_value();
    void test_the_old_denominator_would_report_a_different_rung();
    void test_a_monster_above_the_table_threshold_never_flees();
    Int _smallest_vitality_above_flee_threshold(Int table_value);
    void test_a_monster_below_the_table_threshold_does_flee();
    Int _color_of(Ref<DungeonCombatState> state, String line);
    void test_the_opening_is_yellow_around_a_white_konflikt_line();
    void test_attack_and_counterattack_carry_the_original_colors();
    void test_a_medium_hit_leaves_a_blank_line_instead_of_a_word();
    void test_fleeing_ends_with_two_blank_lines();
    void test_an_enemy_with_exactly_zero_life_still_stands();
    void test_poison_kills_only_at_exactly_zero();
    void test_only_a_fled_animal_keeps_the_last_key();
    void test_combat_loot_is_capped_like_the_original();
    void test_an_odd_damage_value_opens_one_more_point();
    void test_the_kobold_rolls_with_the_quarter_of_the_food();
};

String TestDungeonCombatState::suite_name() {
    return "dungeon_combat_state"_s;
}

Ref<CharacterData> TestDungeonCombatState::_character(Int attack, Int defense, Int dexterity) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 3;
    character->attack = attack;
    character->defense = defense;
    character->dexterity = dexterity;
    character->intelligence = 0;
    character->strength = 10;
    character->vitality = 200;
    character->vitality_max = 200;
    character->food = 40;
    return character;
}

Ref<DungeonCombatState> TestDungeonCombatState::_combat(Int seed_value, Int monster, Ref<CharacterData> character) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<DungeonCombatState> state = make<DungeonCombatState>();
    bool ok = state->initialize(monster, character != nullptr ? character : _character(), 3, rng);
    assert_true(ok, "Kampf muss initialisierbar sein"_s);
    return state;
}

bool TestDungeonCombatState::_contains(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Aufbau ---

void TestDungeonCombatState::test_combat_vitality_is_one_and_a_half_times_the_table_value() {
    // Z. 1076 "ML=INT(1.5*PEEK(50628+M))".
    Ref<DungeonCombatState> state = _combat(1);
    Int base = to_int(DungeonMonsterStats::get_stats(GOBLIN)["vitality_max"_s]);
    assert_eq(state->monster_vitality_max, Int(1.5 * double(base)));
    assert_eq(state->monster_vitality, state->monster_vitality_max);
}

void TestDungeonCombatState::test_encounter_message_matches_the_original_opening() {
    Ref<DungeonCombatState> state = _combat(1);
    TypedArray<String> lines = state->build_encounter_messages();
    assert_eq(lines[0], state->monster_name);
    assert_eq(lines[1], "GREIFT AN!"_s);
    assert_eq(lines[2], ""_s);
    assert_eq(lines[3], "--- KONFLIKT ---"_s);
    assert_eq(lines[4], ""_s);
    assert_eq(lines[5], "DU BENUTZT"_s);
}

void TestDungeonCombatState::test_monster_graphic_and_color_are_resolved() {
    Ref<DungeonCombatState> state = _combat(1);
    assert_false(DungeonMonsterGraphics::get_graphic(state->monster_graphic_id).is_empty());
    assert_true(state->monster_color_index >= 0 && state->monster_color_index <= 15);
}

// --- Keine Bewegung (der Kernunterschied) ---

void TestDungeonCombatState::test_movement_is_refused_with_the_original_message() {
    // Z. 1130/1200: es gibt kein Kampffeld, nur eine Abweisung.
    Ref<DungeonCombatState> state = _combat(1);
    TypedArray<String> messages = state->attempt_move();
    assert_eq(messages[0], "BEWEGEN...?"_s);
    assert_eq(messages[1], "ERST KÄMPFEN!"_s);
}

void TestDungeonCombatState::test_refused_movement_still_costs_the_turn() {
    // Der Original-Pfad endet mit GOTO2000 -- der Gegner handelt trotzdem.
    bool found = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, GOBLIN, character);
        Int before = character->vitality;
        state->attempt_move();
        if (character->vitality < before) {
            found = true;
            break;
        }
    }
    assert_true(found, "innerhalb von 200 Seeds muss ein Gegnertreffer nach einem Bewegungsversuch auftreten"_s);
}

void TestDungeonCombatState::test_unknown_command_reports_wie_bitte() {
    Ref<DungeonCombatState> state = _combat(1);
    assert_eq(state->attempt_unknown_command()[0], "WIE BITTE..?"_s);
}

// --- Angriffsmeldungen mit den Dungeon-Umbruechen ---

void TestDungeonCombatState::test_injury_text_is_split_across_two_lines() {
    // Z. 1620-1628: im Dungeon "KAUM"/"ANGEKRATZT.", nicht einzeilig.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value);
        state->monster_vitality_max = 100;
        state->monster_vitality = 100;
        TypedArray<String> messages = state->attack();
        if (!_contains(messages, "ANGEKRATZT"_s)) {
            continue;
        }
        Int index = messages.find("ANGEKRATZT."_s);
        assert_true(index > 0);
        assert_eq(messages[index - 1], "KAUM"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss ein leichter Treffer auftreten"_s);
}

void TestDungeonCombatState::test_critical_hit_uses_the_single_line_dungeon_wording() {
    // Z. 1520: "IST DURCH EINEN" steht im Dungeon auf EINER Zeile.
    bool found = false;
    for (Int seed_value = 0; seed_value < 600; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value);
        TypedArray<String> messages = state->attack();
        if (!_contains(messages, "IST DURCH EINEN"_s)) {
            continue;
        }
        Int index = messages.find("IST DURCH EINEN"_s);
        assert_true(messages[index + 1] == "GUTEN TREFFER"_s || messages[index + 1] == "GLÜCKSTREFFER"_s);
        assert_true(state->last_flash_color_indices.has(6), "kritischer Treffer blitzt Farbe 6"_s);
        found = true;
        break;
    }
    assert_true(found);
}

void TestDungeonCombatState::test_normal_hit_flashes_colour_five() {
    // Z. 1600 "POKE53281,5" -- der Dungeon zeigt keinen Marker, er blitzt.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value);
        state->monster_vitality_max = 100;
        state->monster_vitality = 100;
        TypedArray<String> messages = state->attack();
        if (_contains(messages, "VERFEHLT"_s) || _contains(messages, "PARIERT"_s) || _contains(messages, "DURCH EINEN"_s)) {
            continue;
        }
        assert_true(state->last_flash_color_indices.has(5));
        found = true;
        break;
    }
    assert_true(found);
}

// --- Kampfausgang ---

void TestDungeonCombatState::test_kill_grants_experience_gold_and_victory_block() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, GOBLIN, character);
        state->monster_vitality = 1;
        TypedArray<String> messages = state->attack();
        if (!_contains(messages, "GETÖTET"_s)) {
            continue;
        }
        Int kill_index = messages.find("GETÖTET!"_s);
        assert_eq(messages[kill_index + 1], ""_s);
        assert_eq(messages[kill_index + 2], "DU ERHÄLST"_s);
        assert_true(messages[kill_index + 3].ends_with("PUNKTE."_s));
        assert_true(_contains(messages, "----- SIEG -----"_s));
        assert_true(_contains(messages, "DU ERBEUTEST"_s));
        assert_true(state->victory);
        assert_true(state->combat_finished);
        assert_gt(state->gold_awarded, 0);
        assert_eq(character->gold, state->gold_awarded);
        found = true;
        break;
    }
    assert_true(found);
}

// Z. 1710 `G=FNR(INT((P-6178)/144)*4)+1`, mit `FNR(X)=INT(X*RND(TI)+1)`
// aus Z. 11004: der Wurf liefert 1..Ebene*4, das `+1` dahinter verschiebt
// ihn auf **2..Ebene*4+1**.
//
// Der Test hat bis zum 2026-08-21 `>= 1 and <= 2*4` geprueft und damit den
// Fehler festgeschrieben (Abweichung Nr. 126) -- obwohl sein eigener
// Kommentar die richtige Formel zitierte. Eine Spanne zu pruefen genuegt
// deshalb nicht: **beide Grenzen muessen auch erreicht werden**, sonst
// haette ein um eins verschobener Bereich weiter gepasst.
void TestDungeonCombatState::test_gold_depends_on_dungeon_level_not_on_the_monster() {
    Int level = 2;
    Int lowest = 999;
    Int highest = 0;
    Int rounds = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<DungeonCombatState> state = make<DungeonCombatState>();
        state->initialize(GOBLIN, character, level, rng);
        state->monster_vitality = 1;
        if (!_contains(state->attack(), "GETÖTET"_s)) {
            continue;
        }
        rounds += 1;
        lowest = mini(lowest, state->gold_awarded);
        highest = maxi(highest, state->gold_awarded);
        assert_true(
            state->gold_awarded >= 2 && state->gold_awarded <= level * 4 + 1,
            "%d liegt ausserhalb 2..%d"_s % array({state->gold_awarded, level * 4 + 1}));
    }
    assert_gt(rounds, 30, "zu wenige Siege gewuerfelt -- der Test misst nichts"_s);
    assert_eq(lowest, 2, "die Untergrenze wurde nie erreicht"_s);
    assert_eq(highest, level * 4 + 1, "die Obergrenze wurde nie erreicht"_s);
}

// Bewegliches Pruefmass daneben: die Ebene muss den Bereich auch wirklich
// bewegen. Auf Ebene 1 endet er bei 5, auf Ebene 9 bei 37 -- waere das Gold
// eine feste Zahl, bliebe der Test oben trotzdem gruen.
void TestDungeonCombatState::test_a_deeper_level_widens_the_gold_range() {
    Dictionary highest_by_level;
    for (Int level : array_of<Int>({1, 9})) {
        Int highest = 0;
        for (Int seed_value = 0; seed_value < 200; ++seed_value) {
            Ref<CharacterData> character = _character(20, 0);
            Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
            rng->set_seed(seed_value);
            Ref<DungeonCombatState> state = make<DungeonCombatState>();
            state->initialize(GOBLIN, character, level, rng);
            state->monster_vitality = 1;
            if (!_contains(state->attack(), "GETÖTET"_s)) {
                continue;
            }
            highest = maxi(highest, state->gold_awarded);
        }
        highest_by_level.set(level, highest);
    }
    assert_eq(to_int(highest_by_level[1]), Int(1) * 4 + 1);
    assert_eq(to_int(highest_by_level[9]), Int(9) * 4 + 1);
}

void TestDungeonCombatState::test_player_defeat_ends_the_combat() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        character->vitality = 1;
        Ref<DungeonCombatState> state = _combat(seed_value, GOBLIN, character);
        state->attempt_move();
        if (!state->defeat) {
            continue;
        }
        assert_true(state->combat_finished);
        assert_eq(state->phase, DungeonCombatState::Phase::DEFEAT);
        assert_eq(character->vitality, 0);
        found = true;
        break;
    }
    assert_true(found);
}

// --- Flucht (in BEIDEN Dungeons vorhanden, Gegenprobe twnm/twnp) ---

void TestDungeonCombatState::test_player_flee_reports_the_original_retreat_block() {
    Ref<DungeonCombatState> state = _combat(1);
    TypedArray<String> messages = state->flee();
    assert_eq(messages[0], "RÜCKZUG"_s);
    assert_eq(messages[2], "-- DU FLIEHST --"_s);
    assert_true(_contains(messages, "FÜR DEINE"_s));
    assert_true(_contains(messages, "FEIGHEIT WERDEN"_s));
    assert_true(_contains(messages, "ABGEZOGEN!"_s));
    assert_true(state->escaped);
    assert_true(state->combat_finished);
    assert_false(state->victory);
}

void TestDungeonCombatState::test_player_flee_deducts_the_original_table_penalty() {
    // Z. 1810/1830: L=PEEK(50484+M), danach EF=EF+(-L) mit Untergrenze 0.
    // GOBLIN steht noch in den echten 12 Tabellenbytes -> Abzug 3.
    Ref<CharacterData> character = _character();
    character->experience = 100;
    Ref<DungeonCombatState> state = _combat(1, GOBLIN, character);
    TypedArray<String> messages = state->flee();
    assert_eq(state->experience_penalty, 3);
    assert_eq(character->experience, 97);
    // Original: PRINT"DIR "L"PUNKTE" -- BASIC setzt das Vorzeichenleerzeichen
    // vor die Zahl, Z. 13110 entfernt es an anderer Stelle bewusst per MID$.
    assert_true(_contains(messages, "DIR  3 PUNKTE"_s));
}

// UMGEDREHT 2026-08-23: hier stand
// `test_player_flee_reproduces_the_original_table_overflow` und verlangte
// fuer die HOEHLENSPINNE (Index 16) den Wert **176** -- was die
// Referenzauflage aus dem Fremdblock hinter der 12 Byte kurzen
// Fluchttabelle liest. Die G64 schreibt in Z. 1810 `L=PEEK(50596+M)` und
// trifft damit die Erfahrungstabelle; seit der Projektregel "bei Zweifel
// gilt die G64" ist der Abzug gleich der Belohnung, also 13.
//
// Der Test bleibt an derselben Stelle stehen, statt geloescht zu werden:
// er ist die Gegenprobe dafuer, dass die Adresse nicht zurueckrutscht.
void TestDungeonCombatState::test_player_flee_uses_the_experience_table_like_the_g64() {
    Ref<CharacterData> character = _character();
    character->experience = 200;
    Ref<DungeonCombatState> state = _combat(1, 16, character);
    TypedArray<String> messages = state->flee();
    assert_eq(state->experience_penalty, 13, "HOEHLENSPINNE: Abzug = Belohnung"_s);
    assert_eq(character->experience, 187);
    assert_true(_contains(messages, "DIR  13 PUNKTE"_s));
    assert_false(_contains(messages, "DIR  176 PUNKTE"_s), "der Ueberlaufwert der Referenzauflage darf nicht zurueckkommen"_s);
}

void TestDungeonCombatState::test_player_flee_penalty_cannot_push_experience_below_zero() {
    // Z. 13130 "IFEF<.THENEF=.".
    Ref<CharacterData> character = _character();
    character->experience = 10;
    Ref<DungeonCombatState> state = _combat(1, 16, character);
    state->flee();
    assert_eq(character->experience, 0);
}

void TestDungeonCombatState::test_monster_flight_ends_the_combat_like_a_victory() {
    // Z. 2800-2810: das Monster verschwindet, der Kampf endet aber ueber
    // denselben Beutepfad (GOTO1710) -- inklusive Gold, ohne Toetung.
    bool found = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value);
        state->monster_vitality_max = 100;
        state->monster_vitality = 1;
        TypedArray<String> messages = state->attempt_move();
        if (!_contains(messages, "GEFLOHEN"_s)) {
            continue;
        }
        assert_true(state->monster_fled);
        assert_true(state->combat_finished);
        assert_false(_contains(messages, "GETÖTET"_s), "Flucht ist keine Toetung"_s);
        assert_true(_contains(messages, "----- SIEG -----"_s));
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 400 Seeds muss die 1/3-Fluchtprobe greifen"_s);
}

// --- Fest verdrahtete Sonderfaelle ---

void TestDungeonCombatState::test_kobold_steals_food_instead_of_attacking() {
    // Z. 2040/2940-2946.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, KOBOLD, character);
        Int food_before = character->food;
        TypedArray<String> messages = state->attempt_move();
        if (!_contains(messages, "STIEHLT"_s)) {
            continue;
        }
        assert_true(_contains(messages, "DIR NAHRUNG!"_s));
        assert_true(character->food < food_before, "Nahrung muss sinken"_s);
        assert_true(state->last_flash_color_indices.has(8));
        found = true;
        break;
    }
    assert_true(found);
}

void TestDungeonCombatState::test_spellcaster_monster_can_stun_the_player() {
    // Z. 2030/2910-2930: nur ZAUBERER/DÄMON/BALROG, 20 % pro Zug,
    // Klugheitswurf wehrt ab (hier Intelligenz 0 -> misslingt immer).
    bool found = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, ZAUBERER, character);
        TypedArray<String> messages = state->attempt_move();
        if (!_contains(messages, "DIE MAGIE DES"_s)) {
            continue;
        }
        assert_true(_contains(messages, "HAT DICH"_s));
        assert_true(_contains(messages, "BETÄUBT!"_s));
        assert_true(character->stunned);
        assert_true(character->stun_turns_remaining >= 2 && character->stun_turns_remaining <= 7);
        found = true;
        break;
    }
    assert_true(found);
}

// --- Treffer-Zusatzeffekt (Z. 2360-2430) ---
//
// Diese vier Tests schliessen eine Luecke: `_apply_hit_side_effect()` war
// gebaut, aber von keinem Test beruehrt -- er betrifft 10 der 32
// Dungeon-Monster (`special_ability_id != 0`). Nicht zu verwechseln mit dem
// Zauberer-Betaeubungszauber aus Z. 2030/2910-2930, den
// test_spellcaster_monster_can_stun_the_player() abdeckt: der hier haengt
// an einem gelandeten Nahkampftreffer, nicht an einem eigenen Zugzweig.

void TestDungeonCombatState::test_poison_monster_raises_the_poison_level_on_a_hit() {
    // Z. 2360 "J=PEEK(50788+M):IFJ=.ORFNR(20)<=GEGOTO2490", Z. 2420-2430:
    // Giftfaktor +1, gedeckelt bei 9. Geschicklichkeit 0 -> der Wurf
    // misslingt immer, der Effekt haengt dann nur noch am Treffer selbst.
    bool found = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, SANDVIPER, character);
        TypedArray<String> messages = state->attempt_move();
        if (!messages.has("GETROFFEN"_s)) {
            continue;
        }
        // Z. 2400: das Ausrufezeichen wird ueberschrieben, "UND" steht mit
        // der Wirkung auf einer Zeile (Nr. 383).
        assert_true(messages.has("UND VERGIFTET!"_s), "ability 1 muss vergiften"_s);
        assert_eq(character->poison_level, 1);
        assert_false(character->stunned, "Gift darf nicht zusaetzlich betaeuben"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 400 Seeds muss ein Treffer landen"_s);
}

void TestDungeonCombatState::test_stun_monster_stuns_the_player_on_a_hit() {
    // Z. 2410 "POKE49279,FNR(6)+1" -- dieselbe 1..6+1-Formel wie beim
    // Gegner-Betaeubungszauber, aber ausgeloest durch ability 2.
    bool found = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, HOEHLENSPINNE, character);
        TypedArray<String> messages = state->attempt_move();
        if (!messages.has("GETROFFEN"_s)) {
            continue;
        }
        // Z. 2400: das Ausrufezeichen wird ueberschrieben, "UND" steht mit
        // der Wirkung auf einer Zeile (Nr. 383).
        assert_true(messages.has("UND BETÄUBT!"_s), "ability 2 muss betaeuben"_s);
        assert_true(character->stunned);
        // Gewuerfelt sind 2 bis 7, der naechste Zugbeginn hat schon einen
        // abgezogen (Z. 1100 `GOSUB3500`).
        assert_true(character->stun_turns_remaining >= 1 && character->stun_turns_remaining <= 6);
        assert_eq(character->poison_level, 0, "Betaeubung darf nicht zusaetzlich vergiften"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 400 Seeds muss ein Treffer landen"_s);
}

void TestDungeonCombatState::test_high_dexterity_prevents_the_hit_side_effect() {
    // Z. 2360 "ORFNR(20)<=GE": bei Geschicklichkeit 20 kann FNR(20) den Wurf
    // nie ueberbieten -- der Treffer sitzt, der Zusatzeffekt bleibt aus.
    Int hits = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0, 20);
        Ref<DungeonCombatState> state = _combat(seed_value, SANDVIPER, character);
        TypedArray<String> messages = state->attempt_move();
        if (!_contains(messages, "GETROFFEN!"_s)) {
            continue;
        }
        hits += 1;
        assert_false(_contains(messages, "VERGIFTET!"_s));
        assert_eq(character->poison_level, 0);
    }
    assert_true(hits > 0, "es muessen ueberhaupt Treffer vorgekommen sein"_s);
}

void TestDungeonCombatState::test_monster_without_special_ability_has_no_hit_side_effect() {
    // Z. 2360 "IFJ=.": der GOBLIN (special_ability_id 0) loest nie einen
    // Zusatzeffekt aus, auch bei Geschicklichkeit 0 nicht.
    assert_eq(to_int(DungeonMonsterStats::get_stats(GOBLIN)["special_ability_id"_s]), 0);
    Int hits = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, GOBLIN, character);
        TypedArray<String> messages = state->attempt_move();
        if (!_contains(messages, "GETROFFEN!"_s)) {
            continue;
        }
        hits += 1;
        assert_false(_contains(messages, "VERGIFTET!"_s));
        assert_false(_contains(messages, "BETÄUBT!"_s));
        assert_eq(character->poison_level, 0);
        assert_false(character->stunned);
    }
    assert_true(hits > 0, "es muessen ueberhaupt Treffer vorgekommen sein"_s);
}

void TestDungeonCombatState::test_stunned_player_cannot_act() {
    // Z. 1108.
    Ref<CharacterData> character = _character(20, 0);
    CombatStatusEffectService::apply_player_stun(character, 5);
    Ref<DungeonCombatState> state = _combat(1, GOBLIN, character);
    TypedArray<String> messages = state->attack();
    assert_eq(messages[0], "DU BIST BETÄUBT."_s);
}

void TestDungeonCombatState::test_monster_hit_message_uses_the_dungeon_line_break() {
    // Z. 2344-2350: "<NAME>" / "HAT DICH" / "<Intensitaet>" / "GETROFFEN!"
    // -- anders umbrochen als auf der Weltkarte.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, GOBLIN, character);
        TypedArray<String> messages = state->attempt_move();
        if (!_contains(messages, "GETROFFEN!"_s)) {
            continue;
        }
        Int index = messages.find("GETROFFEN!"_s);
        assert_true(index >= 2);
        assert_true(messages.has("HAT DICH"_s));
        assert_true(state->last_flash_color_indices.has(2), "Gegnertreffer blitzt Farbe 2"_s);
        found = true;
        break;
    }
    assert_true(found);
}

// Abweichung Nr. 138. Der Nenner beider Verhaeltnisrechnungen ist der
// **Tabellenwert**, nicht das Kampfmaximum:
//
//   1076 …ML=INT(1.5*PEEK(50628+M))
//   1620 SYS5681:L=ML/PEEK(50628+M):IFL>.8THENPRINT"KAUM{13}"…
//   2020 Z1=1:IFML/PEEK(50628+M)<.21AND1=FNR(3)GOTO2800
//
// `L` startet damit bei **1,5** und faellt bis 0. Der Port teilte durch
// `monster_vitality_max` und lag um den Faktor 1,5 daneben: die Staffel
// sprang zu frueh weiter, und die Flucht griff bei 21 % statt bei 14 % der
// Kampfvitalitaet.
void TestDungeonCombatState::test_the_injury_ladder_measures_against_the_table_value() {
    Ref<DungeonCombatState> state = _combat(1);
    Int table_value = state->monster_vitality_table_value;
    assert_gt(table_value, 0, "der Tabellenwert muss gesetzt sein"_s);
    assert_eq(state->monster_vitality_max, Int(1.5 * double(table_value)));
    // Zwei Drittel der Kampfvitalitaet sind genau der Tabellenwert -- also
    // L = 1,0 und damit weit ueber der 0,8-Schwelle.
    state->monster_vitality = table_value;
    assert_eq(state->_injury_lines(), array_of<String>({"KAUM"_s, "ANGEKRATZT."_s}), "L = 1,0 liegt ueber 0,8"_s);
    // Erst unter 80 % des TABELLENwerts geht es weiter.
    state->monster_vitality = Int(double(table_value) * 0.75);
    assert_eq(state->_injury_lines(), array_of<String>({"LEICHT"_s, "VERLETZT."_s}), "L = 0,75"_s);
}

// Das bewegliche Pruefmass: mit dem alten Nenner faellt derselbe Zustand in
// eine andere Stufe. Ohne diesen Gegenfall waere der Test darueber auch
// dann gruen, wenn beide Nenner dasselbe ergaeben.
void TestDungeonCombatState::test_the_old_denominator_would_report_a_different_rung() {
    Ref<DungeonCombatState> state = _combat(1);
    Int table_value = state->monster_vitality_table_value;
    Int vitality = table_value;
    double old_ratio = double(vitality) / double(state->monster_vitality_max);
    double new_ratio = double(vitality) / double(table_value);
    assert_true(old_ratio <= 0.8, "der alte Nenner haette %f ergeben"_s % old_ratio);
    assert_true(new_ratio > 0.8, "der richtige Nenner ergibt %f"_s % new_ratio);
}

// Z. 2020: Flucht erst unter 21 % des TABELLENwerts, also unter 14 % der
// Kampfvitalitaet. Geprueft ueber viele Runden mit festem Seed, damit die
// 1/3-Wahrscheinlichkeit nicht zum Los wird.
void TestDungeonCombatState::test_a_monster_above_the_table_threshold_never_flees() {
    Int fled = 0;
    Int checked = 0;
    for (Int seed_value = 0; seed_value < 600; ++seed_value) {
        // SCHLEIM statt GOBLIN: die Luecke zwischen beiden Nennern ist nur
        // bei genuegend grossem Tabellenwert mit GANZEN Zahlen besetzt. Der
        // Goblin hat 6 -- zwischen 0,21*6 = 1,26 und 0,315*6 = 1,89 liegt
        // keine ganze Zahl, die beiden Fassungen sind dort nicht
        // unterscheidbar. Der Schleim hat 20, dort liegen 5 und 6 drin.
        Ref<DungeonCombatState> state = _combat(seed_value, SCHLEIM);
        Int table_value = state->monster_vitality_table_value;
        // Der KLEINSTE Wert, der die 21-%-Schwelle des Originals gerade
        // noch erreicht. Er liegt zwangslaeufig unter 31,5 % des
        // Tabellenwerts und damit unter den 21 % des Kampfmaximums, die der
        // Port frueher als Nenner nahm -- genau die Luecke, in der sich die
        // beiden Fassungen unterscheiden.
        state->monster_vitality = _smallest_vitality_above_flee_threshold(table_value);
        if (checked == 0) {
            // Der Gegenfall, einmal ausgerechnet: mit dem alten Nenner
            // laege derselbe Wert unter der Schwelle.
            assert_true(
                double(state->monster_vitality) / double(state->monster_vitality_max) < DungeonCombatState::FLEE_VITALITY_THRESHOLD,
                "der alte Nenner haette hier Flucht erlaubt"_s);
            assert_true(
                double(state->monster_vitality) / double(table_value) >= DungeonCombatState::FLEE_VITALITY_THRESHOLD,
                "der richtige Nenner haelt den Wert ueber der Schwelle"_s);
        }
        checked += 1;
        state->attempt_move();
        if (state->monster_fled) {
            fled += 1;
        }
    }
    assert_gt(checked, 500, "zu wenige Runden gemessen"_s);
    assert_eq(fled, 0, "ueber der Schwelle darf kein Monster fliehen (%d von %d)"_s % array({fled, checked}));
}

Int TestDungeonCombatState::_smallest_vitality_above_flee_threshold(Int table_value) {
    Int vitality = 1;
    while (double(vitality) / double(table_value) < DungeonCombatState::FLEE_VITALITY_THRESHOLD) {
        vitality += 1;
    }
    return vitality;
}

// Und der Positivfall daneben, damit "flieht nie" nicht durch eine
// abgeschaltete Flucht erfuellt wird.
void TestDungeonCombatState::test_a_monster_below_the_table_threshold_does_flee() {
    Int fled = 0;
    for (Int seed_value = 0; seed_value < 600; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value, SCHLEIM);
        state->monster_vitality = maxi(Int(double(state->monster_vitality_table_value) * 0.1), 1);
        state->attempt_move();
        if (state->monster_fled) {
            fled += 1;
        }
    }
    assert_gt(fled, 0, "unter der Schwelle muss die Flucht vorkommen"_s);
}

// --- Farben und Zeilenbau (Nr. 383) ---

Int TestDungeonCombatState::_color_of(Ref<DungeonCombatState> state, String line) {
    Int index = state->last_messages.find(line);
    assert_true(index >= 0, "Zeile fehlt: "_s + line);
    Int color = DungeonCombatState::COLOR_WHITE;
    for (Dictionary span : state->last_message_color_spans) {
        if (to_int(span["from"_s]) <= index) {
            color = to_int(span["color_index"_s]);
        }
    }
    return color;
}

void TestDungeonCombatState::test_the_opening_is_yellow_around_a_white_konflikt_line() {
    Ref<DungeonCombatState> state = _combat(1);
    TypedArray<String> lines = state->build_encounter_messages();
    assert_eq(_color_of(state, state->monster_name), 7);
    assert_eq(_color_of(state, "--- KONFLIKT ---"_s), 1);
    assert_eq(_color_of(state, "DU BENUTZT"_s), 7);
    assert_eq(lines[lines.size() - 1], ""_s, "Z. 1076 und Z. 1100: zwei Umbrueche vor der Eingabe"_s);
}

void TestDungeonCombatState::test_attack_and_counterattack_carry_the_original_colors() {
    Ref<DungeonCombatState> state = _combat(1, SCHLEIM);
    state->monster_vitality = 9999;
    state->attack();
    assert_eq(_color_of(state, "ATTACKE MIT"_s), 1);
    assert_eq(_color_of(state, "SCHLEIM"_s), 10);
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        state = _combat(seed_value, SCHLEIM);
        state->attempt_move();
        if (state->last_messages.has("HAT DICH"_s)) {
            break;
        }
    }
    assert_eq(_color_of(state, "BEWEGEN...?"_s), 1);
    assert_eq(_color_of(state, "ERST KÄMPFEN!"_s), 7);
    assert_eq(_color_of(state, "HAT DICH"_s), 13);
}

void TestDungeonCombatState::test_a_medium_hit_leaves_a_blank_line_instead_of_a_word() {
    // Z. 2348: 7 bis 9 Punkte -- "HAT DICH", Leerzeile, "GETROFFEN!".
    bool found = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<DungeonCombatState> state = _combat(seed_value, ZYKLOP, character);
        TypedArray<String> messages = state->attempt_move();
        Int at = messages.find("HAT DICH"_s);
        Int damage = 200 - character->vitality;
        if (at < 0 || damage < 7 || damage > 9) {
            continue;
        }
        assert_eq(messages[at + 1], ""_s);
        assert_eq(messages[at + 2], "GETROFFEN!"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 400 Seeds muss ein mittlerer Treffer landen"_s);
}

void TestDungeonCombatState::test_fleeing_ends_with_two_blank_lines() {
    Ref<DungeonCombatState> state = _combat(1);
    TypedArray<String> messages = state->flee();
    assert_eq(messages.slice(messages.size() - 3), array({"ABGEZOGEN!"_s, ""_s, ""_s}));
    assert_eq(_color_of(state, "-- DU FLIEHST --"_s), 1);
    assert_eq(_color_of(state, "ABGEZOGEN!"_s), 7);
}

// Z. 1610 `IFML<.` (Nr. 458): genau null Lebenspunkte toeten nicht.
void TestDungeonCombatState::test_an_enemy_with_exactly_zero_life_still_stands() {
    Int stood_at_zero = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value, SCHLEIM);
        state->monster_vitality = 3;
        TypedArray<String> lines = state->attack();
        if (_contains(lines, "AUF DER"_s) && state->monster_vitality == 0) {
            stood_at_zero += 1;
            assert_false(state->victory && !state->monster_fled);
        }
    }
    assert_true(stood_at_zero > 0, "genau null muss vorkommen"_s);
}

// Z. 2013 `ML=ML-FNR(MG):IFMLGOTO2020` (Nr. 458): das Gift toetet nur bei
// genau null, darunter kaempft der Gegner weiter.
void TestDungeonCombatState::test_poison_kills_only_at_exactly_zero() {
    Int died = 0;
    Int below_zero = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value, SCHLEIM);
        state->monster_vitality = 2;
        state->monster_poison_factor = 5;
        TypedArray<String> lines = state->attempt_move();
        if (_contains(lines, "WURDE DURCH GIFT"_s)) {
            assert_eq(state->monster_vitality, 0);
            died += 1;
        } else if (state->monster_vitality < 0) {
            below_zero += 1;
            assert_true(!state->combat_finished || state->monster_fled);
        }
    }
    assert_true(died > 0, "das Gift muss auch toeten"_s);
    assert_true(below_zero > 0, "unter null muss vorkommen"_s);
}

// Nr. 463: nach Punkten oder Beute hat Z. 10000 die letzte Taste
// ueberschrieben, nur ein geflohenes Tier laesst sie stehen.
void TestDungeonCombatState::test_only_a_fled_animal_keeps_the_last_key() {
    Ref<DungeonCombatState> state = _combat(1);
    state->monster_vitality = 1;
    while (!state->combat_finished) {
        state->attack();
    }
    assert_false(state->keeps_last_key());
    Ref<DungeonCombatState> fled = _combat(1);
    fled->_monster_flees();
    assert_eq(fled->keeps_last_key(), fled->gold_awarded == 0);
    fled = _combat(1, SANDVIPER);
    fled->_monster_flees();
    assert_true(fled->keeps_last_key(), "die Sandviper ist ein Tier ohne Beute"_s);
}

// Z. 3220 `IFGP>5E4THENGP=5E4` (Nr. 464).
void TestDungeonCombatState::test_combat_loot_is_capped_like_the_original() {
    Ref<CharacterData> character = _character();
    character->gold = 50000;
    Ref<DungeonCombatState> state = _combat(1, GOBLIN, character);
    state->monster_vitality = 1;
    while (!state->combat_finished) {
        state->attack();
    }
    assert_true(state->gold_awarded > 0);
    assert_eq(character->gold, 50000);
}

// --- Nr. 545: die angebrochene Obergrenze von FNR(X) ---

void TestDungeonCombatState::test_an_odd_damage_value_opens_one_more_point() {
    // Z. 2340 `K=PEEK(50660+M)/2+2`: SCHLEIM traegt die 5, also K=4.5, L=2 und
    // `FNR(2.5)` -- 3 bis 5 Punkte, der fuenfte in jedem fuenften Treffer.
    assert_eq(to_int(DungeonMonsterStats::get_stats(SCHLEIM)["attack_damage_base"_s]), 5, "Tabellenwert"_s);
    Ref<DungeonCombatState> state = _combat(545, SCHLEIM);
    Dictionary counts;
    Int hits = 0;
    for (Int _i = 0; _i < 3000; ++_i) {
        state->character->vitality = 200;
        state->character->stunned = false;
        state->_resolve_monster_attack();
        Int damage = 200 - state->character->vitality;
        if (damage > 0) {
            hits += 1;
            counts.set(damage, to_int(counts.get(damage, 0)) + 1);
        }
    }
    Array seen = counts.keys();
    seen.sort();
    assert_eq(seen, array({3, 4, 5}), "Schadenswerte"_s);
    double share = double(to_int(counts.get(5, 0))) / double(hits);
    assert_true(share > 0.14 && share < 0.26, "Anteil des angebrochenen Punkts: %.2f"_s % share);
}

void TestDungeonCombatState::test_the_kobold_rolls_with_the_quarter_of_the_food() {
    // Z. 2944 `NA=NA-FNR(NA/4)-4`: aus 50 Rationen werden 5 bis 17 weniger.
    Ref<DungeonCombatState> state = _combat(545, KOBOLD);
    Int most = 0;
    Int least = 99;
    for (Int _i = 0; _i < 2000; ++_i) {
        state->character->food = 50;
        state->_kobold_steals_food();
        Int loss = 50 - state->character->food;
        most = maxi(most, loss);
        least = mini(least, loss);
    }
    assert_eq(least, 5, "kleinster Verlust"_s);
    assert_eq(most, 17, "groesster Verlust"_s);
}

static const ClassBinder<TestDungeonCombatState> binder_TestDungeonCombatState(
    "TestDungeonCombatState", "res://tests/test_dungeon_combat_state.gd", [](ClassInfo& c) {
        c.test(
            "test_combat_vitality_is_one_and_a_half_times_the_table_value",
            &TestDungeonCombatState::test_combat_vitality_is_one_and_a_half_times_the_table_value);
        c.test(
            "test_encounter_message_matches_the_original_opening",
            &TestDungeonCombatState::test_encounter_message_matches_the_original_opening);
        c.test("test_monster_graphic_and_color_are_resolved", &TestDungeonCombatState::test_monster_graphic_and_color_are_resolved);
        c.test(
            "test_movement_is_refused_with_the_original_message",
            &TestDungeonCombatState::test_movement_is_refused_with_the_original_message);
        c.test("test_refused_movement_still_costs_the_turn", &TestDungeonCombatState::test_refused_movement_still_costs_the_turn);
        c.test("test_unknown_command_reports_wie_bitte", &TestDungeonCombatState::test_unknown_command_reports_wie_bitte);
        c.test("test_injury_text_is_split_across_two_lines", &TestDungeonCombatState::test_injury_text_is_split_across_two_lines);
        c.test(
            "test_critical_hit_uses_the_single_line_dungeon_wording",
            &TestDungeonCombatState::test_critical_hit_uses_the_single_line_dungeon_wording);
        c.test("test_normal_hit_flashes_colour_five", &TestDungeonCombatState::test_normal_hit_flashes_colour_five);
        c.test(
            "test_kill_grants_experience_gold_and_victory_block",
            &TestDungeonCombatState::test_kill_grants_experience_gold_and_victory_block);
        c.test(
            "test_gold_depends_on_dungeon_level_not_on_the_monster",
            &TestDungeonCombatState::test_gold_depends_on_dungeon_level_not_on_the_monster);
        c.test("test_a_deeper_level_widens_the_gold_range", &TestDungeonCombatState::test_a_deeper_level_widens_the_gold_range);
        c.test("test_player_defeat_ends_the_combat", &TestDungeonCombatState::test_player_defeat_ends_the_combat);
        c.test(
            "test_player_flee_reports_the_original_retreat_block",
            &TestDungeonCombatState::test_player_flee_reports_the_original_retreat_block);
        c.test(
            "test_player_flee_deducts_the_original_table_penalty",
            &TestDungeonCombatState::test_player_flee_deducts_the_original_table_penalty);
        c.test(
            "test_player_flee_uses_the_experience_table_like_the_g64",
            &TestDungeonCombatState::test_player_flee_uses_the_experience_table_like_the_g64);
        c.test(
            "test_player_flee_penalty_cannot_push_experience_below_zero",
            &TestDungeonCombatState::test_player_flee_penalty_cannot_push_experience_below_zero);
        c.test(
            "test_monster_flight_ends_the_combat_like_a_victory",
            &TestDungeonCombatState::test_monster_flight_ends_the_combat_like_a_victory);
        c.test("test_kobold_steals_food_instead_of_attacking", &TestDungeonCombatState::test_kobold_steals_food_instead_of_attacking);
        c.test("test_spellcaster_monster_can_stun_the_player", &TestDungeonCombatState::test_spellcaster_monster_can_stun_the_player);
        c.test(
            "test_poison_monster_raises_the_poison_level_on_a_hit",
            &TestDungeonCombatState::test_poison_monster_raises_the_poison_level_on_a_hit);
        c.test("test_stun_monster_stuns_the_player_on_a_hit", &TestDungeonCombatState::test_stun_monster_stuns_the_player_on_a_hit);
        c.test(
            "test_high_dexterity_prevents_the_hit_side_effect", &TestDungeonCombatState::test_high_dexterity_prevents_the_hit_side_effect);
        c.test(
            "test_monster_without_special_ability_has_no_hit_side_effect",
            &TestDungeonCombatState::test_monster_without_special_ability_has_no_hit_side_effect);
        c.test("test_stunned_player_cannot_act", &TestDungeonCombatState::test_stunned_player_cannot_act);
        c.test(
            "test_monster_hit_message_uses_the_dungeon_line_break",
            &TestDungeonCombatState::test_monster_hit_message_uses_the_dungeon_line_break);
        c.test(
            "test_the_injury_ladder_measures_against_the_table_value",
            &TestDungeonCombatState::test_the_injury_ladder_measures_against_the_table_value);
        c.test(
            "test_the_old_denominator_would_report_a_different_rung",
            &TestDungeonCombatState::test_the_old_denominator_would_report_a_different_rung);
        c.test(
            "test_a_monster_above_the_table_threshold_never_flees",
            &TestDungeonCombatState::test_a_monster_above_the_table_threshold_never_flees);
        c.test(
            "test_a_monster_below_the_table_threshold_does_flee",
            &TestDungeonCombatState::test_a_monster_below_the_table_threshold_does_flee);
        c.test(
            "test_the_opening_is_yellow_around_a_white_konflikt_line",
            &TestDungeonCombatState::test_the_opening_is_yellow_around_a_white_konflikt_line);
        c.test(
            "test_attack_and_counterattack_carry_the_original_colors",
            &TestDungeonCombatState::test_attack_and_counterattack_carry_the_original_colors);
        c.test(
            "test_a_medium_hit_leaves_a_blank_line_instead_of_a_word",
            &TestDungeonCombatState::test_a_medium_hit_leaves_a_blank_line_instead_of_a_word);
        c.test("test_fleeing_ends_with_two_blank_lines", &TestDungeonCombatState::test_fleeing_ends_with_two_blank_lines);
        c.test(
            "test_an_enemy_with_exactly_zero_life_still_stands",
            &TestDungeonCombatState::test_an_enemy_with_exactly_zero_life_still_stands);
        c.test("test_poison_kills_only_at_exactly_zero", &TestDungeonCombatState::test_poison_kills_only_at_exactly_zero);
        c.test("test_only_a_fled_animal_keeps_the_last_key", &TestDungeonCombatState::test_only_a_fled_animal_keeps_the_last_key);
        c.test("test_combat_loot_is_capped_like_the_original", &TestDungeonCombatState::test_combat_loot_is_capped_like_the_original);
        c.test("test_an_odd_damage_value_opens_one_more_point", &TestDungeonCombatState::test_an_odd_damage_value_opens_one_more_point);
        c.test(
            "test_the_kobold_rolls_with_the_quarter_of_the_food",
            &TestDungeonCombatState::test_the_kobold_rolls_with_the_quarter_of_the_food);
    });

}  // namespace ddd
