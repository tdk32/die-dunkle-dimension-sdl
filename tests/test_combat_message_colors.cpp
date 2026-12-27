// Uebersetzt aus tests/test_combat_message_colors.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Abweichung Nr. 286 — die Farbe eines Kampfmeldungsblocks steht im Original
// auf derselben `PRINT`-Zeile wie sein Anfang und gilt bis zum nächsten
// Farbbyte.
//
//   twna 124  SYS5681:PRINT"{96}"M$(M(I))" ";        Spielerangriff  hellrot 10
//   twna 146  SYS5681:PRINT"{99}"M$(M(I))" IST{13}"  Gegnervergiftung  hellgrün 13
//   twna 334  SYS5681:PRINT"{9E}"M$(J);              Flächenzauber     gelb 7
//   twna 189  SYS5681:PRINT"{99}"M$(M(I))" HAT{13}"  Gegnertreffer     hellgrün 13
//   twna 216  …PRINT"{99}"M$(M(I))" IST{13}"         Gegner flieht     hellgrün 13
//   twna 161  …PRINT"{96}"M$(M(I));                  Gegner-Gifttod    hellrot 10
//   twna 221  …PRINT"{9A}ZAUBERBANN{13}"             Bann              hellblau 14
//
// **Vier verschiedene Farben allein für Blöcke, die mit dem Gegnernamen
// anfangen** — eine einzelne „Ergebnisfarbe" kann es also nicht geben.
//
// Bis zum 2026-09-08 erriet `_result_message_color()` sie aus dem TEXT
// („enthält GETÖTET! oder HAT PARIERT.?"). Das war die Verallgemeinerung
// EINER Live-Messung (2026-08-05), und in beiden damals beobachteten Fällen
// starb oder parierte der Gegner. **Überlebte er, kam der Block weiss
// heraus** — am 2026-09-08 im Farbspeicher `$D800` des laufenden Originals
// nachgemessen:
//
//   HELLROT    SEESCHLANGE / VERFEHLT!
//   hellgrün   SEESCHLANGE HAT / DICH LEICHT / GETROFFEN!
//
// Geprüft wird hier die **Spanne**, nicht die gerenderte Farbe: die Spanne
// ist die Originalangabe, das Rendern ist Sache des Textfensters (dessen
// eigene Suite prüft es).
class TestCombatMessageColors : public McpTestSuite {
    DDD_CLASS(TestCombatMessageColors, McpTestSuite)
public:
    static constexpr Int LIGHT_RED = 10;
    static constexpr Int LIGHT_GREEN = 13;
    static constexpr Int YELLOW = 7;
    static constexpr Int LIGHT_BLUE = 14;

    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int defense = 10);
    Ref<WorldEncounterData> _encounter();
    Ref<CombatState> _combat(Int seed_value, Ref<CharacterData> character);
    Ref<CombatAction> _attack_action(Ref<CombatState> combat);
    Int _first_span_color(Array spans);
    bool _contains(TypedArray<String> messages, String keyword);
    void test_the_attack_block_is_light_red_even_when_the_enemy_survives();
    void test_the_attack_block_keeps_its_colour_when_the_enemy_dies_or_parries();
    void test_the_enemy_turn_block_is_light_green();
    void test_the_source_names_all_four_original_colours();
};

String TestCombatMessageColors::suite_name() {
    return "combat_message_colors"_s;
}

Ref<CharacterData> TestCombatMessageColors::_character(Int attack, Int defense) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->attack = attack;
    character->defense = defense;
    character->strength = 10;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

Ref<WorldEncounterData> TestCombatMessageColors::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("color_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatState> TestCombatMessageColors::_combat(Int seed_value, Ref<CharacterData> character) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_encounter(), rng);
    combat->character = character;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    return combat;
}

Ref<CombatAction> TestCombatMessageColors::_attack_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = Vector2i::RIGHT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::RIGHT;
    return action;
}

Int TestCombatMessageColors::_first_span_color(Array spans) {
    if (spans.is_empty()) {
        return -1;
    }
    return to_int(spans[0].to<Dictionary>().get("color_index"_s, -1));
}

bool TestCombatMessageColors::_contains(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// **Der Kern des Befunds**: der Angriffsblock ist hellrot, AUCH wenn der
// Gegner überlebt. Genau dieser Fall war bis 2026-09-08 weiss.
void TestCombatMessageColors::test_the_attack_block_is_light_red_even_when_the_enemy_survives() {
    Int surviving = 0;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _combat(seed_value, _character(20, 0));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (result->messages.is_empty()) {
            continue;
        }
        if (_contains(result->messages, "GETÖTET!"_s) || _contains(result->messages, "HAT PARIERT."_s)) {
            continue;
        }
        surviving += 1;
        assert_eq(
            _first_span_color(result->messages_color_spans), LIGHT_RED,
            "Z. 124 `{96}` gilt bis zum Blockende, auch ohne GETÖTET!/HAT PARIERT.: %s"_s % str(result->messages));
        if (surviving >= 5) {
            break;
        }
    }
    assert_true(surviving > 0, "kein einziger Angriff, den der Gegner ueberlebt hat"_s);
}

// Und die Gegenprobe: stirbt oder pariert er, ist es dieselbe Farbe — das
// war schon 2026-08-05 gemessen und darf sich nicht geändert haben.
void TestCombatMessageColors::test_the_attack_block_keeps_its_colour_when_the_enemy_dies_or_parries() {
    Int seen = 0;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _combat(seed_value, _character(20, 0));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!(_contains(result->messages, "GETÖTET!"_s) || _contains(result->messages, "HAT PARIERT."_s))) {
            continue;
        }
        seen += 1;
        assert_eq(
            _first_span_color(result->messages_color_spans), LIGHT_RED, "derselbe Block, dieselbe Farbe: %s"_s % str(result->messages));
        if (seen >= 3) {
            break;
        }
    }
    assert_true(seen > 0, "kein Treffer mit GETÖTET!/HAT PARIERT. in 300 Wuerfen"_s);
}

// Der Gegnerzug ist ein EIGENER Block mit eigener Farbe (Z. 189 `{99}`).
void TestCombatMessageColors::test_the_enemy_turn_block_is_light_green() {
    Int seen = 0;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _combat(seed_value, _character(20, 0));
        combat->apply_player_action(_attack_action(combat));
        if (!_contains(combat->last_enemy_turn_messages, "GETROFFEN!"_s)) {
            continue;
        }
        seen += 1;
        assert_eq(
            _first_span_color(combat->last_enemy_turn_message_color_spans), LIGHT_GREEN,
            "Z. 189 `{99}`: %s"_s % str(combat->last_enemy_turn_messages));
        if (seen >= 3) {
            break;
        }
    }
    assert_true(seen > 0, "kein Gegnertreffer in 300 Wuerfen"_s);
}

// Die Spannen sind **Originalangaben** und müssen deshalb die vier Farben
// kennen, die im Original vorkommen — nicht nur eine.
void TestCombatMessageColors::test_the_source_names_all_four_original_colours() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/combat/combat_state.gd"_s, FileAccess::READ);
    assert_true(file != nullptr, "combat_state.gd nicht lesbar"_s);
    if (file == nullptr) {
        return;
    }
    String source = file->get_as_text();
    file->close();
    for (Array pair : array_of<Array>(
             {array({"COLOR_LIGHT_RED"_s, 10}), array({"COLOR_YELLOW"_s, 7}), array({"COLOR_LIGHT_GREEN"_s, 13}),
              array({"COLOR_LIGHT_BLUE"_s, 14})})) {
        assert_true(
            source.contains("const %s := %d"_s % array({pair[0], pair[1]})),
            "%s muss auf %d stehen (C64-Farbindex)"_s % array({pair[0], pair[1]}));
    }
    // Und die Heuristik darf nicht zurueckkommen.
    Ref<FileAccess> controller = FileAccess::open("res://scripts/combat/combat_field_controller.gd"_s, FileAccess::READ);
    assert_true(controller != nullptr, "combat_field_controller.gd nicht lesbar"_s);
    if (controller == nullptr) {
        return;
    }
    String controller_source = controller->get_as_text();
    controller->close();
    assert_true(
        !controller_source.contains("func _result_message_color("_s), "die Textheuristik _result_message_color() ist zurueck (Nr. 286)"_s);
}

static const ClassBinder<TestCombatMessageColors> binder_TestCombatMessageColors(
    "TestCombatMessageColors", "res://tests/test_combat_message_colors.gd", [](ClassInfo& c) {
        c.test(
            "test_the_attack_block_is_light_red_even_when_the_enemy_survives",
            &TestCombatMessageColors::test_the_attack_block_is_light_red_even_when_the_enemy_survives);
        c.test(
            "test_the_attack_block_keeps_its_colour_when_the_enemy_dies_or_parries",
            &TestCombatMessageColors::test_the_attack_block_keeps_its_colour_when_the_enemy_dies_or_parries);
        c.test("test_the_enemy_turn_block_is_light_green", &TestCombatMessageColors::test_the_enemy_turn_block_is_light_green);
        c.test(
            "test_the_source_names_all_four_original_colours", &TestCombatMessageColors::test_the_source_names_all_four_original_colours);
    });

}  // namespace ddd
