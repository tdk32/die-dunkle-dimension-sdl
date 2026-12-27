// Uebersetzt aus tests/test_dungeon_sounds.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/core/original_timing.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/dungeon3d/dungeon_trap_data.h"
#include "game/dungeon3d/dungeon_trap_result.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/magic/spell_casting_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/world_flag_catalog.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft die Klaenge der beiden Ego-Dungeons (`ddd.twnm.prg` Schatzhoehle
// und `ddd.twnp.prg` Burg Kroloc) -- Bewegung, Licht und die Funde des
// SUCHEN.
//
// Beide Treiber teilen sich fuenf Klangunterroutinen mit denselben
// Zeilennummern und byte-gleichem Inhalt:
//
//   30000  Schritt                    (Z. 220)
//   30050  Geheimgang / Kroloc-Tuer   (Z. 6022 / twnp 6210)
//   30052  magische Tuer gefunden     (Z. 6206, NEUNMAL hintereinander)
//   30053  Wandstoss "RUMMS!"         (Z. 212, mit rotem Blitz)
//   30054  Schatzhoehlentuer geht auf (twnm Z. 6220)
//
// Deshalb tragen die Ereignisse den Praefix `dungeon_`, wo sie in BEIDEN
// stehen, und einen eigenen Namen, wo sich die Aufrufer unterscheiden.
class TestDungeonSounds : public McpTestSuite {
    DDD_CLASS(TestDungeonSounds, McpTestSuite)
public:
    inline static const String BUMP_EFFECT = "twnm_l30053"_s;
    inline static const String STEP_EFFECT = "twnm_l30000"_s;
    // Die Ereignisse dieses Bausteins mit ihrer Originalzeile.
    static const Dictionary& DUNGEON_EVENTS();
    // --- Dungeonkampf (Z. 1012-2930) ----------------------------------------------

    static const Dictionary& COMBAT_EVENTS();
    // --- Schatzhoehle (twnm Z. 5410-5615) -----------------------------------------

    static const Dictionary& TREASURE_EVENTS();
    // --- Grafenkampf in Burg Kroloc (twnp Z. 5383-5645) ---------------------------

    static const Dictionary& KROLOC_EVENTS();

    String suite_name() override;
    Ref<OriginalAudioController> _armed_audio();
    Ref<DungeonLevelData> _level(Array rows);
    Ref<DungeonRuntimeState> _state(Int row, Int col, Int facing = DungeonRuntimeState::Facing::NORTH);
    void test_the_dungeon_events_are_mapped_to_their_original_lines();
    void test_the_shared_events_are_recorded_in_both_drivers();
    void test_the_two_dungeons_open_their_door_with_different_sounds();
    void test_the_wall_bump_carries_its_own_red_flash();
    void test_a_step_forward_sounds();
    void test_bumping_into_a_wall_sounds();
    void test_a_locked_door_is_silent();
    TypedArray<String> _search(
        Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, String dungeon_id = ""_s);
    void test_finding_a_secret_passage_sounds_once();
    void test_finding_nothing_is_silent();
    void test_finding_the_magic_door_sounds_nine_times();
    void test_without_the_magic_armour_the_door_stays_shut_and_quiet();
    void test_the_treasure_cave_door_opens_after_the_nine();
    void test_the_kroloc_door_opens_with_its_own_sound();
    void test_searching_in_the_dark_finds_and_sounds_nothing();
    void test_the_controller_plays_the_turn_sounds_and_the_torch();
    void test_all_seven_events_produce_a_sound();
    void test_poison_and_hunger_sound_differently_than_on_the_world_map();
    void test_the_turn_processor_translates_the_tick_sounds();
    void test_an_unmapped_world_sound_is_dropped();
    void test_the_six_combat_events_are_mapped_to_their_original_lines();
    void test_a_missing_monster_makes_a_sound_but_says_nothing();
    void test_the_encounter_sound_travels_with_the_combat_steps();
    void test_fleeing_sounds();
    void test_the_dungeon_has_its_own_spell_jump_table();
    void test_mag_licht_sounds_nine_times();
    void test_every_other_dungeon_spell_sounds_once();
    void test_the_jump_table_order_is_taken_from_the_original();
    void test_the_dungeon_has_its_own_failure_sound();
    void test_the_controller_plays_the_spell_sounds();
    void test_all_twelve_spell_events_produce_a_sound();
    void test_the_five_treasure_cave_events_are_mapped_to_their_original_lines();
    void test_the_flute_and_the_answer_are_the_only_own_sound_lines();
    void test_the_glass_flute_sounds_three_times();
    void test_the_dragon_claw_opens_the_door_with_a_sound();
    void test_an_unknown_use_word_is_silent();
    void test_the_hoard_gold_sounds_fifty_times();
    void test_all_five_treasure_cave_events_produce_a_sound();
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<GameFlagState> _flag_state();
    Ref<QuestItemState> _quest_items_with_dagger();
    void test_the_eight_kroloc_events_are_mapped_to_their_original_lines();
    void test_both_outcomes_of_a_player_attack_sound();
    void test_only_the_counts_hit_flashes_and_the_flash_belongs_to_the_caller();
    void test_the_count_crumbles_fortynine_times();
    void test_a_wrong_use_word_stays_quiet();
    void test_entering_the_crypt_sounds_only_while_the_count_lives();
    void test_all_eight_kroloc_events_produce_a_sound();
    void test_all_six_combat_events_produce_a_sound();
    void test_bumping_into_a_wall_plays_both_lines_of_the_subroutine();
    void test_the_hit_sound_alone_does_not_drag_anything_along();
    Ref<DungeonTurnResult> _search_result(Int armor_id, String dungeon_id);
    void test_the_door_knocks_before_the_armour_speaks();
    void test_the_door_opens_at_its_own_line();
    void test_the_hoard_gold_rattles_before_the_next_sentence();
    void test_the_acid_drips_before_the_damage_line();
    void test_repeated_strikes_follow_the_measured_loop();
    void test_nine_knocks_take_nine_beats();
};

const Dictionary& TestDungeonSounds::DUNGEON_EVENTS() {
    static const Dictionary value = dict(
        {{"dungeon_step"_s, "twnm Z. 220"_s},
         {"dungeon_bump_into_wall"_s, "twnm Z. 212"_s},
         {"dungeon_light_lit"_s, "twnm Z. 810"_s},
         {"dungeon_search_finds_secret_passage"_s, "twnm Z. 6022"_s},
         {"dungeon_magic_door_found"_s, "twnm Z. 6206"_s},
         {"treasure_cave_magic_door_opens"_s, "twnm Z. 6220"_s},
         {"kroloc_magic_door_opens"_s, "twnp Z. 6210"_s}});
    return value;
}

String TestDungeonSounds::suite_name() {
    return "dungeon_sounds"_s;
}

Ref<OriginalAudioController> TestDungeonSounds::_armed_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    audio->event_catalog->load_from_file();
    audio->reset_event_chain();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// Eine einzelne Ebene aus Tile-Codes; `.` ist begehbar, `#` Mauer,
// `+` Geheimtuer (Code 2), `X` verschlossen (Code 5).
Ref<DungeonLevelData> TestDungeonSounds::_level(Array rows) {
    Int width = to_string(rows[0]).length();
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 0, width, rows.size());
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row_index = 0, row_index_end = rows.size(); row_index < row_index_end; ++row_index) {
        String row = to_string(rows[row_index]);
        for (Int col_index = 0, col_index_end = row.length(); col_index < col_index_end; ++col_index) {
            Int code = DungeonCellData::FREE;
            const String subject = row[col_index];
            if (subject == "#"_s) {
                code = DungeonCellData::WALL;
            } else if (subject == "+"_s) {
                code = DungeonCellData::DOOR;
            } else if (subject == "X"_s) {
                code = DungeonCellData::LOCKED;
            }
            cells.append(make<DungeonCellData>(code, row_index, col_index));
        }
    }
    level->cells = cells;
    return level;
}

Ref<DungeonRuntimeState> TestDungeonSounds::_state(Int row, Int col, Int facing) {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = row;
    state->col = col;
    state->facing = facing;
    state->light_source = DungeonRuntimeState::LightSource::TORCH;
    state->light_remaining = 50;
    return state;
}

// --- Die Belege ---------------------------------------------------------------

// Jedes Ereignis steht mit seiner Originalzeile im Katalog.
void TestDungeonSounds::test_the_dungeon_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(DUNGEON_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(events->get_source_line(event_id), DUNGEON_EVENTS()[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// Die beiden Dungeons sind Spiegel voneinander: was `dungeon_` heisst, muss
// in BEIDEN stehen. Der Katalog fuehrt die Kopie als `also_at`.
void TestDungeonSounds::test_the_shared_events_are_recorded_in_both_drivers() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : array_of<String>(
             {"dungeon_step"_s, "dungeon_bump_into_wall"_s, "dungeon_light_lit"_s, "dungeon_search_finds_secret_passage"_s,
              "dungeon_magic_door_found"_s})) {
        Array also = events->get_event(event_id).get("also_at"_s, Array()).to<Array>();
        bool found = false;
        for (Variant entry : also) {
            if (to_string(entry).begins_with("twnp"_s)) {
                found = true;
            }
        }
        assert_true(found, "%s muss auch in twnp stehen: %s"_s % array({event_id, also}));
    }
}

// Die Tuer geht in den beiden Dungeons mit VERSCHIEDENEN Klaengen auf --
// twnm Z. 6220 ruft `GOSUB30054`, twnp Z. 6210 ruft `GOSUB30050`. Wer hier
// eine Kopie sieht, verdrahtet den falschen Ton.
void TestDungeonSounds::test_the_two_dungeons_open_their_door_with_different_sounds() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    String treasure = events->get_effect_id("treasure_cave_magic_door_opens"_s);
    String kroloc = events->get_effect_id("kroloc_magic_door_opens"_s);
    assert_eq(treasure, "twnm_l30054"_s);
    assert_eq(kroloc, "twnp_l30050"_s);
    assert_true(treasure != kroloc, "zwei Ereignisse, zwei Klangstellen"_s);
}

// Der Wandstoss bringt seinen roten Blitz aus dem Effekt mit: `POKE53281,2`
// steht auf DERSELBEN Zeile wie die SID-Zugriffe. Der Aufrufer (Z. 212) darf
// ihn deshalb nicht selbst faerben.
void TestDungeonSounds::test_the_wall_bump_carries_its_own_red_flash() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    Dictionary effect = catalog->get_effect(BUMP_EFFECT);
    Array flashes = effect.get("screen_flashes"_s, Array()).to<Array>();
    assert_eq(flashes.size(), 2, "rot an, rot aus"_s);
    assert_eq(to_int(flashes[0].to<Dictionary>().get("value"_s, -1)), 2, "C64-Farbe 2 ist rot"_s);
    assert_eq(to_int(flashes[1].to<Dictionary>().get("value"_s, -1)), 0);
}

// --- Bewegung (Z. 210-220) ----------------------------------------------------

// Z. 220: ein ausgefuehrter Schritt klingt.
void TestDungeonSounds::test_a_step_forward_sounds() {
    Ref<DungeonLevelData> level = _level(array({"..."_s, "..."_s, "..."_s}));
    Ref<DungeonRuntimeState> state = _state(2, 1);
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    make<DungeonTurnProcessor>()->_process_move_forward(nullptr, level, state, nullptr, result, make<RandomNumberGenerator>());
    assert_true(result->moved);
    assert_contains(result->sound_event_ids, DungeonMovementService::SOUND_STEP);
}

// Z. 212: gegen eine Mauer gibt es "RUMMS!" -- mit Klang.
void TestDungeonSounds::test_bumping_into_a_wall_sounds() {
    Ref<DungeonLevelData> level = _level(array({"###"_s, "..."_s, "..."_s}));
    Ref<DungeonRuntimeState> state = _state(1, 1);
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    make<DungeonTurnProcessor>()->_process_move_forward(nullptr, level, state, nullptr, result, make<RandomNumberGenerator>());
    assert_true(result->blocked);
    assert_contains(result->messages, DungeonMovementService::MSG_WALL);
    assert_eq(result->sound_event_ids, array({DungeonMovementService::SOUND_BUMP_INTO_WALL}));
}

// Z. 214/216: die verschlossene Tuer ist die ANDERE Art von "blockiert" --
// sie druckt nur und kehrt stumm zurueck, ohne eine Klangunterroutine.
void TestDungeonSounds::test_a_locked_door_is_silent() {
    Ref<DungeonLevelData> level = _level(array({"XXX"_s, "..."_s, "..."_s}));
    Ref<DungeonRuntimeState> state = _state(1, 1);
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    make<DungeonTurnProcessor>()->_process_move_forward(nullptr, level, state, nullptr, result, make<RandomNumberGenerator>());
    assert_true(result->blocked);
    assert_contains(result->messages, DungeonMovementService::MSG_LOCKED_LINES()[0]);
    assert_eq(result->sound_event_ids.size(), 0, "Z. 214/216 rufen keine Klangzeile"_s);
}

// --- SUCHEN (Z. 6000-6220) ----------------------------------------------------

TypedArray<String> TestDungeonSounds::_search(
    Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state, Ref<CharacterData> character, String dungeon_id) {
    TypedArray<String> sounds;
    DungeonDoorService::search(level, state, character, true, dungeon_id, sounds);
    return sounds;
}

// Z. 6022: der Geheimgang bekommt genau einen Ton.
void TestDungeonSounds::test_finding_a_secret_passage_sounds_once() {
    Ref<DungeonLevelData> level = _level(array({"+.."_s, "..."_s, "..."_s}));
    assert_eq(_search(level, _state(1, 0), nullptr), array({DungeonDoorService::SOUND_SECRET_PASSAGE}));
}

// Z. 6090: "NICHTS." ist stumm.
void TestDungeonSounds::test_finding_nothing_is_silent() {
    Ref<DungeonLevelData> level = _level(array({"..."_s, "..."_s, "..."_s}));
    assert_eq(_search(level, _state(1, 1), nullptr).size(), 0);
}

// Z. 6206: `FORI=1TO9:GOSUB30052:NEXT` -- neun Anschlaege, nicht einer. Jeder
// wuerfelt seine Tonhoehe neu (`40+FNR(50)`), deshalb ist die Wiederholung
// hoerbar und keine Verdopplung desselben Klangs.
void TestDungeonSounds::test_finding_the_magic_door_sounds_nine_times() {
    Ref<DungeonLevelData> level = _level(array({"X.."_s, "..."_s, "..."_s}));
    TypedArray<String> sounds = _search(level, _state(1, 0), nullptr);
    assert_eq(sounds.size(), DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS);
    for (String event_id : sounds) {
        assert_eq(event_id, DungeonDoorService::SOUND_MAGIC_DOOR_FOUND);
    }
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    bool randomized = false;
    for (Variant entry : each<Variant>(catalog->get_effect("twnm_l30052"_s).get("static_pokes"_s, Array()))) {
        if (truthy(entry.to<Dictionary>().get("randomized"_s, false))) {
            randomized = true;
        }
    }
    assert_true(randomized, "die Tonhoehe muss je Anschlag neu gewuerfelt werden"_s);
}

// Z. 6206 `IFRS<6GOTO100`: ohne die MAG. RUESTUNG bleibt es bei den neun --
// die Tuer geht gar nicht erst auf.
void TestDungeonSounds::test_without_the_magic_armour_the_door_stays_shut_and_quiet() {
    Ref<DungeonLevelData> level = _level(array({"X.."_s, "..."_s, "..."_s}));
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = 3;
    TypedArray<String> sounds = _search(level, _state(1, 0), character);
    assert_eq(sounds.size(), DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS);
    assert_false(sounds.has(DungeonDoorService::SOUND_TREASURE_CAVE_DOOR_OPENS));
}

// Z. 6220: mit der Ruestung kommt der Oeffnungsklang HINTER die neun.
void TestDungeonSounds::test_the_treasure_cave_door_opens_after_the_nine() {
    Ref<DungeonLevelData> level = _level(array({"X.."_s, "..."_s, "..."_s}));
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    TypedArray<String> sounds = _search(level, _state(1, 0), character);
    assert_eq(sounds.size(), DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS + 1);
    assert_eq(sounds[sounds.size() - 1], DungeonDoorService::SOUND_TREASURE_CAVE_DOOR_OPENS);
}

// twnp Z. 6210: in Burg Kroloc ist es ein anderer Klang -- und er steht
// ZWISCHEN den beiden Saetzen, nicht dahinter.
void TestDungeonSounds::test_the_kroloc_door_opens_with_its_own_sound() {
    Ref<DungeonLevelData> level = _level(array({"X.."_s, "..."_s, "..."_s}));
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    TypedArray<String> sounds = _search(level, _state(1, 0), character, DungeonDoorService::KROLOC_DUNGEON_ID);
    assert_eq(sounds.size(), DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS + 1);
    assert_eq(sounds[sounds.size() - 1], DungeonDoorService::SOUND_KROLOC_DOOR_OPENS);
}

// Ohne Licht findet das SUCHEN die Tuer gar nicht (Z. 6012 `ANDF>.`) -- und
// dann klingt auch nichts.
void TestDungeonSounds::test_searching_in_the_dark_finds_and_sounds_nothing() {
    Ref<DungeonLevelData> level = _level(array({"X.."_s, "..."_s, "..."_s}));
    Ref<DungeonRuntimeState> state = _state(1, 0);
    state->light_source = DungeonRuntimeState::LightSource::NONE;
    state->light_remaining = 0;
    TypedArray<String> sounds;
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, false, ""_s, sounds);
    assert_contains(messages, DungeonDoorService::MSG_NOTHING);
    assert_eq(sounds.size(), 0);
}

// --- Die Verdrahtung ----------------------------------------------------------

// Die Steuerung spielt die Klangliste des Zuges und das Anzuenden.
void TestDungeonSounds::test_the_controller_plays_the_turn_sounds_and_the_torch() {
    String source = FileAccess::get_file_as_string("res://scripts/dungeon3d/dungeon_3d_controller.gd"_s);
    assert_false(source.is_empty(), "Steuerung nicht lesbar"_s);
    assert_true(source.contains("play_shared_event_chain(result.sound_event_ids)"_s), "die Klangliste des Zuges wird nicht gespielt"_s);
    assert_true(source.contains("DungeonLightService.SOUND_LIGHT_LIT"_s), "das Anzuenden klingt nicht"_s);
}

// Alle sieben muessen ueberhaupt klingen.
void TestDungeonSounds::test_all_seven_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : each<String>(DUNGEON_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

// --- Gift und Hunger im Dungeon (Z. 3250/3280) --------------------------------

// Dieselbe Regel wie auf der Weltkarte, ein ANDERER Klang: twna Z. 259/263
// rufen `GOSUB592`, twnm Z. 3250/3280 rufen `GOSUB30054`. Wer den
// Weltkarten-Klang durchreicht, spielt an dieser Stelle den falschen Ton.
void TestDungeonSounds::test_poison_and_hunger_sound_differently_than_on_the_world_map() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_true(
        [&] {
            const String part1 = events->get_effect_id("dungeon_poison_damage"_s);
            const String part2 = events->get_effect_id("world_poison_damage"_s);
            return part1 != part2;
        }(),
        "Gift klingt im Dungeon anders"_s);
    assert_true(
        [&] {
            const String part1 = events->get_effect_id("dungeon_starvation_damage"_s);
            const String part2 = events->get_effect_id("world_starvation_damage"_s);
            return part1 != part2;
        }(),
        "Hunger klingt im Dungeon anders"_s);
    assert_eq(events->get_source_line("dungeon_poison_damage"_s), "twnm Z. 3250"_s);
    assert_eq(events->get_source_line("dungeon_starvation_damage"_s), "twnm Z. 3280"_s);
}

// Der Zug uebersetzt die Weltkarten-Ereignisse des geteilten Zugprozessors
// in die des Dungeons.
void TestDungeonSounds::test_the_turn_processor_translates_the_tick_sounds() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<WorldTurnResult> world_tick = make<WorldTurnResult>();
    world_tick->sound_event_ids = array_of<String>({"world_poison_damage"_s, "world_starvation_damage"_s});
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    processor->_append_tick_sounds(world_tick, result);
    assert_eq(result->sound_event_ids, array({"dungeon_poison_damage"_s, "dungeon_starvation_damage"_s}));
}

// Was im Dungeon nicht vorkommt, wird auch nicht uebersetzt: "VERGIFTET!"
// (twna Z. 266) haengt am Sumpfgelaende, das es hier nicht gibt.
void TestDungeonSounds::test_an_unmapped_world_sound_is_dropped() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<WorldTurnResult> world_tick = make<WorldTurnResult>();
    world_tick->sound_event_ids = array_of<String>({"world_poisoned"_s});
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    processor->_append_tick_sounds(world_tick, result);
    assert_eq(result->sound_event_ids.size(), 0);
}

const Dictionary& TestDungeonSounds::COMBAT_EVENTS() {
    static const Dictionary value = dict(
        {{"dungeon_combat_encounter_starts"_s, "twnm Z. 1012"_s},
         {"dungeon_combat_player_flees"_s, "twnm Z. 1800"_s},
         {"dungeon_combat_enemy_misses"_s, "twnm Z. 2050"_s},
         {"dungeon_combat_enemy_flees"_s, "twnm Z. 2800"_s},
         {"dungeon_combat_spell_warded"_s, "twnm Z. 2922"_s},
         {"dungeon_combat_enemy_spell_hits"_s, "twnm Z. 2930"_s}});
    return value;
}

void TestDungeonSounds::test_the_six_combat_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(events->get_source_line(event_id), COMBAT_EVENTS()[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// **Der Fehlschlag des Monsters ist nicht stumm.** Z. 2050 lautet
// `IFFNR(20)>PEEK(50724+M)THENGOSUB30050:GOTO1100` -- ohne ein Wort, aber
// mit Ton. Im Port stand an dieser Stelle bis 2026-08-10 der Kommentar
// "Fehlschlag ist im Original stumm"; stumm ist nur der TEXT.
void TestDungeonSounds::test_a_missing_monster_makes_a_sound_but_says_nothing() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    assert_true(catalog->has_effect("twnm_l30050"_s), "Z. 2050 ruft GOSUB30050"_s);
    String source = FileAccess::get_file_as_string("res://scripts/dungeon3d/dungeon_combat_state.gd"_s);
    assert_true(source.contains("dungeon_combat_enemy_misses"_s), "der Fehlschlag des Monsters muss klingen"_s);
}

// Die Kampfklaenge reisen alle ueber dieselbe Schrittliste, auch der
// Ueberfall -- sonst braeuchte die Steuerung einen zweiten Klangweg.
void TestDungeonSounds::test_the_encounter_sound_travels_with_the_combat_steps() {
    Ref<DungeonCombatState> combat = make<DungeonCombatState>();
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 50;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    assert_true(combat->initialize(0, character, 1, rng), "Monsterindex 0 muss es geben"_s);
    combat->build_encounter_messages();
    assert_eq(combat->last_combat_steps.size(), 1);
    assert_eq(to_string(combat->last_combat_steps[0].get("sound_event_id"_s, ""_s)), "dungeon_combat_encounter_starts"_s);
}

// Z. 1800: die eigene Flucht klingt, und zwar auf der Zeile mit "RÜCKZUG".
void TestDungeonSounds::test_fleeing_sounds() {
    Ref<DungeonCombatState> combat = make<DungeonCombatState>();
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 50;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    assert_true(combat->initialize(0, character, 1, rng));
    TypedArray<String> lines = combat->flee();
    assert_eq(lines[0], "RÜCKZUG"_s);
    assert_eq(combat->last_combat_steps.size(), 1);
    assert_eq(to_string(combat->last_combat_steps[0].get("sound_event_id"_s, ""_s)), "dungeon_combat_player_flees"_s);
}

// --- Zauber im Dungeon (twnm Z. 4050-4804) ------------------------------------
//
// Der Ego-Dungeon hat eine EIGENE Sprungtabelle, und sie ist nicht
// deckungsgleich mit der der Weltkarte.

void TestDungeonSounds::test_the_dungeon_has_its_own_spell_jump_table() {
    // MAG. LICHT klingt im Dungeon und ist auf der Weltkarte stumm.
    assert_eq(SpellCastingService::world_cast_sound_event(1), ""_s);
    assert_true(SpellCastingService::dungeon_cast_sound_events(1).size() > 0);
    // TOTENBANN, FLAMMENSPUR, FURCHTFLUCH und MAG. BOMBE genau umgekehrt --
    // Z. 4041 sperrt sie, bevor die Tabelle ueberhaupt erreicht ist.
    for (Int spell_id : array_of<Int>({8, 12, 13, 16})) {
        assert_true(SpellCastingService::world_cast_sound_event(spell_id) != ""_s, "Zauber %d klingt auf der Weltkarte"_s % spell_id);
        assert_eq(SpellCastingService::dungeon_cast_sound_events(spell_id).size(), 0, "Zauber %d ist im Dungeon gesperrt"_s % spell_id);
    }
}

// Z. 4126: MAG. LICHT ist der einzige Dungeonzauber, dessen Klang eine
// Zaehlschleife ist -- neun Anschlaege.
void TestDungeonSounds::test_mag_licht_sounds_nine_times() {
    TypedArray<String> events = SpellCastingService::dungeon_cast_sound_events(1);
    assert_eq(events.size(), SpellCastingService::DUNGEON_MAG_LICHT_SOUND_REPEATS);
    assert_eq(events.size(), 9, "FORI=1TO9 sind neun Durchlaeufe"_s);
    for (String event_id : events) {
        assert_eq(event_id, "dungeon_spell_mag_licht"_s);
    }
}

// Alle uebrigen zehn stehen als eigene Klangzeile da und klingen genau
// einmal.
void TestDungeonSounds::test_every_other_dungeon_spell_sounds_once() {
    for (Int spell_id : array_of<Int>({2, 3, 4, 6, 7, 9, 10, 11, 14, 15})) {
        TypedArray<String> events = SpellCastingService::dungeon_cast_sound_events(spell_id);
        assert_eq(events.size(), 1, "Zauber %d klingt einmal"_s % spell_id);
    }
}

// Z. 4050/4052 vertauscht SCHUTZSCHILD und WUNDERHEILUNG gegenueber der
// Weltkarte: J=3 springt nach 4250, J=4 nach 4200.
void TestDungeonSounds::test_the_jump_table_order_is_taken_from_the_original() {
    assert_eq(SpellCastingService::dungeon_cast_sound_events(3), array({"dungeon_spell_schutzschild"_s}));
    assert_eq(SpellCastingService::dungeon_cast_sound_events(4), array({"dungeon_spell_wunderheilung"_s}));
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_eq(events->get_source_line("dungeon_spell_schutzschild"_s), "twnm Z. 4254"_s);
    assert_eq(events->get_source_line("dungeon_spell_wunderheilung"_s), "twnm Z. 4214"_s);
}

// Z. 4090/4091: ein eigener Fehlschlagklang, wie auf der Weltkarte -- aber
// eine andere Zeile.
void TestDungeonSounds::test_the_dungeon_has_its_own_failure_sound() {
    assert_true(SpellCastingService::DUNGEON_CAST_FAILED_SOUND_EVENT != SpellCastingService::WORLD_CAST_FAILED_SOUND_EVENT);
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_eq(events->get_source_line(SpellCastingService::DUNGEON_CAST_FAILED_SOUND_EVENT), "twnm Z. 4091"_s);
}

void TestDungeonSounds::test_the_controller_plays_the_spell_sounds() {
    String source = FileAccess::get_file_as_string("res://scripts/dungeon3d/dungeon_3d_controller.gd"_s);
    assert_true(source.contains("_spell_sound_steps()"_s), "die Zauberklaenge werden nicht gespielt"_s);
}

void TestDungeonSounds::test_all_twelve_spell_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    TypedArray<String> event_ids = array_of<String>({SpellCastingService::DUNGEON_CAST_FAILED_SOUND_EVENT});
    for (Int spell_id = 1; spell_id < 17; ++spell_id) {
        for (String event_id : SpellCastingService::dungeon_cast_sound_events(spell_id)) {
            if (!event_ids.has(event_id)) {
                event_ids.append(event_id);
            }
        }
    }
    assert_eq(event_ids.size(), 12, "elf Zauber und der Fehlschlag"_s);
    for (String event_id : event_ids) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
    }
}

const Dictionary& TestDungeonSounds::TREASURE_EVENTS() {
    static const Dictionary value = dict(
        {{"treasure_cave_door_opens_with_dragon_claw"_s, "twnm Z. 5410"_s},
         {"treasure_cave_crystal_shard_tone_played"_s, "twnm Z. 5520"_s},
         {"treasure_cave_crystal_shard_answers"_s, "twnm Z. 5530"_s},
         {"treasure_cave_crystal_shard_taken"_s, "twnm Z. 5552"_s},
         {"treasure_cave_hoard_gold"_s, "twnm Z. 5615"_s}});
    return value;
}

void TestDungeonSounds::test_the_five_treasure_cave_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(TREASURE_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(events->get_source_line(event_id), TREASURE_EVENTS()[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// Z. 5520/5530 sind die einzigen zwei EIGENEN Klangzeilen der Schatzhoehle;
// alle anderen Stellen rufen eine der fuenf gemeinsamen Unterroutinen. Sie
// unterscheiden sich nur im Steuerbyte -- 17 gegen 13, also derselbe Ton mit
// und ohne Ringmodulation.
void TestDungeonSounds::test_the_flute_and_the_answer_are_the_only_own_sound_lines() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String tone = to_string(catalog->get_effect("twnm_l5520"_s).get("raw_line"_s, ""_s));
    String answer = to_string(catalog->get_effect("twnm_l5530"_s).get("raw_line"_s, ""_s));
    assert_true(tone.contains("POKES+4,17"_s), "der angespielte Ton: %s"_s % tone);
    assert_true(answer.contains("POKES+4,13"_s), "die Antwort mit Ringmodulation: %s"_s % answer);
    assert_true(tone.contains("POKES+1,30"_s) && answer.contains("POKES+1,30"_s), "dieselbe Tonhoehe in beiden Zeilen"_s);
}

// Die Glasfloete loest drei Klaenge aus -- aber nicht vier: "ER SCHWEBT
// HERAB!" (Z. 5534) ist stumm, dort laeuft nur die Bildfolge.
void TestDungeonSounds::test_the_glass_flute_sounds_three_times() {
    Ref<DungeonLevelData> level = _level(array({"..."_s, ".X."_s, "..."_s}));
    Ref<DungeonRuntimeState> state = _state(1, 1);
    Ref<QuestItemState> quest_items = make<QuestItemState>();
    quest_items->load_default();
    assert_true(quest_items->grant_quest_item(DungeonItemUseService::GLASS_FLUTE_ITEM));
    TypedArray<String> sounds;
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_items, "FLOE"_s, sounds);
    // Vier Absaetze, aber ACHT Bildschirmzeilen -- jeder von ihnen steht im
    // Original als zwei PRINT-Zeilen (Z. 5510/5524/5534/5550, Abweichung
    // Nr. 118). Der Test prueft beides, sonst faellt ein wieder
    // zusammengezogener Satz nicht auf.
    // Nr. 325: dazu die Leerzeile aus Z. 5550 `SYS5681:SYS5681` vor dem
    // letzten Absatz -- neun Zeilen.
    assert_eq(messages.size(), 9, "acht Bildschirmzeilen und eine Leerzeile"_s);
    assert_eq(messages[messages.size() - 3], ""_s, "Leerzeile vor DU NIMMST DEN"_s);
    assert_eq(messages[0], DungeonItemUseService::MSG_PLAYS_TONE_LINES()[0]);
    assert_eq(messages[messages.size() - 1], DungeonItemUseService::MSG_SHARD_TAKEN_LINES()[1]);
    for (String line : messages) {
        assert_true(line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "\"%s\" ist %d Zeichen breit"_s % array({line, line.length()}));
    }
    assert_eq(
        sounds, array(
                    {DungeonItemUseService::SOUND_TONE_PLAYED, DungeonItemUseService::SOUND_SHARD_ANSWERS,
                     DungeonItemUseService::SOUND_SHARD_TAKEN}));
}

// Z. 5410: die Drachenkralle oeffnet die Tuer mit einem Klang.
void TestDungeonSounds::test_the_dragon_claw_opens_the_door_with_a_sound() {
    Ref<DungeonLevelData> level = _level(array({"X.."_s, "..."_s, "..."_s}));
    Ref<QuestItemState> quest_items = make<QuestItemState>();
    quest_items->load_default();
    assert_true(quest_items->grant_quest_item(DungeonItemUseService::DRAGON_CLAW_ITEM));
    TypedArray<String> sounds;
    DungeonItemUseService::use_word(level, _state(1, 0), quest_items, "DRAC"_s, sounds);
    assert_eq(sounds, array({DungeonItemUseService::SOUND_DOOR_OPENS}));
}

// Ein Wort, das der Ort nicht kennt, klingt nicht.
void TestDungeonSounds::test_an_unknown_use_word_is_silent() {
    TypedArray<String> sounds;
    [&] {
        const Ref<DungeonLevelData> part1 = _level(array({"..."_s}));
        const Ref<DungeonRuntimeState> part2 = _state(0, 0);
        const Ref<QuestItemState> part3 = make<QuestItemState>();
        const TypedArray<String> part5 = sounds;
        return DungeonItemUseService::use_word(part1, part2, part3, "HOLZ"_s, part5);
    }();
    assert_eq(sounds.size(), 0);
}

// Z. 5615: der Goldfund des Schatzlagers rattert fuenfzigmal.
void TestDungeonSounds::test_the_hoard_gold_sounds_fifty_times() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> quest_items = make<QuestItemState>();
    quest_items->load_default();
    processor->_process_treasure_room_entry(character, result, quest_items, flags);
    assert_eq(result->gold_found, DungeonTurnProcessor::TREASURE_ROOM_GOLD_AMOUNT);
    assert_eq(result->sound_event_ids.size(), DungeonTurnProcessor::TREASURE_ROOM_GOLD_SOUND_REPEATS);
    assert_eq(result->sound_event_ids.size(), 50, "FORI=1TO50 sind fuenfzig Durchlaeufe"_s);
    // Beim zweiten Betreten liegt kein Gold mehr da -- und es klingt nichts.
    Ref<DungeonTurnResult> again = make<DungeonTurnResult>();
    processor->_process_treasure_room_entry(character, again, quest_items, flags);
    assert_eq(again->gold_found, 0);
    assert_eq(again->sound_event_ids.size(), 0);
}

// Alle fuenf muessen klingen.
void TestDungeonSounds::test_all_five_treasure_cave_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : each<String>(TREASURE_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

const Dictionary& TestDungeonSounds::KROLOC_EVENTS() {
    static const Dictionary value = dict(
        {{"kroloc_count_destroyed"_s, "twnp Z. 5383"_s},
         {"kroloc_count_attacks_on_entry"_s, "twnp Z. 5617"_s},
         {"kroloc_count_misses"_s, "twnp Z. 5632"_s},
         {"kroloc_player_parries"_s, "twnp Z. 5633"_s},
         {"kroloc_count_hits"_s, "twnp Z. 5634"_s},
         {"kroloc_player_miss"_s, "twnp Z. 5641"_s},
         {"kroloc_count_parries"_s, "twnp Z. 5642"_s},
         {"kroloc_count_absorbs_magic"_s, "twnp Z. 5645"_s}});
    return value;
}

Ref<RandomNumberGenerator> TestDungeonSounds::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

// Beide Zustandsklassen pruefen ihre IDs gegen einen Katalog -- ohne ihn
// bleibt jedes set_flag()/grant_quest_item() wirkungslos.
Ref<GameFlagState> TestDungeonSounds::_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flags = make<GameFlagState>();
    flags->configure(catalog);
    return flags;
}

Ref<QuestItemState> TestDungeonSounds::_quest_items_with_dagger() {
    Ref<QuestItemState> quest_items = make<QuestItemState>();
    quest_items->load_default();
    assert_true(
        quest_items->grant_quest_item(KrolocCryptCombatService::EICHENDOLCH_ITEM), "der Eichendolch muss vergeben werden koennen"_s);
    return quest_items;
}

void TestDungeonSounds::test_the_eight_kroloc_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(KROLOC_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(events->get_source_line(event_id), KROLOC_EVENTS()[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// Z. 5641/5642: der Angriff des Spielers geht NIE durch -- beide Ausgaenge
// klingen, mit verschiedenen Unterroutinen (30050 gegen 30052).
void TestDungeonSounds::test_both_outcomes_of_a_player_attack_sound() {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = 20;
    TypedArray<Dictionary> parried;
    KrolocCryptCombatService::resolve_player_attack(character, _rng(1), parried);
    assert_eq(parried.size(), 1);
    assert_eq(to_string(parried[0].get("sound_event_id"_s, ""_s)), KrolocCryptCombatService::SOUND_COUNT_PARRIES);
    character->attack = 0;
    TypedArray<Dictionary> missed;
    KrolocCryptCombatService::resolve_player_attack(character, _rng(1), missed);
    assert_eq(to_string(missed[0].get("sound_event_id"_s, ""_s)), KrolocCryptCombatService::SOUND_PLAYER_MISS);
}

// Z. 5634 ist der EINZIGE Schritt dieses Kampfes, der faerbt -- und die
// Farbe steht beim Aufrufer (`POKE53281,2:GOSUB30054:POKE53281,0`), nicht im
// Klang.
void TestDungeonSounds::test_only_the_counts_hit_flashes_and_the_flash_belongs_to_the_caller() {
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 500;
    character->defense = 0;
    bool found = false;
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Dictionary outcome = KrolocCryptCombatService::resolve_count_attack(character, _rng(seed_value));
        Array steps = outcome.get("sound_steps"_s, Array()).to<Array>();
        assert_eq(steps.size(), 1, "jeder Ausgang des Grafenangriffs klingt genau einmal"_s);
        Dictionary step = steps[0].to<Dictionary>();
        if (to_string(step.get("sound_event_id"_s, ""_s)) != KrolocCryptCombatService::SOUND_COUNT_HITS) {
            assert_eq(to_int(step.get("flash_color_index"_s, -1)), -1, "nur der Treffer faerbt"_s);
            continue;
        }
        found = true;
        assert_eq(to_int(step.get("flash_color_index"_s, -1)), KrolocCryptCombatService::COUNT_HIT_FLASH_COLOR);
    }
    assert_true(found, "in 60 Wuerfen muss ein Treffer fallen"_s);
}

// Z. 5383: der Zerfall rattert neunundvierzigmal.
void TestDungeonSounds::test_the_count_crumbles_fortynine_times() {
    Dictionary outcome = [&] {
        const Ref<QuestItemState> part2 = _quest_items_with_dagger();
        const Ref<GameFlagState> part3 = _flag_state();
        return KrolocCryptCombatService::resolve_use_word("DOLC"_s, part2, part3);
    }();
    assert_true(truthy(outcome.get("victory"_s, false)));
    Array sounds = outcome.get("sound_event_ids"_s, Array()).to<Array>();
    assert_eq(sounds.size(), KrolocCryptCombatService::DESTRUCTION_SOUND_REPEATS);
    assert_eq(sounds.size(), 49, "FORI=0TO48 sind neunundvierzig Durchlaeufe"_s);
    for (Variant event_id : sounds) {
        assert_eq(to_string(event_id), KrolocCryptCombatService::SOUND_COUNT_DESTROYED);
    }
}

// Ein falsches Wort gewinnt nichts -- und klingt auch nicht.
void TestDungeonSounds::test_a_wrong_use_word_stays_quiet() {
    Dictionary outcome = [&] {
        const Ref<QuestItemState> part2 = make<QuestItemState>();
        const Ref<GameFlagState> part3 = _flag_state();
        return KrolocCryptCombatService::resolve_use_word("HOLZ"_s, part2, part3);
    }();
    assert_false(truthy(outcome.get("victory"_s, false)));
    assert_eq(outcome.get("sound_event_ids"_s, Array()).to<Array>().size(), 0);
}

// Der Grufteintritt klingt (Z. 5617) -- aber nur beim ERSTEN Mal: Z. 5612
// springt bei besiegtem Grafen vor dem ganzen Block zurueck.
void TestDungeonSounds::test_entering_the_crypt_sounds_only_while_the_count_lives() {
    Ref<GameFlagState> flags = _flag_state();
    TypedArray<Dictionary> first;
    KrolocCryptCombatService::enter_messages(flags, first);
    assert_eq(first.size(), 1);
    assert_eq(to_string(first[0].get("sound_event_id"_s, ""_s)), KrolocCryptCombatService::SOUND_ATTACKS_ON_ENTRY);
    assert_true(flags->set_flag(KrolocCryptCombatService::DEFEATED_FLAG, true), "das Besiegt-Flag muss setzbar sein"_s);
    TypedArray<Dictionary> again;
    KrolocCryptCombatService::enter_messages(flags, again);
    assert_eq(again.size(), 0, "ein besiegter Graf greift nicht mehr an"_s);
}

// Alle acht muessen klingen.
void TestDungeonSounds::test_all_eight_kroloc_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : each<String>(KROLOC_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

// Alle sechs muessen klingen.
void TestDungeonSounds::test_all_six_combat_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

// Der Wandstoss ist im Original ZWEI Klangzeilen: Z. 30053 hat kein
// `RETURN` und faellt nach Z. 30054 durch. Vor der Korrektur spielte der
// Port nur die erste Haelfte.
//
//   30053 POKE53281,2:SYS6041:...:J=9^40:POKE53281,.
//   30054 SYS6041:POKES+5,41:POKES+1,20+FNR(20):POKES+4,129:RETURN
void TestDungeonSounds::test_bumping_into_a_wall_plays_both_lines_of_the_subroutine() {
    Ref<OriginalAudioController> audio = _armed_audio();
    String effect_id = audio->event_catalog->get_effect_id("dungeon_bump_into_wall"_s);
    assert_eq(effect_id, "twnm_l30053"_s);
    TypedArray<String> chain = audio->effect_fallthrough_chain(effect_id);
    assert_eq(chain, array_of<String>({"twnm_l30053"_s, "twnm_l30054"_s}));
    assert_true(audio->play_event("dungeon_bump_into_wall"_s), audio->last_warning);
    assert_eq(audio->effect_state->last_audio_id, "twnm_l30053"_s, "zuerst die angesprungene Zeile"_s);
    assert_true(audio->is_chaining(), "die zweite Zeile muss noch ausstehen"_s);
    // Die Restzeit der ersten Zeile abwarten, dann kommt die zweite von
    // selbst -- derselbe Weg wie bei jeder anderen Klangfolge.
    audio->advance_event_chain(9.0);
    assert_eq(audio->effect_state->last_audio_id, "twnm_l30054"_s, "danach die Zeile, in die sie durchfaellt"_s);
    assert_false(audio->is_chaining());
}

// Gegenprobe: `GOSUB30054` allein -- zehn weitere Aufrufer im Treiber --
// spielt NUR die zweite Zeile. Sonst haette der Durchfall der ersten Zeile
// die Eigenstaendigkeit der zweiten kaputtgemacht.
void TestDungeonSounds::test_the_hit_sound_alone_does_not_drag_anything_along() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_eq(audio->effect_fallthrough_chain("twnm_l30054"_s), array_of<String>({"twnm_l30054"_s}));
}

// --- Nr. 400: Klang und Bild zwischen den Saetzen ------------------------------

Ref<DungeonTurnResult> TestDungeonSounds::_search_result(Int armor_id, String dungeon_id) {
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = armor_id;
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = dungeon_id;
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonLevelData> part2 = _level(array({"X.."_s, "..."_s, "..."_s}));
        const Ref<DungeonRuntimeState> part3 = _state(1, 0);
        const Ref<CharacterData> part4 = character;
        const Ref<DungeonTurnResult> part5 = result;
        return make<DungeonTurnProcessor>()->_process_search(part1, part2, part3, part4, part5);
    }();
    return result;
}

// Z. 6200-6206 liegen vor dem ersten Satz der Ruestung und vor der Taste:
// die geschlossene Tuer steht da und es pocht, waehrend der Text noch wartet.
void TestDungeonSounds::test_the_door_knocks_before_the_armour_speaks() {
    for (String dungeon_id : array_of<String>({DungeonDoorService::KROLOC_DUNGEON_ID, "treasure_cave"_s})) {
        Ref<DungeonTurnResult> result = _search_result(DungeonDoorService::MAGIC_ARMOR_ID, dungeon_id);
        assert_eq(result->stages.size(), 2);
        Dictionary knocks = result->stages[0];
        assert_eq(to_int(knocks["before_message"_s]), 3, "hinter SUCHEN und den zwei Fundzeilen"_s);
        assert_eq(to_int(knocks["sound_count"_s]), DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS);
        assert_eq(to_int(knocks["arch_state"_s]), DungeonStampRenderer::ARCH_CLOSED);
        assert_gt(to_int(result->stages[1]["before_message"_s]), result->key_pause_before_message[0]);
        assert_true(result->unstaged_sound_event_ids().is_empty());
    }
}

// Kroloc: Z. 6210 oeffnet VOR "NEIN, EIN DRUCK"; Schatzhoehle: Z. 6220 setzt
// das Schluesselloch HINTER den letzten Satz.
void TestDungeonSounds::test_the_door_opens_at_its_own_line() {
    Ref<DungeonTurnResult> kroloc = _search_result(DungeonDoorService::MAGIC_ARMOR_ID, DungeonDoorService::KROLOC_DUNGEON_ID);
    Dictionary opening = kroloc->stages[1];
    assert_eq(kroloc->messages[to_int(opening["before_message"_s])], "NEIN, EIN DRUCK"_s);
    assert_eq(to_int(opening["arch_state"_s]), DungeonStampRenderer::ARCH_OPENED);
    Ref<DungeonTurnResult> cave = _search_result(DungeonDoorService::MAGIC_ARMOR_ID, "treasure_cave"_s);
    assert_eq(to_int(cave->stages[1]["before_message"_s]), cave->messages.size());
    assert_eq(to_int(cave->stages[1]["arch_state"_s]), DungeonStampRenderer::ARCH_KEYHOLE);
}

// Z. 5615: das Gold rasselt vor "DANN BEMERKST DU", nicht erst nach der Taste.
void TestDungeonSounds::test_the_hoard_gold_rattles_before_the_next_sentence() {
    Ref<QuestItemState> quest_items = make<QuestItemState>();
    quest_items->load_default();
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    [&] {
        const Ref<CharacterData> part1 = make<CharacterData>();
        const Ref<DungeonTurnResult> part2 = result;
        const Ref<QuestItemState> part3 = quest_items;
        const Ref<GameFlagState> part4 = _flag_state();
        return make<DungeonTurnProcessor>()->_process_treasure_room_entry(part1, part2, part3, part4);
    }();
    Dictionary gold = result->stages[1];
    assert_eq(result->messages[to_int(gold["before_message"_s]) - 1], DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD);
    assert_eq(to_int(gold["sound_count"_s]), DungeonTurnProcessor::TREASURE_ROOM_GOLD_SOUND_REPEATS);
}

// Z. 5241 vor Z. 5222: zehn Tropfen, dann die Schadenszeile.
void TestDungeonSounds::test_the_acid_drips_before_the_damage_line() {
    Ref<DungeonTrapResult> trap = make<DungeonTrapResult>();
    trap->trap_type = DungeonTrapResult::Type::ACID;
    trap->damage = 4;
    trap->messages = array_of<String>({"SÄURE TROPFT"_s, "HERAB!"_s, "4 SCHADENSPKT."_s});
    trap->sound_steps = DungeonTrapData::build_sound_steps(trap->trap_type, false);
    assert_eq(trap->sound_steps.size(), DungeonTrapData::ACID_SOUND_REPEATS);
    Ref<DungeonTurnResult> result = make<DungeonTurnResult>();
    result->merge_messages(trap->messages);
    DungeonTurnProcessor::_stage_trap_strikes(trap, result);
    assert_true(result->has_staged_trap());
    assert_eq(to_int(result->stages[0]["before_message"_s]), 2);
}

// Der Takt steht in den Daten: an der Originalstelle ueber die Anschlagzeiten
// gemessen (Nr. 532). Nr. 400 hatte im Direktmodus gemessen, dort ist ein
// `GOSUB` ans Programmende ein Drittel langsamer.
void TestDungeonSounds::test_repeated_strikes_follow_the_measured_loop() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    Dictionary beats = dict(
        {{"dungeon_magic_door_found"_s, 2.86},
         {"treasure_cave_hoard_gold"_s, 2.95},
         {"dungeon_treasure_gold_found"_s, 3.19},
         {"dungeon_trap_acid"_s, 2.26},
         {"dungeon_trap_astral_drain"_s, 3.21},
         {"dungeon_spell_mag_licht"_s, 2.59}});
    for (String event_id : each<String>(beats.keys())) {
        assert_true(
            is_equal_approx(events->get_strike_seconds(event_id), to_float(beats[event_id]) * OriginalTiming::JIFFY_SECONDS), event_id);
    }
    assert_eq(events->get_strike_seconds("treasure_cave_magic_door_opens"_s), 0.0);
}

// Neun Anschlaege brauchen neun Takte und nicht neun Klangdauern.
void TestDungeonSounds::test_nine_knocks_take_nine_beats() {
    Ref<OriginalAudioController> audio = _armed_audio();
    if (!audio->effect_catalog->has_effect("twnm_l30052"_s)) {
        skip("ohne Klangkatalog ist nichts zu messen -- braucht den Editor"_s);
        return;
    }
    TypedArray<String> knocks;
    for (Int _knock = 0; _knock < DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS; ++_knock) {
        knocks.append(DungeonDoorService::SOUND_MAGIC_DOOR_FOUND);
    }
    audio->play_event_chain(knocks);
    double beat = audio->event_catalog->get_strike_seconds(DungeonDoorService::SOUND_MAGIC_DOOR_FOUND);
    audio->advance_event_chain(beat * 0.9);
    assert_true(audio->is_chaining());
    for (Int _beat = 0, beat_end = DungeonDoorService::MAGIC_DOOR_FOUND_REPEATS - 1; _beat < beat_end; ++_beat) {
        audio->advance_event_chain(beat);
    }
    assert_false(audio->is_chaining(), "der neunte ist angeschlagen und klingt aus"_s);
    audio->reset_event_chain();
}

static const ClassBinder<TestDungeonSounds> binder_TestDungeonSounds(
    "TestDungeonSounds", "res://tests/test_dungeon_sounds.gd", [](ClassInfo& c) {
        c.test(
            "test_the_dungeon_events_are_mapped_to_their_original_lines",
            &TestDungeonSounds::test_the_dungeon_events_are_mapped_to_their_original_lines);
        c.test(
            "test_the_shared_events_are_recorded_in_both_drivers", &TestDungeonSounds::test_the_shared_events_are_recorded_in_both_drivers);
        c.test(
            "test_the_two_dungeons_open_their_door_with_different_sounds",
            &TestDungeonSounds::test_the_two_dungeons_open_their_door_with_different_sounds);
        c.test("test_the_wall_bump_carries_its_own_red_flash", &TestDungeonSounds::test_the_wall_bump_carries_its_own_red_flash);
        c.test("test_a_step_forward_sounds", &TestDungeonSounds::test_a_step_forward_sounds);
        c.test("test_bumping_into_a_wall_sounds", &TestDungeonSounds::test_bumping_into_a_wall_sounds);
        c.test("test_a_locked_door_is_silent", &TestDungeonSounds::test_a_locked_door_is_silent);
        c.test("test_finding_a_secret_passage_sounds_once", &TestDungeonSounds::test_finding_a_secret_passage_sounds_once);
        c.test("test_finding_nothing_is_silent", &TestDungeonSounds::test_finding_nothing_is_silent);
        c.test("test_finding_the_magic_door_sounds_nine_times", &TestDungeonSounds::test_finding_the_magic_door_sounds_nine_times);
        c.test(
            "test_without_the_magic_armour_the_door_stays_shut_and_quiet",
            &TestDungeonSounds::test_without_the_magic_armour_the_door_stays_shut_and_quiet);
        c.test("test_the_treasure_cave_door_opens_after_the_nine", &TestDungeonSounds::test_the_treasure_cave_door_opens_after_the_nine);
        c.test("test_the_kroloc_door_opens_with_its_own_sound", &TestDungeonSounds::test_the_kroloc_door_opens_with_its_own_sound);
        c.test(
            "test_searching_in_the_dark_finds_and_sounds_nothing", &TestDungeonSounds::test_searching_in_the_dark_finds_and_sounds_nothing);
        c.test(
            "test_the_controller_plays_the_turn_sounds_and_the_torch",
            &TestDungeonSounds::test_the_controller_plays_the_turn_sounds_and_the_torch);
        c.test("test_all_seven_events_produce_a_sound", &TestDungeonSounds::test_all_seven_events_produce_a_sound);
        c.test(
            "test_poison_and_hunger_sound_differently_than_on_the_world_map",
            &TestDungeonSounds::test_poison_and_hunger_sound_differently_than_on_the_world_map);
        c.test(
            "test_the_turn_processor_translates_the_tick_sounds", &TestDungeonSounds::test_the_turn_processor_translates_the_tick_sounds);
        c.test("test_an_unmapped_world_sound_is_dropped", &TestDungeonSounds::test_an_unmapped_world_sound_is_dropped);
        c.test(
            "test_the_six_combat_events_are_mapped_to_their_original_lines",
            &TestDungeonSounds::test_the_six_combat_events_are_mapped_to_their_original_lines);
        c.test(
            "test_a_missing_monster_makes_a_sound_but_says_nothing",
            &TestDungeonSounds::test_a_missing_monster_makes_a_sound_but_says_nothing);
        c.test(
            "test_the_encounter_sound_travels_with_the_combat_steps",
            &TestDungeonSounds::test_the_encounter_sound_travels_with_the_combat_steps);
        c.test("test_fleeing_sounds", &TestDungeonSounds::test_fleeing_sounds);
        c.test("test_the_dungeon_has_its_own_spell_jump_table", &TestDungeonSounds::test_the_dungeon_has_its_own_spell_jump_table);
        c.test("test_mag_licht_sounds_nine_times", &TestDungeonSounds::test_mag_licht_sounds_nine_times);
        c.test("test_every_other_dungeon_spell_sounds_once", &TestDungeonSounds::test_every_other_dungeon_spell_sounds_once);
        c.test(
            "test_the_jump_table_order_is_taken_from_the_original",
            &TestDungeonSounds::test_the_jump_table_order_is_taken_from_the_original);
        c.test("test_the_dungeon_has_its_own_failure_sound", &TestDungeonSounds::test_the_dungeon_has_its_own_failure_sound);
        c.test("test_the_controller_plays_the_spell_sounds", &TestDungeonSounds::test_the_controller_plays_the_spell_sounds);
        c.test("test_all_twelve_spell_events_produce_a_sound", &TestDungeonSounds::test_all_twelve_spell_events_produce_a_sound);
        c.test(
            "test_the_five_treasure_cave_events_are_mapped_to_their_original_lines",
            &TestDungeonSounds::test_the_five_treasure_cave_events_are_mapped_to_their_original_lines);
        c.test(
            "test_the_flute_and_the_answer_are_the_only_own_sound_lines",
            &TestDungeonSounds::test_the_flute_and_the_answer_are_the_only_own_sound_lines);
        c.test("test_the_glass_flute_sounds_three_times", &TestDungeonSounds::test_the_glass_flute_sounds_three_times);
        c.test("test_the_dragon_claw_opens_the_door_with_a_sound", &TestDungeonSounds::test_the_dragon_claw_opens_the_door_with_a_sound);
        c.test("test_an_unknown_use_word_is_silent", &TestDungeonSounds::test_an_unknown_use_word_is_silent);
        c.test("test_the_hoard_gold_sounds_fifty_times", &TestDungeonSounds::test_the_hoard_gold_sounds_fifty_times);
        c.test(
            "test_all_five_treasure_cave_events_produce_a_sound", &TestDungeonSounds::test_all_five_treasure_cave_events_produce_a_sound);
        c.test(
            "test_the_eight_kroloc_events_are_mapped_to_their_original_lines",
            &TestDungeonSounds::test_the_eight_kroloc_events_are_mapped_to_their_original_lines);
        c.test("test_both_outcomes_of_a_player_attack_sound", &TestDungeonSounds::test_both_outcomes_of_a_player_attack_sound);
        c.test(
            "test_only_the_counts_hit_flashes_and_the_flash_belongs_to_the_caller",
            &TestDungeonSounds::test_only_the_counts_hit_flashes_and_the_flash_belongs_to_the_caller);
        c.test("test_the_count_crumbles_fortynine_times", &TestDungeonSounds::test_the_count_crumbles_fortynine_times);
        c.test("test_a_wrong_use_word_stays_quiet", &TestDungeonSounds::test_a_wrong_use_word_stays_quiet);
        c.test(
            "test_entering_the_crypt_sounds_only_while_the_count_lives",
            &TestDungeonSounds::test_entering_the_crypt_sounds_only_while_the_count_lives);
        c.test("test_all_eight_kroloc_events_produce_a_sound", &TestDungeonSounds::test_all_eight_kroloc_events_produce_a_sound);
        c.test("test_all_six_combat_events_produce_a_sound", &TestDungeonSounds::test_all_six_combat_events_produce_a_sound);
        c.test(
            "test_bumping_into_a_wall_plays_both_lines_of_the_subroutine",
            &TestDungeonSounds::test_bumping_into_a_wall_plays_both_lines_of_the_subroutine);
        c.test(
            "test_the_hit_sound_alone_does_not_drag_anything_along",
            &TestDungeonSounds::test_the_hit_sound_alone_does_not_drag_anything_along);
        c.test("test_the_door_knocks_before_the_armour_speaks", &TestDungeonSounds::test_the_door_knocks_before_the_armour_speaks);
        c.test("test_the_door_opens_at_its_own_line", &TestDungeonSounds::test_the_door_opens_at_its_own_line);
        c.test(
            "test_the_hoard_gold_rattles_before_the_next_sentence",
            &TestDungeonSounds::test_the_hoard_gold_rattles_before_the_next_sentence);
        c.test("test_the_acid_drips_before_the_damage_line", &TestDungeonSounds::test_the_acid_drips_before_the_damage_line);
        c.test("test_repeated_strikes_follow_the_measured_loop", &TestDungeonSounds::test_repeated_strikes_follow_the_measured_loop);
        c.test("test_nine_knocks_take_nine_beats", &TestDungeonSounds::test_nine_knocks_take_nine_beats);
    });

}  // namespace ddd
