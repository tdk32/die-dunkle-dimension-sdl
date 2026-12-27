// Uebersetzt aus tests/test_world_combat_sounds.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/combat/combat_action_result.h"

namespace ddd {

// Prueft die zuletzt verbliebenen Klaenge des Weltkarten-Kampfes
// (`ddd.twna.prg`): die Schritte beider Seiten, die Flucht und die drei
// Ausgaenge der Flaechenzauber.
//
// Die uebrigen Kampfklaenge sind seit Stufe A4 verdrahtet; diese sechs
// waren die Luecken darin.
class TestWorldCombatSounds : public McpTestSuite {
    DDD_CLASS(TestWorldCombatSounds, McpTestSuite)
public:
    static const Dictionary& COMBAT_EVENTS();

    String suite_name() override;
    Ref<OriginalAudioController> _armed_audio();
    void test_the_six_events_are_mapped_to_their_original_lines();
    void test_both_sides_step_with_the_same_sound_line();
    void test_the_bomb_hits_its_caster_with_a_different_sound();
    void test_the_bomb_impact_is_a_single_tone_not_a_loop_body();
    void test_every_bomb_impact_rolls_its_own_pitch();
    void test_the_combat_state_triggers_every_event();
    void test_a_blocked_step_is_silent();
    void test_a_turn_can_carry_more_than_one_sound();
    void test_all_six_events_produce_a_sound();
};

const Dictionary& TestWorldCombatSounds::COMBAT_EVENTS() {
    static const Dictionary value = dict(
        {{"world_combat_player_steps"_s, "twna Z. 90"_s},
         {"world_combat_player_flees"_s, "twna Z. 150"_s},
         {"world_combat_enemy_steps"_s, "twna Z. 215"_s},
         {"world_combat_enemy_destroyed_by_spell"_s, "twna Z. 333"_s},
         {"world_combat_enemy_hit_by_spell"_s, "twna Z. 382"_s},
         {"world_combat_player_hit_by_own_spell"_s, "twna Z. 386"_s}});
    return value;
}

// **Welche Ereignisse dieses Treibers keinen Aufrufer haben, steht zentral**
// in `test_sound_effect_event_mapping.gd::EVENTS_WITHOUT_A_CALLER` -- fuer
// `twna` ist das nur noch `world_takeoff` (der Flug auf der Feuerechse
// fehlt). `world_pause` ist seit dem 2026-08-10 verdrahtet,
// `world_combat_player_poisoned` ebenfalls (Sumpfgas im Kampf, siehe
// docs/combat_swamp_gas_implementation.md). Hier stand die Liste frueher
// ein zweites Mal; zwei Listen derselben Wahrheit driften auseinander.

String TestWorldCombatSounds::suite_name() {
    return "world_combat_sounds"_s;
}

Ref<OriginalAudioController> TestWorldCombatSounds::_armed_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    audio->event_catalog->load_from_file();
    audio->reset_event_chain();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// --- Die Belege ---------------------------------------------------------------

void TestWorldCombatSounds::test_the_six_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(events->get_source_line(event_id), COMBAT_EVENTS()[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// Beide Seiten laufen mit DEMSELBEN Klang (`GOSUB584`), an zwei
// verschiedenen Stellen -- deshalb zwei Ereignisnamen und eine Klangstelle.
void TestWorldCombatSounds::test_both_sides_step_with_the_same_sound_line() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    String player = events->get_effect_id("world_combat_player_steps"_s);
    String enemy = events->get_effect_id("world_combat_enemy_steps"_s);
    assert_eq(player, enemy, "beide rufen GOSUB584"_s);
    assert_eq(player, "twna_l584"_s);
}

// Der Zauber trifft die Gegner mit einer anderen Huellkurve als den
// Zaubernden selbst: Z. 382 setzt `POKES+5,9`, Z. 386 `POKES+5,11`.
void TestWorldCombatSounds::test_the_bomb_hits_its_caster_with_a_different_sound() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    String on_enemy = events->get_effect_id("world_combat_enemy_hit_by_spell"_s);
    String on_self = events->get_effect_id("world_combat_player_hit_by_own_spell"_s);
    assert_true(on_enemy != on_self, "zwei verschiedene Klangstellen"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    assert_true(to_string(catalog->get_effect(on_enemy).get("raw_line"_s, ""_s)).contains("POKES+5,9"_s));
    assert_true(to_string(catalog->get_effect(on_self).get("raw_line"_s, ""_s)).contains("POKES+5,11"_s));
}

// Z. 382 stand als Luecke im Katalog: "die Wiederholungszahl haengt an `MZ`
// und ist damit zur Laufzeit variabel". Sie gehoert dort nicht hin.
//
// Z. 381 oeffnet mit `FORI=0TOMZ` eine Schleife ueber die Gegner der Gruppe;
// Z. 382 beginnt mit einem eigenen `SYS6041` und ist damit ein vollstaendiger
// Einschlag AN EINEM GEGNER, nicht der Rumpf einer Klangschleife. Der
// Extraktor legt beide Zeilen deshalb bewusst nicht zusammen
// (`join_multi_line_loops()` bricht bei `starts_a_new_sound()` ab). Die
// Wiederholung entsteht im Port dort, wo sie im Original entsteht: der Zauber
// loest das Ereignis je getroffenem Gegner aus (siehe
// tests/test_combat_magic.gd::test_mag_bombe_sounds_once_per_hit_enemy).
void TestWorldCombatSounds::test_the_bomb_impact_is_a_single_tone_not_a_loop_body() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    Dictionary effect = catalog->get_effect("twna_l382"_s);
    assert_false(effect.is_empty(), "twna_l382 fehlt im Katalog"_s);
    assert_eq(to_string(effect.get("kind"_s, ""_s)), "single_tone"_s);
    assert_false(truthy(effect.get("multi_line_loop"_s, false)), "Z. 382 ist kein Rumpf einer mehrzeiligen Schleife"_s);
    assert_true(effect.get("sweeps"_s, Array()).to<Array>().is_empty(), "kein Sweep: die Zeile setzt genau EINE Tonhoehe"_s);
    assert_false(
        to_string(effect.get("raw_line"_s, ""_s)).contains("FOR"_s), "die Schleife steht in Z. 381, nicht in der Klangzeile selbst"_s);
}

// Und weil jeder Einschlag seine Tonhoehe neu wuerfelt (`POKES+1,FNR(6)`),
// klingt in einer Gruppe kein Treffer wie der vorige -- der Grund, warum eine
// eingefrorene Wiederholungszahl im Katalog auch klanglich falsch waere.
void TestWorldCombatSounds::test_every_bomb_impact_rolls_its_own_pitch() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    Dictionary effect = catalog->get_effect("twna_l382"_s);
    bool randomized_pitch = false;
    for (Variant entry : each<Variant>(effect.get("static_pokes"_s, Array()))) {
        Dictionary poke = entry.to<Dictionary>();
        if (to_string(poke.get("register"_s, ""_s)) != "freq_hi"_s) {
            continue;
        }
        assert_eq(to_string(poke.get("expression"_s, ""_s)), "FNR(6)"_s);
        randomized_pitch = truthy(poke.get("randomized"_s, false));
    }
    assert_true(randomized_pitch, "die Tonhoehe von Z. 382 muss als gewuerfelt markiert sein"_s);
}

// --- Die Verdrahtung ----------------------------------------------------------

void TestWorldCombatSounds::test_the_combat_state_triggers_every_event() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_state.gd"_s);
    assert_false(source.is_empty(), "Kampfzustand nicht lesbar"_s);
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        assert_true(source.contains("\"%s\""_s % event_id), "%s wird nirgends ausgeloest"_s % event_id);
    }
}

// Ein blockierter Schritt ist stumm: Z. 91 ("BLOCKIERT!") erreicht die
// Klangzeile 90 nie.
void TestWorldCombatSounds::test_a_blocked_step_is_silent() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_state.gd"_s);
    Int blocked_index = source.find("result.messages = [\"BLOCKIERT!\"]"_s);
    Int step_index = source.find("world_combat_player_steps"_s);
    assert_true(blocked_index >= 0 && step_index > blocked_index, "der Schrittklang darf erst hinter dem BLOCKIERT!-Zweig stehen"_s);
}

// Die Kette ersetzt die alte "nur der erste Klang"-Regel: ein Zug kann
// mehrere Klaenge tragen, und sie laufen nacheinander.
void TestWorldCombatSounds::test_a_turn_can_carry_more_than_one_sound() {
    Ref<CombatActionResult> result = make<CombatActionResult>();
    result->sound_event_id = "world_combat_player_steps"_s;
    result->sound_event_ids.append("world_combat_enemy_hit_by_spell"_s);
    assert_eq(result->sound_event_ids.size(), 1);
    assert_false(result->sound_event_id.is_empty());
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_field_controller.gd"_s);
    assert_true(source.contains("play_event_chain(events)"_s), "der Kampfbildschirm muss die Klaenge als Folge spielen"_s);
}

// Alle sechs muessen ueberhaupt klingen.
void TestWorldCombatSounds::test_all_six_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

static const ClassBinder<TestWorldCombatSounds> binder_TestWorldCombatSounds(
    "TestWorldCombatSounds", "res://tests/test_world_combat_sounds.gd", [](ClassInfo& c) {
        c.test(
            "test_the_six_events_are_mapped_to_their_original_lines",
            &TestWorldCombatSounds::test_the_six_events_are_mapped_to_their_original_lines);
        c.test("test_both_sides_step_with_the_same_sound_line", &TestWorldCombatSounds::test_both_sides_step_with_the_same_sound_line);
        c.test(
            "test_the_bomb_hits_its_caster_with_a_different_sound",
            &TestWorldCombatSounds::test_the_bomb_hits_its_caster_with_a_different_sound);
        c.test(
            "test_the_bomb_impact_is_a_single_tone_not_a_loop_body",
            &TestWorldCombatSounds::test_the_bomb_impact_is_a_single_tone_not_a_loop_body);
        c.test("test_every_bomb_impact_rolls_its_own_pitch", &TestWorldCombatSounds::test_every_bomb_impact_rolls_its_own_pitch);
        c.test("test_the_combat_state_triggers_every_event", &TestWorldCombatSounds::test_the_combat_state_triggers_every_event);
        c.test("test_a_blocked_step_is_silent", &TestWorldCombatSounds::test_a_blocked_step_is_silent);
        c.test("test_a_turn_can_carry_more_than_one_sound", &TestWorldCombatSounds::test_a_turn_can_carry_more_than_one_sound);
        c.test("test_all_six_events_produce_a_sound", &TestWorldCombatSounds::test_all_six_events_produce_a_sound);
    });

}  // namespace ddd
