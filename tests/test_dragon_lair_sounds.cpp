// Uebersetzt aus tests/test_dragon_lair_sounds.gd
#include "tests/suite.h"

#include "game/audio/dragon_lair_melody_renderer.h"
#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/dragon_lair/dragon_lair_combat_service.h"
#include "game/dragon_lair/dragon_lair_encounter_state.h"
#include "game/dragon_lair/sheila_rescue_sequence.h"

namespace ddd {

// Prueft die Klaenge des Drachenhorts (`ddd.twnn.prg`) -- Kampf gegen den
// Riesenlindwurm und die Rettungsdemo der Prinzessin.
//
// `twnn` teilt sich mit den Ego-Dungeons vier der fuenf Klangunterroutinen,
// fuehrt den Schrittklang aber unter **30010** statt 30000 (deshalb hat der
// Ortsschritt hier einen eigenen Ereignisnamen, siehe `dragon_lair_step`).
//
// Die Rettungsdemo besteht aus vier Animationsbloecken, die im Original
// nichts anderes sind als Folgen von `GOSUB30010` -- mit zwei brechenden
// Fesseln (`GOSUB30052`) dazwischen.
class TestDragonLairSounds : public McpTestSuite {
    DDD_CLASS(TestDragonLairSounds, McpTestSuite)
public:
    static const Dictionary& COMBAT_EVENTS();
    static const Dictionary& SEQUENCE_EVENTS();

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<OriginalAudioController> _armed_audio();
    Ref<CharacterData> _hero(Int attack = 20);
    Ref<DragonLairEncounterState> _state_on_head(Int index = 0);
    void test_every_event_is_mapped_to_its_original_line();
    void test_the_lair_keeps_its_own_step_line();
    void test_the_sequence_events_reuse_two_subroutines();
    void test_the_wrong_weapon_is_the_only_silent_outcome();
    void test_the_stroke_sounds_even_when_it_misses();
    void test_a_parry_follows_the_stroke();
    void test_a_severed_head_appends_its_own_sound();
    void test_both_dragon_turns_sound_and_differ();
    void test_a_dead_dragon_makes_no_sound();
    Array _animation_sounds();
    void test_every_animation_block_carries_its_sounds();
    void test_the_first_block_breaks_two_shackles_in_between();
    void test_the_claw_block_has_a_way_there_and_back();
    void test_a_text_step_sits_between_the_two_claw_halves();
    void test_departure_and_return_are_two_events();
    void test_the_controller_plays_all_of_them();
    void test_all_fourteen_events_produce_a_sound();
    void test_both_lair_melodies_render_with_their_measured_length();
    void test_the_next_sound_ends_the_melody();
};

const Dictionary& TestDragonLairSounds::COMBAT_EVENTS() {
    static const Dictionary value = dict(
        {{"dragon_lair_player_attacks"_s, "twnn Z. 314"_s},
         {"dragon_lair_dragon_parries"_s, "twnn Z. 326"_s},
         {"dragon_lair_player_hits"_s, "twnn Z. 330"_s},
         {"dragon_lair_dragon_head_severed"_s, "twnn Z. 350"_s},
         {"dragon_lair_player_flees"_s, "twnn Z. 1801"_s},
         {"dragon_lair_dragon_inhales"_s, "twnn Z. 2012"_s},
         {"dragon_lair_dragon_breathes_fire"_s, "twnn Z. 2028"_s}});
    return value;
}

const Dictionary& TestDragonLairSounds::SEQUENCE_EVENTS() {
    static const Dictionary value = dict(
        {{"dragon_lair_leaves_cave"_s, "twnn Z. 5224"_s},
         {"dragon_lair_walk_to_princess"_s, "twnn Z. 6024"_s},
         {"dragon_lair_shackle_breaks"_s, "twnn Z. 6032"_s},
         {"dragon_lair_princess_fetches_claw"_s, "twnn Z. 6100"_s},
         {"dragon_lair_princess_returns_with_claw"_s, "twnn Z. 6107"_s},
         {"dragon_lair_princess_departs"_s, "twnn Z. 6130"_s},
         {"dragon_lair_fire_lizard_returns"_s, "twnn Z. 6140"_s}});
    return value;
}

String TestDragonLairSounds::suite_name() {
    return "dragon_lair_sounds"_s;
}

Ref<RandomNumberGenerator> TestDragonLairSounds::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<OriginalAudioController> TestDragonLairSounds::_armed_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    audio->event_catalog->load_from_file();
    audio->reset_event_chain();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// Ein Held mit der Zauberschwinge -- ohne sie kommt der Kampf nicht in Gang.
Ref<CharacterData> TestDragonLairSounds::_hero(Int attack) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->attack = attack;
    character->equipped_weapon_id = DragonLairCombatService::ZAUBERSCHWINGE_WEAPON_ID;
    return character;
}

// Ein Zustand, der vor einem der drei Koepfe steht (Z. 320: Kampfreihe UND
// eine der Spalten 2/4/6).
Ref<DragonLairEncounterState> TestDragonLairSounds::_state_on_head(Int index) {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = DragonLairEncounterState::HEAD_COLUMNS()[index];
    assert_eq(state->head_index_at_position(), index, "der Held muss vor Kopf %d stehen"_s % index);
    return state;
}

// --- Die Belege ---------------------------------------------------------------

void TestDragonLairSounds::test_every_event_is_mapped_to_its_original_line() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (Dictionary table : array_of<Dictionary>({COMBAT_EVENTS(), SEQUENCE_EVENTS()})) {
        for (String event_id : each<String>(table.keys())) {
            assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
            assert_eq(events->get_source_line(event_id), table[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
        }
    }
}

// Der Drachenhort fuehrt den Schrittklang unter **30010**, die Ego-Dungeons
// unter 30000. Gleiche Register, andere Zeilennummer -- deshalb hat der Ort
// einen eigenen Ereignisnamen und nicht `dungeon_step`.
void TestDragonLairSounds::test_the_lair_keeps_its_own_step_line() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_eq(events->get_effect_id("dragon_lair_step"_s), "twnn_l30010"_s);
    assert_true([&] {
        const String part1 = events->get_effect_id("dragon_lair_step"_s);
        const String part2 = events->get_effect_id("dungeon_step"_s);
        return part1 != part2;
    }());
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String lair = to_string(catalog->get_effect("twnn_l30010"_s).get("raw_line"_s, ""_s));
    for (String register_ : array_of<String>({"POKES+5,16"_s, "POKES+1,12"_s, "POKES+4,129"_s})) {
        assert_true(lair.contains(register_), "%s fehlt: %s"_s % array({register_, lair}));
    }
}

// Alle sieben Sequenzklaenge sind Aufrufe DERSELBEN zwei Unterroutinen --
// sechsmal der Schritt (30010), einmal die brechende Fessel (30052).
void TestDragonLairSounds::test_the_sequence_events_reuse_two_subroutines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : array_of<String>(
             {"dragon_lair_leaves_cave"_s, "dragon_lair_walk_to_princess"_s, "dragon_lair_princess_fetches_claw"_s,
              "dragon_lair_princess_returns_with_claw"_s, "dragon_lair_princess_departs"_s, "dragon_lair_fire_lizard_returns"_s})) {
        assert_eq(events->get_effect_id(event_id), "twnn_l30010"_s, "%s ist ein Schrittklang"_s % event_id);
    }
    assert_eq(events->get_effect_id("dragon_lair_shackle_breaks"_s), "twnn_l30052"_s);
}

// --- Kampf (Z. 300-350 / 1801 / 2000-2028) ------------------------------------

// Z. 300-302: die falsche Waffe ist der EINZIGE stumme Ausgang -- sie
// springt zurueck, bevor Z. 314 den Hieb anschlaegt.
void TestDragonLairSounds::test_the_wrong_weapon_is_the_only_silent_outcome() {
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_weapon_id = 5;
    TypedArray<Int> heads = DragonLairCombatService::create_heads();
    Dictionary result = [&] {
        const Ref<CharacterData> part1 = character;
        const TypedArray<Int> part2 = heads;
        const Ref<DragonLairEncounterState> part3 = _state_on_head();
        const Ref<RandomNumberGenerator> part4 = _rng(1);
        return DragonLairCombatService::attack_head(part1, part2, part3, part4);
    }();
    assert_false(truthy(result["consumes_turn"_s]));
    assert_eq(result["sound_event_ids"_s].to<Array>().size(), 0);
}

// Z. 314: der Hieb steht VOR dem Trefferwurf und klingt deshalb auch bei
// "VERFEHLT!" und "DANEBEN!".
void TestDragonLairSounds::test_the_stroke_sounds_even_when_it_misses() {
    TypedArray<Int> heads = DragonLairCombatService::create_heads();
    Dictionary result = [&] {
        const Ref<CharacterData> part1 = _hero(1);
        const TypedArray<Int> part2 = heads;
        const Ref<DragonLairEncounterState> part3 = _state_on_head();
        const Ref<RandomNumberGenerator> part4 = _rng(3);
        return DragonLairCombatService::attack_head(part1, part2, part3, part4);
    }();
    assert_eq(to_string(result["messages"_s][0]), DragonLairCombatService::MSG_MISS);
    assert_eq(result["sound_event_ids"_s], array({DragonLairCombatService::SOUND_PLAYER_ATTACKS}));
}

// Z. 326: die Parade haengt HINTER dem Hieb.
void TestDragonLairSounds::test_a_parry_follows_the_stroke() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        TypedArray<Int> heads = DragonLairCombatService::create_heads();
        Dictionary result = [&] {
            const Ref<CharacterData> part1 = _hero();
            const TypedArray<Int> part2 = heads;
            const Ref<DragonLairEncounterState> part3 = _state_on_head();
            const Ref<RandomNumberGenerator> part4 = _rng(seed_value);
            return DragonLairCombatService::attack_head(part1, part2, part3, part4);
        }();
        if (to_string(result["messages"_s][0]) != DragonLairCombatService::MSG_PARRIED) {
            continue;
        }
        found = true;
        assert_eq(
            result["sound_event_ids"_s],
            array({DragonLairCombatService::SOUND_PLAYER_ATTACKS, DragonLairCombatService::SOUND_DRAGON_PARRIES}));
        break;
    }
    assert_true(found, "in 80 Wuerfen muss eine Parade fallen"_s);
}

// Z. 330: jeder Treffer klingt -- und ein abgeschlagener Kopf haengt seinen
// eigenen Klang (Z. 350) HINTER den Treffer.
void TestDragonLairSounds::test_a_severed_head_appends_its_own_sound() {
    TypedArray<Int> heads = DragonLairCombatService::create_heads();
    heads.set(0, 1);
    Ref<DragonLairEncounterState> state = _state_on_head();
    Dictionary result;
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        result = [&] {
            const Ref<CharacterData> part1 = _hero();
            const TypedArray<Int> part2 = heads;
            const Ref<DragonLairEncounterState> part3 = state;
            const Ref<RandomNumberGenerator> part4 = _rng(seed_value);
            return DragonLairCombatService::attack_head(part1, part2, part3, part4);
        }();
        if (heads[0] <= 0) {
            break;
        }
    }
    assert_true(heads[0] <= 0, "der Kopf muss fallen"_s);
    assert_eq(
        result["sound_event_ids"_s], array(
                                         {DragonLairCombatService::SOUND_PLAYER_ATTACKS, DragonLairCombatService::SOUND_PLAYER_HITS,
                                          DragonLairCombatService::SOUND_HEAD_SEVERED}));
}

// Z. 2005: der Drache holt entweder Luft oder speit Feuer -- beides klingt,
// und zwar verschieden.
void TestDragonLairSounds::test_both_dragon_turns_sound_and_differ() {
    Dictionary seen;
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        TypedArray<Int> heads = DragonLairCombatService::create_heads();
        Dictionary breath = DragonLairCombatService::dragon_breath(heads, _rng(seed_value));
        Array sounds = breath["sound_event_ids"_s].to<Array>();
        assert_eq(sounds.size(), 1, "je Zug genau ein Klang"_s);
        seen.set(to_string(sounds[0]), true);
    }
    assert_true(seen.has(DragonLairCombatService::SOUND_DRAGON_INHALES), "Luftholen muss vorkommen"_s);
    assert_true(seen.has(DragonLairCombatService::SOUND_DRAGON_BREATHES_FIRE), "Feueratem muss vorkommen"_s);
}

// Sind alle Koepfe ab, zieht der Drache nicht mehr -- und klingt nicht.
void TestDragonLairSounds::test_a_dead_dragon_makes_no_sound() {
    TypedArray<Int> heads = array_of<Int>({0, 0, 0});
    Dictionary breath = DragonLairCombatService::dragon_breath(heads, _rng(1));
    assert_eq(breath["sound_event_ids"_s].to<Array>().size(), 0);
}

// --- Rettungsdemo (Z. 5224 / 6024-6144) ---------------------------------------

Array TestDragonLairSounds::_animation_sounds() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    Array blocks;
    while (!sequence->is_finished()) {
        if (sequence->current_step_kind() == SheilaRescueSequence::StepKind::ANIMATION) {
            blocks.append(sequence->current_sound_event_ids().duplicate());
        }
        sequence->advance();
    }
    return blocks;
}

// FÜNF Animationsblöcke, jeder mit seiner eigenen Klangfolge.
//
// Bis zum 2026-08-21 waren es vier: Block H stand als sechs Ticks am Stück
// da. Im Original liegt der Text der Z. 6103-6106 aber ZWISCHEN seinen
// beiden Hälften, also ist er zwei Blöcke (Abweichung Nr. 118).
void TestDragonLairSounds::test_every_animation_block_carries_its_sounds() {
    Array blocks = _animation_sounds();
    assert_eq(blocks.size(), 5, "E, H-hin, H-zurueck, K, M"_s);
    for (Variant block : blocks) {
        assert_true(block.to<Array>().size() > 0, "kein Block darf stumm sein"_s);
    }
}

// Block E: sechzehn Schritte, und dazwischen brechen ZWEI Fesseln
// (Z. 6032 und Z. 6040) -- nicht eine und nicht am Ende.
void TestDragonLairSounds::test_the_first_block_breaks_two_shackles_in_between() {
    Array block = _animation_sounds()[0].to<Array>();
    Int walks = 0;
    TypedArray<Int> shackles;
    for (Int index = 0, index_end = block.size(); index < index_end; ++index) {
        if (to_string(block[index]) == SheilaRescueSequence::SOUND_SHACKLE_BREAKS) {
            shackles.append(index);
        } else {
            assert_eq(to_string(block[index]), SheilaRescueSequence::SOUND_WALK_TO_PRINCESS);
            walks += 1;
        }
    }
    assert_eq(walks, 16, "sechzehn Schritte"_s);
    assert_eq(shackles.size(), 2, "zwei Fesseln"_s);
    assert_true(shackles[0] > 0 && shackles[1] < block.size() - 1, "beide Fesseln liegen ZWISCHEN Schritten: %s"_s % array({shackles}));
}

// Block H sind ZWEI Blöcke mit je eigenem Ereignisnamen: Hinweg zur Pranke
// (Z. 6100-6102) und Rückweg mit der Kralle (Z. 6107-6109), je drei
// Schritte -- und dazwischen der Text der Z. 6103-6106.
void TestDragonLairSounds::test_the_claw_block_has_a_way_there_and_back() {
    Array blocks = _animation_sounds();
    Array there = blocks[1].to<Array>();
    Array back = blocks[2].to<Array>();
    assert_eq(there.size(), 3, "Hinweg"_s);
    assert_eq(back.size(), 3, "Rueckweg"_s);
    for (Variant event_id : there) {
        assert_eq(to_string(event_id), SheilaRescueSequence::SOUND_FETCHES_CLAW);
    }
    for (Variant event_id : back) {
        assert_eq(to_string(event_id), SheilaRescueSequence::SOUND_RETURNS_WITH_CLAW);
    }
    assert_eq(there.size() + back.size(), 6, "zusammen die sechs Ticks aus dem Quelltext"_s);
}

// Bewegliches Pruefmass zum Test darueber: zwischen den beiden Haelften
// MUSS ein Textschritt liegen. Ohne ihn waeren es zwei Bloecke ohne Grund,
// und die alte Fassung (sechs am Stueck) waere genauso richtig gewesen.
void TestDragonLairSounds::test_a_text_step_sits_between_the_two_claw_halves() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    TypedArray<Int> kinds;
    bool seen_fetch = false;
    while (!sequence->is_finished()) {
        TypedArray<String> ids = sequence->current_sound_event_ids();
        if (ids.has(SheilaRescueSequence::SOUND_FETCHES_CLAW)) {
            seen_fetch = true;
        } else if (seen_fetch) {
            kinds.append(sequence->current_step_kind());
            if (ids.has(SheilaRescueSequence::SOUND_RETURNS_WITH_CLAW)) {
                break;
            }
        }
        sequence->advance();
    }
    assert_gt(kinds.size(), 1, "zwischen den Haelften steht nichts"_s);
    assert_eq(kinds[0], SheilaRescueSequence::StepKind::TEXT, "Z. 6103-6106 gehoert zwischen Hin- und Rueckweg"_s);
}

// Abflug und Rückkehr sind zwei verschiedene Ereignisse.
void TestDragonLairSounds::test_departure_and_return_are_two_events() {
    Array blocks = _animation_sounds();
    for (Variant event_id : each<Variant>(blocks[3])) {
        assert_eq(to_string(event_id), SheilaRescueSequence::SOUND_PRINCESS_DEPARTS);
    }
    for (Variant event_id : each<Variant>(blocks[4])) {
        assert_eq(to_string(event_id), SheilaRescueSequence::SOUND_FIRE_LIZARD_RETURNS);
    }
}

// --- Die Verdrahtung ----------------------------------------------------------

void TestDragonLairSounds::test_the_controller_plays_all_of_them() {
    String source = FileAccess::get_file_as_string("res://scripts/dragon_lair/dragon_lair_controller.gd"_s);
    assert_false(source.is_empty(), "Steuerung nicht lesbar"_s);
    assert_true(source.contains("var sounds: Array = result.get(\"sound_event_ids\""_s), "die Kampfklaenge werden nicht gespielt"_s);
    assert_true(source.contains("sounds_before + (breath.get(\"sound_event_ids\""_s), "der Drachenzug klingt nicht"_s);
    assert_true(source.contains("current_sound_event_ids()"_s), "die Rettungsdemo klingt nicht"_s);
    assert_true(source.contains("\"dragon_lair_leaves_cave\""_s), "das Verlassen der Hoehle klingt nicht"_s);
    assert_true(source.contains("SOUND_PLAYER_FLEES"_s), "die Flucht klingt nicht"_s);
}

// Alle vierzehn muessen ueberhaupt klingen.
void TestDragonLairSounds::test_all_fourteen_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (Dictionary table : array_of<Dictionary>({COMBAT_EVENTS(), SEQUENCE_EVENTS()})) {
        for (String event_id : each<String>(table.keys())) {
            audio->effect_state->last_audio_id = ""_s;
            assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
            assert_false(audio->effect_state->last_audio_id.is_empty());
        }
    }
}

// Abweichung Nr. 402: die beiden Melodien des Horts fehlten ganz.
void TestDragonLairSounds::test_both_lair_melodies_render_with_their_measured_length() {
    Ref<DragonLairMelodyRenderer> renderer = make<DragonLairMelodyRenderer>();
    assert_true(renderer->load_melodies(), renderer->last_error);
    assert_eq(renderer->get_notes(DragonLairMelodyRenderer::ARRIVAL).size(), 10);
    assert_eq(renderer->get_notes(DragonLairMelodyRenderer::VICTORY).size(), 17);
    assert_true(absf(renderer->melody_seconds(DragonLairMelodyRenderer::VICTORY) - 471.0 / 60.0) < 0.01);
    Ref<AudioStreamWAV> stream = renderer->render_melody(DragonLairMelodyRenderer::ARRIVAL);
    assert_true(stream != nullptr && stream->get_length() > renderer->melody_seconds(DragonLairMelodyRenderer::ARRIVAL));
}

// Der Nachklang endet mit dem ersten Klang danach (`SYS6041`).
void TestDragonLairSounds::test_the_next_sound_ends_the_melody() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_true(audio->play_lair_melody(DragonLairMelodyRenderer::ARRIVAL), audio->last_warning);
    assert_true(audio->is_music_playing());
    audio->play_event("dragon_lair_step"_s);
    assert_false(audio->is_music_playing(), "SYS6041 loescht die Register"_s);
}

static const ClassBinder<TestDragonLairSounds> binder_TestDragonLairSounds(
    "TestDragonLairSounds", "res://tests/test_dragon_lair_sounds.gd", [](ClassInfo& c) {
        c.test("test_every_event_is_mapped_to_its_original_line", &TestDragonLairSounds::test_every_event_is_mapped_to_its_original_line);
        c.test("test_the_lair_keeps_its_own_step_line", &TestDragonLairSounds::test_the_lair_keeps_its_own_step_line);
        c.test("test_the_sequence_events_reuse_two_subroutines", &TestDragonLairSounds::test_the_sequence_events_reuse_two_subroutines);
        c.test("test_the_wrong_weapon_is_the_only_silent_outcome", &TestDragonLairSounds::test_the_wrong_weapon_is_the_only_silent_outcome);
        c.test("test_the_stroke_sounds_even_when_it_misses", &TestDragonLairSounds::test_the_stroke_sounds_even_when_it_misses);
        c.test("test_a_parry_follows_the_stroke", &TestDragonLairSounds::test_a_parry_follows_the_stroke);
        c.test("test_a_severed_head_appends_its_own_sound", &TestDragonLairSounds::test_a_severed_head_appends_its_own_sound);
        c.test("test_both_dragon_turns_sound_and_differ", &TestDragonLairSounds::test_both_dragon_turns_sound_and_differ);
        c.test("test_a_dead_dragon_makes_no_sound", &TestDragonLairSounds::test_a_dead_dragon_makes_no_sound);
        c.test("test_every_animation_block_carries_its_sounds", &TestDragonLairSounds::test_every_animation_block_carries_its_sounds);
        c.test(
            "test_the_first_block_breaks_two_shackles_in_between",
            &TestDragonLairSounds::test_the_first_block_breaks_two_shackles_in_between);
        c.test("test_the_claw_block_has_a_way_there_and_back", &TestDragonLairSounds::test_the_claw_block_has_a_way_there_and_back);
        c.test(
            "test_a_text_step_sits_between_the_two_claw_halves", &TestDragonLairSounds::test_a_text_step_sits_between_the_two_claw_halves);
        c.test("test_departure_and_return_are_two_events", &TestDragonLairSounds::test_departure_and_return_are_two_events);
        c.test("test_the_controller_plays_all_of_them", &TestDragonLairSounds::test_the_controller_plays_all_of_them);
        c.test("test_all_fourteen_events_produce_a_sound", &TestDragonLairSounds::test_all_fourteen_events_produce_a_sound);
        c.test(
            "test_both_lair_melodies_render_with_their_measured_length",
            &TestDragonLairSounds::test_both_lair_melodies_render_with_their_measured_length);
        c.test("test_the_next_sound_ends_the_melody", &TestDragonLairSounds::test_the_next_sound_ends_the_melody);
    });

}  // namespace ddd
