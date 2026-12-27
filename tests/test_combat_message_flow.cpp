// Uebersetzt aus tests/test_combat_message_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_movement_rules.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die originalgetreue Kampftextausgabe und den Fluchtverlauf
// angeschlagener Gegner (siehe docs/combat_message_flow_analysis.md).
// Ergaenzt test_combat_attack.gd (Trefferformel/Schaden) -- hier geht es
// ausschliesslich um WELCHE Zeilen in welcher Reihenfolge entstehen.
class TestCombatMessageFlow : public McpTestSuite {
    DDD_CLASS(TestCombatMessageFlow, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int defense = 10, Int strength = 10, Int dexterity = 0);
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<CombatState> _attack_combat(Int seed_value, Ref<CharacterData> character);
    Ref<CombatAction> _attack_action(Ref<CombatState> combat, Vector2i direction = Vector2i::RIGHT);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_hit_message_starts_with_name_and_ist();
    void test_miss_and_parry_keep_bare_name_line();
    void test_critical_hit_prints_durch_einen_block();
    void test_non_critical_hit_has_no_extra_lines();
    void test_kill_message_uses_original_umlauts_and_blank_lines();
    void test_kill_message_never_repeats_enemy_name();
    void test_enemy_hit_intensity_lines_match_original_thresholds();
    void test_enemy_hit_message_starts_with_name_hat();
    void test_poison_side_effect_requires_matching_ability_and_failed_dexterity();
    void test_a_lethal_bite_neither_poisons_nor_stuns();
    void test_high_dexterity_prevents_side_effect();
    void test_ability_type_8_has_no_side_effect();
    void test_stun_side_effect_for_ability_type_9();
    void test_enemy_marker_tile_and_color_per_ability_id();
    void test_random_marker_colors_stay_within_the_original_sets();
    void test_enemy_marker_tiles_exist_in_the_atlas();
    void test_enemy_attack_animation_carries_marker_tile_and_color();
    void test_nesselbaum_side_effect_can_be_poison_or_stun();
    void test_wounded_enemy_leaving_the_field_reports_geflohen();
    Ref<CombatState> _ranged_combat(Int seed_value, Ref<CharacterData> character, Int weapon_index, Int distance);
    Ref<CombatAction> _ranged_action(Ref<CombatState> combat);
    void test_melee_attack_shows_marker_only_on_target_cell();
    void test_ranged_attack_path_covers_every_cell_before_the_target();
    void test_blocked_ranged_shot_shows_marker_on_the_obstacle_cell();
    void test_shot_leaving_the_field_never_shows_a_cell_outside_the_map();
    void test_marker_color_follows_the_equipped_weapon();
    void test_marker_color_variants_exist_in_the_tile_atlas();
    void test_hit_marker_keeps_its_original_red_color();
    void test_blowgun_hit_reports_poison_and_counts_as_a_hit();
    Ref<CombatState> _line_combat(Int seed_value, Ref<CharacterData> character, Int distance, Int ability_id);
    void test_ranged_capable_enemy_attacks_from_distance();
    void test_melee_only_enemy_never_attacks_from_distance();
    void test_ability_type_7_is_excluded_from_ranged_attack();
    void test_no_ranged_attack_off_line();
    void test_diagonal_line_allows_ranged_attack();
    void test_blocked_projectile_fizzles_without_message();
    void test_melee_attack_path_stays_empty();
    void test_healthy_enemy_never_flees();
};

String TestCombatMessageFlow::suite_name() {
    return "combat_message_flow"_s;
}

Ref<CharacterData> TestCombatMessageFlow::_character(Int attack, Int defense, Int strength, Int dexterity) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->attack = attack;
    character->defense = defense;
    character->strength = strength;
    character->dexterity = dexterity;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

Ref<WorldEncounterData> TestCombatMessageFlow::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("bridge_message_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatState> TestCombatMessageFlow::_attack_combat(Int seed_value, Ref<CharacterData> character) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    combat->character = character;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    return combat;
}

Ref<CombatAction> TestCombatMessageFlow::_attack_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

Ref<CombatAction> TestCombatMessageFlow::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    return action;
}

bool TestCombatMessageFlow::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Spielerangriff: Namenszeile und Kritischtreffer-Zeilen (Analyse 1) ---

void TestCombatMessageFlow::test_hit_message_starts_with_name_and_ist() {
    // Original Z. 124/132: "IST" haengt an der Namenszeile, es gibt keine
    // eigenstaendige "<NAME>"-Zeile bei einem tatsaechlichen Treffer.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s) || _messages_contain(result->messages, "PARIERT"_s)) {
            continue;
        }
        assert_eq(result->messages[0], "TROLL IST"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss mindestens ein Treffer auftreten"_s);
}

void TestCombatMessageFlow::test_miss_and_parry_keep_bare_name_line() {
    // Gegenprobe: Fehlschlag (Z. 126) und Parade (Z. 131) zeigen den Namen
    // OHNE "IST", weil beide vor Z. 132 abbiegen.
    bool found_miss = false;
    bool found_parry = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(3, 0));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s)) {
            assert_eq(result->messages[0], "TROLL"_s);
            found_miss = true;
        } else if (_messages_contain(result->messages, "PARIERT"_s)) {
            assert_eq(result->messages[0], "TROLL"_s);
            found_parry = true;
        }
        if (found_miss && found_parry) {
            break;
        }
    }
    assert_true(found_miss, "Fehlschlag muss innerhalb von 400 Seeds auftreten"_s);
    assert_true(found_parry, "Parade muss innerhalb von 400 Seeds auftreten"_s);
}

void TestCombatMessageFlow::test_critical_hit_prints_durch_einen_block() {
    // Z. 127-129: nur bei J<3 erscheinen zwei Zusatzzeilen zwischen
    // Namenszeile und Verletzungs-/Toetungstext.
    bool found_good = false;
    bool found_lucky = false;
    for (Int seed_value = 0; seed_value < 600; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!_messages_contain(result->messages, "DURCH EINEN"_s)) {
            continue;
        }
        assert_eq(result->messages[0], "TROLL IST"_s);
        assert_eq(result->messages[1], "DURCH EINEN"_s);
        if (result->messages[2] == "GUTEN TREFFER"_s) {
            found_good = true;
        } else if (result->messages[2] == "GLÜCKSTREFFER"_s) {
            found_lucky = true;
        } else {
            assert_true(false, "unerwartete dritte Zeile: %s"_s % result->messages[2]);
        }
        if (found_good && found_lucky) {
            break;
        }
    }
    assert_true(found_good, "GUTEN TREFFER (J=2) muss innerhalb von 600 Seeds auftreten"_s);
    assert_true(found_lucky, "GLÜCKSTREFFER (J=1) muss innerhalb von 600 Seeds auftreten"_s);
}

void TestCombatMessageFlow::test_non_critical_hit_has_no_extra_lines() {
    // Normaler Treffer bleibt exakt zweizeilig: "<NAME> IST" + Verletzungstext.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s) || _messages_contain(result->messages, "PARIERT"_s)) {
            continue;
        }
        if (_messages_contain(result->messages, "DURCH EINEN"_s) || _messages_contain(result->messages, "GETÖTET"_s)) {
            continue;
        }
        assert_eq(result->messages.size(), 2);
        assert_eq(result->messages[0], "TROLL IST"_s);
        found = true;
        break;
    }
    assert_true(found, "normaler Treffer muss innerhalb von 300 Seeds auftreten"_s);
}

// --- Toetungsmeldung (Analyse 2) ---

void TestCombatMessageFlow::test_kill_message_uses_original_umlauts_and_blank_lines() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        combat->enemy_actors[0]->current_vitality = 0;  // jeder Treffer toetet (Nr. 432)
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!_messages_contain(result->messages, "GETÖTET"_s)) {
            continue;
        }
        Int index = result->messages.find("GETÖTET!"_s);
        assert_true(index > 0, "GETÖTET! darf nie die erste Zeile sein -- davor steht die Namenszeile"_s);
        assert_eq(result->messages[index - 1], "TROLL IST"_s);
        assert_eq(result->messages[index + 1], ""_s, "Leerzeile zwischen GETÖTET! und DU ERHÄLST (Z. 535)"_s);
        assert_eq(result->messages[index + 2], "DU ERHÄLST"_s);
        assert_true(result->messages[index + 3].ends_with("PUNKTE."_s));
        found = true;
        break;
    }
    assert_true(found, "toedlicher Treffer muss innerhalb von 300 Seeds auftreten"_s);
}

void TestCombatMessageFlow::test_kill_message_never_repeats_enemy_name() {
    // Regression: die Namenszeile stammt jetzt vom Aufrufer -- sie darf
    // dadurch nicht doppelt entstehen.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        combat->enemy_actors[0]->current_vitality = 1;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!_messages_contain(result->messages, "GETÖTET"_s)) {
            continue;
        }
        Int name_lines = 0;
        for (String message : result->messages) {
            if (message.begins_with("TROLL"_s)) {
                name_lines += 1;
            }
        }
        assert_eq(name_lines, 1, "der Gegnername darf in einer Toetungsmeldung genau einmal vorkommen"_s);
        found = true;
        break;
    }
    assert_true(found);
}

// --- Gegnertreffer: Intensitaetsstufen (Analyse 3) ---

void TestCombatMessageFlow::test_enemy_hit_intensity_lines_match_original_thresholds() {
    // Direkte Pruefung der Zeilenaufteilung je Endschaden K (Z. 189-194).
    Ref<CombatState> combat = _attack_combat(1, _character());
    assert_eq(combat->_enemy_hit_intensity_lines(1), array_of<String>({"DICH SEHR"_s, "SCHWACH"_s, "GETROFFEN!"_s}));
    assert_eq(combat->_enemy_hit_intensity_lines(3), array_of<String>({"DICH SCHWACH"_s, "GETROFFEN!"_s}));
    assert_eq(combat->_enemy_hit_intensity_lines(5), array_of<String>({"DICH LEICHT"_s, "GETROFFEN!"_s}));
    assert_eq(combat->_enemy_hit_intensity_lines(8), array_of<String>({"DICH GETROFFEN!"_s}));
    assert_eq(combat->_enemy_hit_intensity_lines(11), array_of<String>({"DICH SCHWER"_s, "GETROFFEN!"_s}));
    assert_eq(combat->_enemy_hit_intensity_lines(13), array_of<String>({"DICH SEHR"_s, "SCHWER"_s, "GETROFFEN!"_s}));
}

void TestCombatMessageFlow::test_enemy_hit_message_starts_with_name_hat() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality >= vitality_before) {
            continue;
        }
        assert_eq(combat->last_enemy_turn_messages[0], "TROLL HAT"_s);
        assert_true(_messages_contain(combat->last_enemy_turn_messages, "GETROFFEN!"_s));
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss ein Gegnertreffer auftreten"_s);
}

// --- Zusatzeffekt nach Gegnertreffer (Analyse 4) ---

void TestCombatMessageFlow::test_poison_side_effect_requires_matching_ability_and_failed_dexterity() {
    // Typ 1 (SANDVIPER/VAMPIR/...) vergiftet, sobald der
    // Geschicklichkeitswurf misslingt (hier GE=0 -> misslingt immer).
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0, 10, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 1);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality >= vitality_before) {
            continue;
        }
        assert_true(_messages_contain(combat->last_enemy_turn_messages, "UND VERGIFTET!"_s));
        assert_eq(character->poison_level, 1);
        found = true;
        break;
    }
    assert_true(found);
}

void TestCombatMessageFlow::test_a_lethal_bite_neither_poisons_nor_stuns() {
    // Abweichung Nr. 544: Z. 194 springt beim Tod nach Z. 530, die Wuerfe
    // und Meldungen aus Z. 195-200 kommen nicht mehr dran.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0, 10, 0);
        character->vitality = 1;
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 1);
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality > 0) {
            continue;
        }
        assert_eq(character->poison_level, 0);
        assert_false(_messages_contain(combat->last_enemy_turn_messages, "VERGIFTET"_s));
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss ein Treffer toeten"_s);
}

void TestCombatMessageFlow::test_high_dexterity_prevents_side_effect() {
    // GE=20 -> FNR(20)<=GE gelingt immer, Z. 195 springt am Effekt vorbei.
    bool checked = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0, 10, 20);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 1);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality >= vitality_before) {
            continue;
        }
        assert_false(_messages_contain(combat->last_enemy_turn_messages, "VERGIFTET"_s));
        assert_eq(character->poison_level, 0);
        checked = true;
        break;
    }
    assert_true(checked);
}

void TestCombatMessageFlow::test_ability_type_8_has_no_side_effect() {
    // EINHORN (Typ 8) steht in der Original-Typliste, seine Markerfarbe 14
    // loest aber weder Gift noch Betaeubung aus (Z. 196).
    bool checked = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0, 10, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 8);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality >= vitality_before) {
            continue;
        }
        assert_false(_messages_contain(combat->last_enemy_turn_messages, "VERGIFTET"_s));
        assert_false(_messages_contain(combat->last_enemy_turn_messages, "BETÄUBT"_s));
        assert_eq(character->poison_level, 0);
        assert_false(character->stunned);
        checked = true;
        break;
    }
    assert_true(checked);
}

void TestCombatMessageFlow::test_stun_side_effect_for_ability_type_9() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0, 10, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 9);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality >= vitality_before) {
            continue;
        }
        assert_true(_messages_contain(combat->last_enemy_turn_messages, "UND BETÄUBT!"_s));
        assert_true(character->stunned);
        // Z. 198 "FNR(6)+1" -> 2..7 Runden.
        assert_true(character->stun_turns_remaining >= 2 && character->stun_turns_remaining <= 7);
        found = true;
        break;
    }
    assert_true(found);
}

// --- Gegner-Markerzeichen und -farbe (Analyse 11.7) ---

void TestCombatMessageFlow::test_enemy_marker_tile_and_color_per_ability_id() {
    // Z. 169-175: Zeichen 21 fuer Typ 0/1/3/7, Zeichen 22 fuer alle uebrigen
    // ueber 1, Zeichen 24/25 fuer Typ 10/11. Farben laut Z. 169-173.
    Dictionary expectations = dict(
        {{0, array({21, 7})},
         {1, array({21, 13})},
         {3, array({21, 7})},
         {7, array({21, 7})},
         {2, array({22, 14})},
         {4, array({22, 10})},
         {5, array({22, 13})},
         {8, array({22, 14})},
         {9, array({22, 4})},
         {10, array({24, 15})},
         {11, array({25, 15})}});
    Ref<CombatState> combat = _attack_combat(1, _character());
    for (Int ability_id : each<Int>(expectations.keys())) {
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, ability_id);
        Dictionary appearance = combat->_enemy_marker_appearance(combat->enemy_actors[0]);
        Array expected = expectations[ability_id].to<Array>();
        assert_eq(appearance["tile_id"_s], to_int(expected[0]), "Zeichen fuer Typ %d"_s % ability_id);
        assert_eq(appearance["color_index"_s], to_int(expected[1]), "Farbe fuer Typ %d"_s % ability_id);
    }
}

void TestCombatMessageFlow::test_random_marker_colors_stay_within_the_original_sets() {
    // Z. 176/177: Typ 12 wuerfelt 4/10/13, Typ 14 wuerfelt 4/13. Beide Mengen
    // sind die ausgerechneten BASIC-Ausdruecke (wahr = -1!).
    Dictionary seen = dict({{12, Dictionary()}, {14, Dictionary()}});
    for (Int seed_value = 0; seed_value < 120; ++seed_value) {
        for (Int ability_id : array_of<Int>({12, 14})) {
            Ref<CombatState> combat = _attack_combat(seed_value, _character());
            combat->enemy_actors[0]->metadata.set("special_ability_id"_s, ability_id);
            Int color = combat->_enemy_marker_appearance(combat->enemy_actors[0])["color_index"_s].to<Int>();
            assert_true(
                CombatState::ENEMY_MARKER_RANDOM_COLORS()[ability_id].to<TypedArray<Int>>().has(color),
                "unerwartete Farbe %d fuer Typ %d"_s % array({color, ability_id}));
            seen[ability_id].set(color, true);
        }
    }
    assert_eq(invoke(seen[12], "size"_s), 3, "Typ 12 muss alle drei Farben erreichen"_s);
    assert_eq(invoke(seen[14], "size"_s), 2, "Typ 14 muss beide Farben erreichen"_s);
}

void TestCombatMessageFlow::test_enemy_marker_tiles_exist_in_the_atlas() {
    // Jedes Original-Markerzeichen samt Farbe braucht eine eigene Atlaskachel.
    Int default_22 = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(22);
    assert_true(default_22 >= 0, "Zeichen 22 muss im Kampfatlas liegen"_s);
    assert_eq(to_int(CombatTilesetBuilder::get_tile_metadata(22)["foreground_color_index"_s]), 14);
    for (Int color_index : array_of<Int>({4, 10, 13})) {
        Int variant_x = CombatTilesetBuilder::get_atlas_x_for_marker_color(22, color_index);
        assert_true(variant_x >= 0);
        assert_true(variant_x != default_22, "Farbe %d braucht eine eigene Kachel"_s % color_index);
    }
    for (Int tile_id : array_of<Int>({24, 25})) {
        assert_true(CombatTilesetBuilder::get_atlas_x_for_original_tile_id(tile_id) >= 0);
    }
}

void TestCombatMessageFlow::test_enemy_attack_animation_carries_marker_tile_and_color() {
    // Die Darstellung muss beim Controller ankommen, nicht nur intern
    // berechnet werden.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 5);
        combat->apply_player_action(_wait_action(combat));
        if (combat->last_enemy_attack_animations.is_empty()) {
            continue;
        }
        Dictionary event = combat->last_enemy_attack_animations[0];
        assert_eq(to_int(event["tile_id"_s]), 22);
        assert_eq(to_int(event["color_index"_s]), 13);
        found = true;
        break;
    }
    assert_true(found);
}

void TestCombatMessageFlow::test_nesselbaum_side_effect_can_be_poison_or_stun() {
    // Korrektur einer frueheren Fehlrechnung: Z. 177 liefert die Farben 4 UND
    // 13 (nicht 4 und 3). Typ 14 betaeubt also nicht nur, er vergiftet auch --
    // und zwar exakt in den Faellen, in denen die gewuerfelte Markerfarbe 13
    // ist (Z. 196 liest genau diese Farbe).
    bool saw_poison = false;
    bool saw_stun = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0, 10, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 14);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality >= vitality_before) {
            continue;
        }
        Int color = to_int(combat->last_enemy_attack_animations[0]["color_index"_s]);
        if (_messages_contain(combat->last_enemy_turn_messages, "UND VERGIFTET!"_s)) {
            assert_eq(color, 13, "Vergiftung nur bei Markerfarbe 13"_s);
            saw_poison = true;
        } else if (_messages_contain(combat->last_enemy_turn_messages, "UND BETÄUBT!"_s)) {
            assert_eq(color, 4, "Betaeubung nur bei Markerfarbe 4"_s);
            saw_stun = true;
        }
        if (saw_poison && saw_stun) {
            break;
        }
    }
    assert_true(saw_poison, "Typ 14 muss auch vergiften koennen"_s);
    assert_true(saw_stun, "Typ 14 muss auch betaeuben koennen"_s);
}

// --- Gegnerflucht (Analyse 6) ---

void TestCombatMessageFlow::test_wounded_enemy_leaving_the_field_reports_geflohen() {
    // Gegner auf 20 % Vitalitaet direkt am Ostrand, Spieler westlich davon:
    // der Rueckzugsschritt fuehrt aus dem Feld -> "<NAME> IST"/"GEFLOHEN."
    // ohne Toetungsmeldung und ohne Erfahrung.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Ref<CombatActorState> enemy = combat->enemy_actors[0];
        enemy->current_vitality = maxi(Int(double(enemy->vitality_max) * 0.2), 1);
        Int edge_x = combat->map_data->width - 1;
        enemy->position = Vector2i(edge_x, combat->player_actor->position.y);
        combat->player_actor->position = Vector2i(edge_x - 1, combat->player_actor->position.y);
        combat->apply_player_action(_wait_action(combat));
        if (!_messages_contain(combat->last_enemy_turn_messages, "GEFLOHEN"_s)) {
            continue;
        }
        assert_true(combat->last_enemy_turn_messages.has("TROLL IST"_s));
        assert_true(combat->enemy_actors.is_empty(), "geflohener Gegner verlaesst das Kampffeld"_s);
        assert_eq(combat->total_experience_awarded, 0, "Flucht gibt keine Erfahrung"_s);
        assert_false(_messages_contain(combat->last_enemy_turn_messages, "GETÖTET"_s));
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss die 50%-Rueckzugsprobe mindestens einmal greifen"_s);
}

// --- Projektildarstellung des Spielers (Analyse 12) ---

// Kampf mit Fernwaffe: Gegner `distance` Felder oestlich, Bahn dazwischen
// frei (Tile 3 blockiert keine Geschossbahn, siehe
// tests/test_combat_line_of_sight.gd).
Ref<CombatState> TestCombatMessageFlow::_ranged_combat(Int seed_value, Ref<CharacterData> character, Int weapon_index, Int distance) {
    Ref<CombatState> combat = _attack_combat(seed_value, character);
    character->equipped_weapon_id = weapon_index;
    character->owned_weapon_ids = array_of<Int>({weapon_index});
    Vector2i start = Vector2i(1, combat->player_actor->position.y);
    combat->player_actor->position = start;
    combat->enemy_actors[0]->position = start + Vector2i(distance, 0);
    for (Int x = 0, x_end = combat->map_data->width; x < x_end; ++x) {
        combat->map_data->tiles[start.y].set(x, 3);
    }
    CombatAmmunitionService::force_reload(combat->player_actor);
    combat->player_actor->ranged_load_state = CombatAmmunitionService::LOADED;
    return combat;
}

Ref<CombatAction> TestCombatMessageFlow::_ranged_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::RANGED_ATTACK;
    action->direction = Vector2i::RIGHT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::RIGHT;
    return action;
}

void TestCombatMessageFlow::test_melee_attack_shows_marker_only_on_target_cell() {
    // Z. 110: Nahkampfwaffen lassen Z=0, die Bahn besteht aus genau einem
    // Schritt -- keine Zwischenfelder.
    Ref<CombatState> combat = _attack_combat(1, _character(20, 0));
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_eq(result->projectile_path.size(), 0);
    assert_eq(result->projectile_end_position, combat->player_actor->position + Vector2i::RIGHT);
}

void TestCombatMessageFlow::test_ranged_attack_path_covers_every_cell_before_the_target() {
    // Z. 116-119: der Marker wandert Feld fuer Feld, bis er das Ziel erreicht.
    Ref<CharacterData> character = _character(20, 0);
    Ref<CombatState> combat = _ranged_combat(1, character, 11, 4);
    Vector2i start = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_eq(result->projectile_end_position, start + Vector2i(4, 0));
    assert_eq(result->projectile_path, array_of<Vector2i>({start + Vector2i(1, 0), start + Vector2i(2, 0), start + Vector2i(3, 0)}));
}

void TestCombatMessageFlow::test_blocked_ranged_shot_shows_marker_on_the_obstacle_cell() {
    // Z. 117/120: der Marker wird auf dem Hindernisfeld noch gezeigt und erst
    // danach geloescht -- das Hindernisfeld ist deshalb der Endpunkt, nicht
    // das letzte freie Feld davor.
    Ref<CharacterData> character = _character(20, 0);
    Ref<CombatState> combat = _ranged_combat(1, character, 11, 5);
    Vector2i start = combat->player_actor->position;
    Vector2i obstacle = start + Vector2i(3, 0);
    combat->map_data->tiles[obstacle.y].set(obstacle.x, 24);
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(_messages_contain(result->messages, "DANEBEN"_s));
    assert_eq(result->projectile_end_position, obstacle);
    assert_eq(result->projectile_path.size(), 2, "nur die beiden freien Felder davor"_s);
    assert_eq(result->target_actor_id, ""_s, "kein Ziel -> kein Treffer-Doppelkreis"_s);
}

void TestCombatMessageFlow::test_shot_leaving_the_field_never_shows_a_cell_outside_the_map() {
    // Z. 116 prueft den Kartenrand VOR dem Zeichnen -- die Zelle ausserhalb
    // darf nie als Marker erscheinen.
    Ref<CharacterData> character = _character(20, 0);
    Ref<CombatState> combat = _ranged_combat(1, character, 11, 4);
    combat->enemy_actors[0]->position = Vector2i(0, 0);
    Vector2i start = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(_messages_contain(result->messages, "DANEBEN"_s));
    assert_eq(result->projectile_end_position, Vector2i(combat->map_data->width - 1, start.y));
    for (Vector2i cell : result->projectile_path) {
        assert_true(combat->map_data->is_inside(cell), "kein Markerfeld ausserhalb des Kampffelds: %s"_s % cell);
    }
}

void TestCombatMessageFlow::test_marker_color_follows_the_equipped_weapon() {
    // Z. 111-113: SCHLEUDER 15, BLASROHR 13, Waffe >= 16 weiss (1),
    // alles andere 7.
    Dictionary expectations = dict({{0, 7}, {11, 15}, {12, 7}, {13, 13}, {16, 1}, {17, 1}});
    for (Int weapon_index : each<Int>(expectations.keys())) {
        Ref<CharacterData> character = _character(20, 0);
        character->equipped_weapon_id = weapon_index;
        Ref<CombatState> combat = _attack_combat(1, character);
        assert_eq(
            combat->_marker_color_index_for_weapon(), to_int(expectations[weapon_index]),
            "Markerfarbe fuer Waffenindex %d"_s % weapon_index);
    }
}

void TestCombatMessageFlow::test_marker_color_variants_exist_in_the_tile_atlas() {
    // Jede Originalfarbe muss eine EIGENE Atlaskachel haben -- ein
    // stillschweigender Rueckfall auf die gelbe Standardkachel waere eine
    // falsche Darstellung.
    Int default_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(21);
    assert_eq(CombatTilesetBuilder::get_atlas_x_for_marker_color(21, 7), default_x);
    for (Int color_index : array_of<Int>({15, 13, 1})) {
        Int variant_x = CombatTilesetBuilder::get_atlas_x_for_marker_color(21, color_index);
        assert_true(variant_x >= 0);
        assert_true(variant_x != default_x, "Farbe %d braucht eine eigene Atlaskachel"_s % color_index);
    }
}

void TestCombatMessageFlow::test_hit_marker_keeps_its_original_red_color() {
    // Z. 133/187 poken die Farbe des Doppelkreises unbedingt auf 10 -- auch
    // beim Blasrohr, dessen fliegender Punkt gruen ist.
    Dictionary tile = CombatTilesetBuilder::get_tile_metadata(23);
    assert_eq(to_int(tile["foreground_color_index"_s]), 10);
}

void TestCombatMessageFlow::test_blowgun_hit_reports_poison_and_counts_as_a_hit() {
    // Der vergiftende Blasrohrtreffer ist ein regulaerer Treffer und zeigt
    // deshalb denselben Doppelkreis wie jeder andere.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<CombatState> combat = _ranged_combat(seed_value, character, 13, 3);
        combat->enemy_actors[0]->current_vitality = 99;
        combat->enemy_actors[0]->vitality_max = 99;
        Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
        if (!_messages_contain(result->messages, "VERGIFTET"_s)) {
            continue;
        }
        assert_true(result->target_actor_id != ""_s, "ein vergiftender Treffer ist ein Treffer"_s);
        assert_eq(result->projectile_color_index, 13, "Blasrohr fliegt gruen"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss ein Blasrohrtreffer mit Vergiftung auftreten"_s);
}

// --- Distanzangriff (Analyse 10) ---

// Stellt Gegner und Spieler auf dieselbe Zeile mit `distance` Feldern
// Abstand und raeumt die Bahn dazwischen frei (Bruecken-Tile 11 ist fuer
// laufende Akteure begehbar und blockiert daher keine Sichtlinie).
Ref<CombatState> TestCombatMessageFlow::_line_combat(Int seed_value, Ref<CharacterData> character, Int distance, Int ability_id) {
    Ref<CombatState> combat = _attack_combat(seed_value, character);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->metadata.set("special_ability_id"_s, ability_id);
    Vector2i start = Vector2i(1, combat->player_actor->position.y);
    combat->player_actor->position = start;
    enemy->position = start + Vector2i(distance, 0);
    for (Int x = start.x, x_end = start.x + distance + 1; x < x_end; ++x) {
        combat->map_data->tiles[start.y].set(x, CombatMovementRules::WALK_TERRAIN_MAX);
    }
    return combat;
}

void TestCombatMessageFlow::test_ranged_capable_enemy_attacks_from_distance() {
    // Typ >= 2 (ausser 7) greift entlang einer Geraden an, ohne sich zu
    // bewegen (Z. 165-166).
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _line_combat(seed_value, character, 4, 5);
        Vector2i enemy_position_before = combat->enemy_actors[0]->position;
        combat->apply_player_action(_wait_action(combat));
        if (combat->last_enemy_attack_animations.is_empty()) {
            continue;
        }
        assert_eq(combat->enemy_actors[0]->position, enemy_position_before, "ein Distanzangriff verbraucht den Zug statt einer Bewegung"_s);
        Dictionary event = combat->last_enemy_attack_animations[0];
        assert_eq(event["position"_s], combat->player_actor->position, "die Bahn muss den Spieler erreichen"_s);
        assert_eq(event["path"_s].to<Array>().size(), 3, "drei Zwischenfelder bei Distanz 4"_s);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss die 50%-Probe mindestens einmal ausloesen"_s);
}

void TestCombatMessageFlow::test_melee_only_enemy_never_attacks_from_distance() {
    // Typ 1 ist reiner Nahkaempfer (Z. 165 "IFZ2<2...GOTO202") -- er muss
    // sich naehern statt anzugreifen.
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _line_combat(seed_value, character, 4, 1);
        Vector2i enemy_position_before = combat->enemy_actors[0]->position;
        combat->apply_player_action(_wait_action(combat));
        assert_true(combat->last_enemy_attack_animations.is_empty(), "Nahkaempfer darf aus 4 Feldern Entfernung nicht angreifen"_s);
        assert_true(combat->enemy_actors[0]->position != enemy_position_before, "Nahkaempfer muss sich stattdessen naehern"_s);
    }
}

void TestCombatMessageFlow::test_ability_type_7_is_excluded_from_ranged_attack() {
    // Z. 165 nimmt Typ 7 ausdruecklich aus, obwohl er >= 2 ist.
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _line_combat(seed_value, character, 4, 7);
        combat->apply_player_action(_wait_action(combat));
        assert_true(combat->last_enemy_attack_animations.is_empty());
    }
}

void TestCombatMessageFlow::test_no_ranged_attack_off_line() {
    // Weder gleiche Zeile/Spalte noch exakte Diagonale (Z. 166) -> Bewegung.
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _line_combat(seed_value, character, 4, 5);
        // Gegner um ein Feld versetzen: dx=4, dy=1 ist keine gueltige Linie.
        combat->enemy_actors[0]->position += Vector2i::DOWN;
        combat->apply_player_action(_wait_action(combat));
        assert_true(combat->last_enemy_attack_animations.is_empty());
    }
}

void TestCombatMessageFlow::test_diagonal_line_allows_ranged_attack() {
    // |DX| = |DY| ist eine gueltige Angriffslinie (Z. 166).
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Ref<CombatActorState> enemy = combat->enemy_actors[0];
        enemy->metadata.set("special_ability_id"_s, 5);
        Vector2i start = Vector2i(1, 1);
        combat->player_actor->position = start;
        enemy->position = start + Vector2i(3, 3);
        for (Int i = 0; i < 4; ++i) {
            combat->map_data->tiles[start.y + i].set(start.x + i, CombatMovementRules::WALK_TERRAIN_MAX);
        }
        combat->apply_player_action(_wait_action(combat));
        if (combat->last_enemy_attack_animations.is_empty()) {
            continue;
        }
        assert_eq(combat->last_enemy_attack_animations[0]["position"_s], start);
        found = true;
        break;
    }
    assert_true(found);
}

void TestCombatMessageFlow::test_blocked_projectile_fizzles_without_message() {
    // Z. 182: eine an einem Hindernis gestoppte Bahn verpufft stumm -- kein
    // Schaden, keine Textmeldung, aber ein sichtbarer Markerabbruch.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _line_combat(seed_value, character, 4, 5);
        Vector2i blocking_cell = combat->player_actor->position + Vector2i(2, 0);
        // Tile 24 ist eines der drei Original-Hindernisse der Gegnerbahn
        // (Z. 181: 24/25/>=70). Wasser blockiert dagegen NICHT, siehe
        // tests/test_combat_line_of_sight.gd::test_water_does_not_block_the_line().
        combat->map_data->tiles[blocking_cell.y].set(blocking_cell.x, 24);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (combat->last_enemy_attack_animations.is_empty()) {
            continue;
        }
        Dictionary event = combat->last_enemy_attack_animations[0];
        assert_eq(event["position"_s], blocking_cell, "Marker stoppt am Hindernis"_s);
        assert_false(truthy(event["hit"_s]));
        assert_eq(character->vitality, vitality_before, "verpuffte Bahn verursacht keinen Schaden"_s);
        assert_true(combat->last_enemy_turn_messages.is_empty(), "verpuffte Bahn erzeugt keine Textmeldung"_s);
        found = true;
        break;
    }
    assert_true(found);
}

void TestCombatMessageFlow::test_melee_attack_path_stays_empty() {
    // Regression: der Nahkampf laeuft jetzt durch dieselbe Bahnpruefung, darf
    // aber unveraendert ohne Zwischenfelder auskommen.
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->apply_player_action(_wait_action(combat));
        if (combat->last_enemy_attack_animations.is_empty()) {
            continue;
        }
        Dictionary event = combat->last_enemy_attack_animations[0];
        assert_eq(event["path"_s].to<Array>().size(), 0);
        assert_eq(event["position"_s], combat->player_actor->position);
        found = true;
        break;
    }
    assert_true(found);
}

void TestCombatMessageFlow::test_healthy_enemy_never_flees() {
    // Gegenprobe: ueber 20 % Vitalitaet gibt es keinen Rueckzug, auch nicht
    // am Kartenrand.
    for (Int seed_value = 0; seed_value < 50; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Ref<CombatActorState> enemy = combat->enemy_actors[0];
        Int edge_x = combat->map_data->width - 1;
        enemy->position = Vector2i(edge_x, combat->player_actor->position.y);
        combat->player_actor->position = Vector2i(edge_x - 1, combat->player_actor->position.y);
        combat->apply_player_action(_wait_action(combat));
        assert_false(_messages_contain(combat->last_enemy_turn_messages, "GEFLOHEN"_s));
        assert_eq(combat->enemy_actors.size(), 1);
    }
}

static const ClassBinder<TestCombatMessageFlow> binder_TestCombatMessageFlow(
    "TestCombatMessageFlow", "res://tests/test_combat_message_flow.gd", [](ClassInfo& c) {
        c.test("test_hit_message_starts_with_name_and_ist", &TestCombatMessageFlow::test_hit_message_starts_with_name_and_ist);
        c.test("test_miss_and_parry_keep_bare_name_line", &TestCombatMessageFlow::test_miss_and_parry_keep_bare_name_line);
        c.test("test_critical_hit_prints_durch_einen_block", &TestCombatMessageFlow::test_critical_hit_prints_durch_einen_block);
        c.test("test_non_critical_hit_has_no_extra_lines", &TestCombatMessageFlow::test_non_critical_hit_has_no_extra_lines);
        c.test(
            "test_kill_message_uses_original_umlauts_and_blank_lines",
            &TestCombatMessageFlow::test_kill_message_uses_original_umlauts_and_blank_lines);
        c.test("test_kill_message_never_repeats_enemy_name", &TestCombatMessageFlow::test_kill_message_never_repeats_enemy_name);
        c.test(
            "test_enemy_hit_intensity_lines_match_original_thresholds",
            &TestCombatMessageFlow::test_enemy_hit_intensity_lines_match_original_thresholds);
        c.test("test_enemy_hit_message_starts_with_name_hat", &TestCombatMessageFlow::test_enemy_hit_message_starts_with_name_hat);
        c.test(
            "test_poison_side_effect_requires_matching_ability_and_failed_dexterity",
            &TestCombatMessageFlow::test_poison_side_effect_requires_matching_ability_and_failed_dexterity);
        c.test("test_a_lethal_bite_neither_poisons_nor_stuns", &TestCombatMessageFlow::test_a_lethal_bite_neither_poisons_nor_stuns);
        c.test("test_high_dexterity_prevents_side_effect", &TestCombatMessageFlow::test_high_dexterity_prevents_side_effect);
        c.test("test_ability_type_8_has_no_side_effect", &TestCombatMessageFlow::test_ability_type_8_has_no_side_effect);
        c.test("test_stun_side_effect_for_ability_type_9", &TestCombatMessageFlow::test_stun_side_effect_for_ability_type_9);
        c.test("test_enemy_marker_tile_and_color_per_ability_id", &TestCombatMessageFlow::test_enemy_marker_tile_and_color_per_ability_id);
        c.test(
            "test_random_marker_colors_stay_within_the_original_sets",
            &TestCombatMessageFlow::test_random_marker_colors_stay_within_the_original_sets);
        c.test("test_enemy_marker_tiles_exist_in_the_atlas", &TestCombatMessageFlow::test_enemy_marker_tiles_exist_in_the_atlas);
        c.test(
            "test_enemy_attack_animation_carries_marker_tile_and_color",
            &TestCombatMessageFlow::test_enemy_attack_animation_carries_marker_tile_and_color);
        c.test(
            "test_nesselbaum_side_effect_can_be_poison_or_stun", &TestCombatMessageFlow::test_nesselbaum_side_effect_can_be_poison_or_stun);
        c.test(
            "test_wounded_enemy_leaving_the_field_reports_geflohen",
            &TestCombatMessageFlow::test_wounded_enemy_leaving_the_field_reports_geflohen);
        c.test(
            "test_melee_attack_shows_marker_only_on_target_cell",
            &TestCombatMessageFlow::test_melee_attack_shows_marker_only_on_target_cell);
        c.test(
            "test_ranged_attack_path_covers_every_cell_before_the_target",
            &TestCombatMessageFlow::test_ranged_attack_path_covers_every_cell_before_the_target);
        c.test(
            "test_blocked_ranged_shot_shows_marker_on_the_obstacle_cell",
            &TestCombatMessageFlow::test_blocked_ranged_shot_shows_marker_on_the_obstacle_cell);
        c.test(
            "test_shot_leaving_the_field_never_shows_a_cell_outside_the_map",
            &TestCombatMessageFlow::test_shot_leaving_the_field_never_shows_a_cell_outside_the_map);
        c.test("test_marker_color_follows_the_equipped_weapon", &TestCombatMessageFlow::test_marker_color_follows_the_equipped_weapon);
        c.test(
            "test_marker_color_variants_exist_in_the_tile_atlas",
            &TestCombatMessageFlow::test_marker_color_variants_exist_in_the_tile_atlas);
        c.test("test_hit_marker_keeps_its_original_red_color", &TestCombatMessageFlow::test_hit_marker_keeps_its_original_red_color);
        c.test(
            "test_blowgun_hit_reports_poison_and_counts_as_a_hit",
            &TestCombatMessageFlow::test_blowgun_hit_reports_poison_and_counts_as_a_hit);
        c.test("test_ranged_capable_enemy_attacks_from_distance", &TestCombatMessageFlow::test_ranged_capable_enemy_attacks_from_distance);
        c.test(
            "test_melee_only_enemy_never_attacks_from_distance", &TestCombatMessageFlow::test_melee_only_enemy_never_attacks_from_distance);
        c.test(
            "test_ability_type_7_is_excluded_from_ranged_attack",
            &TestCombatMessageFlow::test_ability_type_7_is_excluded_from_ranged_attack);
        c.test("test_no_ranged_attack_off_line", &TestCombatMessageFlow::test_no_ranged_attack_off_line);
        c.test("test_diagonal_line_allows_ranged_attack", &TestCombatMessageFlow::test_diagonal_line_allows_ranged_attack);
        c.test("test_blocked_projectile_fizzles_without_message", &TestCombatMessageFlow::test_blocked_projectile_fizzles_without_message);
        c.test("test_melee_attack_path_stays_empty", &TestCombatMessageFlow::test_melee_attack_path_stays_empty);
        c.test("test_healthy_enemy_never_flees", &TestCombatMessageFlow::test_healthy_enemy_never_flees);
    });

}  // namespace ddd
