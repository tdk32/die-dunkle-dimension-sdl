// Uebersetzt aus tests/test_skull_keep_sounds.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/locations/skull_keep_archdemon_service.h"
#include "game/locations/skull_keep_combat_service.h"
#include "game/locations/skull_keep_controller.h"
#include "game/locations/skull_keep_credits.h"
#include "game/locations/skull_keep_crystal_conversation.h"
#include "game/locations/skull_keep_guardian.h"

namespace ddd {

// Prueft die Klaenge des Waechterkampfs der Schaedelfeste (ddd.twnq.prg
// Z. 400-664) und die Klangfolge, die sie moeglich macht.
//
// Der Waechterkampf ist die erste Stelle im Port, an der ZWEI Klaenge zu
// einer Aktion gehoeren: der Hieb (Z. 580/582) und sein Ergebnis (Parade
// Z. 626, Treffer Z. 630, Golemzerfall Z. 662). Zwischen dem Ende der
// Hiebrampe und dem `SYS6041` des naechsten Klangs steht im Original keine
// Warteschleife -- der zweite beginnt, sobald der erste ausgelaufen ist.
//
// Wer beide im selben Bild anschlaegt, hoert nur den zweiten: `play_event()`
// ersetzt den Stream des Effektspielers. Deshalb
// `OriginalAudioController.play_event_chain()`, deren Wartezeit die GEMESSENE
// Dauer des laufenden Gliedes ist und kein gewaehlter Abstand.
class TestSkullKeepSounds : public McpTestSuite {
    DDD_CLASS(TestSkullKeepSounds, McpTestSuite)
public:
    // Die sechs Ereignisse dieses Kampfes samt ihrer Originalzeile.
    //
    // `skull_keep_player_attacks` steht auf Z. 610 und nicht auf Z. 580: der
    // Katalog fuehrt ein Ereignis an seiner AUSLOESERSTELLE, und der Hieb wird
    // von den vier Richtungszeilen 610/614/616/618 gerufen (`also_at`). Die
    // Klangstelle dahinter ist die gemeinsame Unterroutine `twnq_l580`.
    static const Dictionary& COMBAT_EVENTS();
    // Die Klangstellen, an denen der Hieb und sein Ergebnis haengen.
    inline static const String HIT_STROKE_EFFECT = "twnq_l580"_s;
    inline static const String PLAYER_HIT_EFFECT = "twnq_l632"_s;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<CharacterData> _character(Int attack = 20, Int weapon = 18);
    Ref<OriginalAudioController> _armed_audio();
    void test_the_six_combat_events_are_mapped_to_their_original_lines();
    void test_the_combat_step_is_a_different_line_than_the_location_step();
    void test_only_the_golem_crumbles_audibly();
    void test_a_parry_reports_the_parry_sound();
    void test_a_miss_adds_no_sound_of_its_own();
    void test_every_hit_reports_the_hit_sound();
    void test_a_killed_golem_appends_the_crumble_after_the_hit();
    void test_a_killed_phantom_stays_silent();
    void test_the_controller_triggers_every_combat_event();
    void test_a_blocked_combat_step_never_reaches_the_step_line();
    void test_a_chain_starts_the_first_link_and_holds_the_second();
    void test_the_chain_waits_the_measured_duration_of_the_running_link();
    void test_an_unknown_link_does_not_stall_the_chain();
    void test_an_empty_chain_is_silent();
    void test_all_six_events_produce_a_sound();
    void test_the_archdemon_event_has_two_sounds_in_order();
    void test_the_archdemon_impact_rolls_its_pitch();
    void test_the_spark_sounds_between_the_second_and_third_line();
    void test_the_curse_sounds_before_its_first_word();
    void test_the_winning_word_has_no_sound_of_its_own();
    void test_the_credits_carry_their_four_sounds();
    void test_the_credit_sounds_sit_at_their_place_in_the_text();
    void test_enqueue_appends_instead_of_cutting_the_running_sound();
    void test_enqueue_plays_at_once_when_nothing_is_running();
    void test_every_skull_keep_event_has_a_caller();
    void test_the_shockwave_is_a_measured_sweep();
    void test_the_shockwave_sweeps_its_pitch_upward();
    void test_the_shockwave_now_has_an_audible_pitch();
};

const Dictionary& TestSkullKeepSounds::COMBAT_EVENTS() {
    static const Dictionary value = dict(
        {{"skull_keep_encounter_starts"_s, "twnq Z. 401"_s},
         {"skull_keep_step"_s, "twnq Z. 535"_s},
         {"skull_keep_player_attacks"_s, "twnq Z. 610"_s},
         {"skull_keep_monster_parries"_s, "twnq Z. 627"_s},
         {"skull_keep_player_hits"_s, "twnq Z. 632"_s},
         {"skull_keep_golem_crumbles"_s, "twnq Z. 662"_s}});
    return value;
}

String TestSkullKeepSounds::suite_name() {
    return "skull_keep_sounds"_s;
}

Ref<RandomNumberGenerator> TestSkullKeepSounds::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<CharacterData> TestSkullKeepSounds::_character(Int attack, Int weapon) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->attack = attack;
    character->equipped_weapon_id = weapon;
    return character;
}

// Das Autoload liest seine Kataloge in `_ready()` -- im Editor also beim
// Editorstart. Eine lange offene Sitzung haelt sonst einen alten Stand.
Ref<OriginalAudioController> TestSkullKeepSounds::_armed_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    audio->event_catalog->load_from_file();
    // Eine Kette aus einem frueheren Test laeuft sonst weiter -- enqueue_event()
    // haengte dann an, statt anzuschlagen.
    audio->reset_event_chain();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// --- Die Belege ---------------------------------------------------------------

// Jedes der sechs Ereignisse steht mit seiner Originalzeile im Katalog.
void TestSkullKeepSounds::test_the_six_combat_events_are_mapped_to_their_original_lines() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        assert_true(events->has_event(event_id), "%s fehlt im Katalog"_s % event_id);
        assert_eq(events->get_source_line(event_id), COMBAT_EVENTS()[event_id].to<String>(), "falsche Quellzeile fuer %s"_s % event_id);
    }
}

// `skull_keep_step` ist NICHT der Ortsschritt, obwohl beide Zeilen dieselben
// Register tragen. Die Feste hat zwei Bewegungsschleifen: die aeussere
// (Z. 210-236 -> 6100) traegt `location_step`, die innere im Kampf
// (Z. 530-564 -> 535) diesen hier. Ein Ereignisname folgt der ZEILE, nicht
// dem Klangbild -- sonst haengt spaeter der falsche Pfad daran.
void TestSkullKeepSounds::test_the_combat_step_is_a_different_line_than_the_location_step() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    String combat_effect = events->get_effect_id("skull_keep_step"_s);
    String location_effect = events->get_effect_id("location_step"_s);
    assert_eq(combat_effect, "twnq_l535"_s);
    assert_true(combat_effect != location_effect, "beide Schritte duerfen nicht auf derselben Klangstelle liegen"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String line = to_string(catalog->get_effect(combat_effect).get("raw_line"_s, ""_s));
    // Dieselben drei Register wie Z. 6100 -- aber mit `SYS6041` davor und
    // `GOTO1000` dahinter, also im Kampfzweig.
    for (String register_ : array_of<String>({"POKES+5,16"_s, "POKES+1,12"_s, "POKES+4,129"_s})) {
        assert_true(line.contains(register_), "%s fehlt: %s"_s % array({register_, line}));
    }
    assert_true(line.contains("GOTO1000"_s), "Z. 535 kehrt in die Zugverarbeitung zurueck: %s"_s % line);
}

// Z. 662 gehoert nur dem Golem: Z. 660 `IFMA=.GOTO664` schickt das Phantom
// stumm weiter. Ein "hilfsbereit" ergaenzter Zerfallsklang fuer Phantome
// waere erfunden.
void TestSkullKeepSounds::test_only_the_golem_crumbles_audibly() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String line = to_string(catalog->get_effect("twnq_l662"_s).get("raw_line"_s, ""_s));
    assert_true(line.contains("POKEH,98"_s), "die Truemmerkachel gehoert dazu: %s"_s % line);
}

// --- Die Zuordnung im Kampfdienst ---------------------------------------------

// Eine Parade klingt, und zwar mit ihrem eigenen Ereignis.
void TestSkullKeepSounds::test_a_parry_reports_the_parry_sound() {
    bool found = false;
    Ref<RandomNumberGenerator> rng = _rng(2024);
    for (Int i = 0; i < 400; ++i) {
        Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
        guardian->hit_points = 999;
        Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
        if (to_string(result["outcome"_s]) != "parried"_s) {
            continue;
        }
        found = true;
        assert_eq(result["sound_event_ids"_s], array({SkullKeepCombatService::SOUND_MONSTER_PARRIES}));
    }
    assert_true(found, "in 400 Angriffen muss eine Parade vorkommen"_s);
}

// "VERFEHLT!" (Z. 623) hat KEINEN eigenen Klang -- dort bleibt es beim Hieb
// aus Z. 580. Die Zeile setzt kein einziges SID-Register.
void TestSkullKeepSounds::test_a_miss_adds_no_sound_of_its_own() {
    bool found = false;
    Ref<RandomNumberGenerator> rng = _rng(7);
    for (Int i = 0; i < 400; ++i) {
        Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
        guardian->hit_points = 999;
        Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _character(2), rng);
        if (to_string(result["outcome"_s]) != "missed"_s) {
            continue;
        }
        found = true;
        assert_eq(result["sound_event_ids"_s].to<Array>().size(), 0);
    }
    assert_true(found, "mit Attacke 2 muss ein Fehlschlag vorkommen"_s);
}

// Ein Treffer klingt bei JEDEM Treffer, nicht nur bei "GLÜCKSTREFFER!" oder
// "GUTER TREFFER!": Z. 630 liegt vor der Verzweigung in Z. 632/633.
void TestSkullKeepSounds::test_every_hit_reports_the_hit_sound() {
    Int hits = 0;
    Ref<RandomNumberGenerator> rng = _rng(31);
    for (Int i = 0; i < 400; ++i) {
        Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
        guardian->hit_points = 999;
        Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
        if (to_string(result["outcome"_s]) != "hit"_s) {
            continue;
        }
        hits += 1;
        assert_contains(result["sound_event_ids"_s], SkullKeepCombatService::SOUND_PLAYER_HITS);
    }
    assert_true(hits > 100, "mit Attacke 20 muessen viele Treffer fallen, gezaehlt %d"_s % hits);
}

// Der toedliche Hieb gegen einen Golem haengt den Zerfall HINTER den Treffer
// -- Z. 630 (Treffer), Z. 646 "GETOETET!", dann Z. 662.
void TestSkullKeepSounds::test_a_killed_golem_appends_the_crumble_after_the_hit() {
    Ref<RandomNumberGenerator> rng = _rng(11);
    Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::ZERO);
    guardian->hit_points = 1;
    Dictionary result;
    for (Int i = 0; i < 50; ++i) {
        result = SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
        if (!guardian->is_alive()) {
            break;
        }
    }
    assert_false(guardian->is_alive(), "der Golem muss in 50 Hieben fallen"_s);
    assert_eq(
        result["sound_event_ids"_s], array({SkullKeepCombatService::SOUND_PLAYER_HITS, SkullKeepCombatService::SOUND_GOLEM_CRUMBLES}));
}

// Ein gefallenes Phantom bleibt stumm (Z. 660 `IFMA=.GOTO664`).
void TestSkullKeepSounds::test_a_killed_phantom_stays_silent() {
    Ref<RandomNumberGenerator> rng = _rng(13);
    Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
    guardian->hit_points = 1;
    Dictionary result;
    for (Int i = 0; i < 50; ++i) {
        result = SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
        if (!guardian->is_alive()) {
            break;
        }
    }
    assert_false(guardian->is_alive());
    assert_eq(result["sound_event_ids"_s], array({SkullKeepCombatService::SOUND_PLAYER_HITS}));
}

// --- Die Verdrahtung ----------------------------------------------------------

// Die Steuerung setzt alle sechs Kennungen in Klangereignisse um. Faellt eine
// beim naechsten Umbau heraus, verschwindet der Klang, ohne dass ein anderer
// Test etwas merkt -- ein stummer Pfad meldet sich nicht selbst.
void TestSkullKeepSounds::test_the_controller_triggers_every_combat_event() {
    String source = FileAccess::get_file_as_string("res://scripts/locations/skull_keep_controller.gd"_s);
    assert_false(source.is_empty(), "Steuerung nicht lesbar"_s);
    String service = FileAccess::get_file_as_string("res://scripts/locations/skull_keep_combat_service.gd"_s);
    assert_false(service.is_empty(), "Kampfdienst nicht lesbar"_s);
    String both = source + service;
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        assert_true(both.contains("\"%s\""_s % event_id), "weder Steuerung noch Kampfdienst nennen %s"_s % event_id);
    }
}

// Ein blockierter Schritt im Kampf ist stumm: Z. 530 springt bei Kachel > 11
// nach Z. 536 und erreicht Z. 535 nie.
void TestSkullKeepSounds::test_a_blocked_combat_step_never_reaches_the_step_line() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    assert_false(catalog->has_effect("twnq_l536"_s), "die BLOCKIERT!-Zeile darf keine Klangstelle sein"_s);
}

// --- Die Klangfolge -----------------------------------------------------------

// Die Kette schlaegt das erste Glied sofort an und wartet mit dem zweiten,
// bis das erste ausgelaufen ist.
void TestSkullKeepSounds::test_a_chain_starts_the_first_link_and_holds_the_second() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_true(
        audio->play_event_chain(array({SkullKeepCombatService::SOUND_PLAYER_ATTACKS, SkullKeepCombatService::SOUND_PLAYER_HITS})),
        "die Kette bleibt stumm: %s"_s % audio->last_warning);
    String first = audio->effect_state->last_audio_id;
    assert_eq(first, HIT_STROKE_EFFECT, "zuerst der Hieb"_s);
    assert_true(audio->is_chaining(), "das zweite Glied muss noch ausstehen"_s);
    // Ein Bruchteil der Dauer aendert nichts.
    audio->advance_event_chain(0.001);
    assert_eq(audio->effect_state->last_audio_id, first, "zu frueh gewechselt"_s);
    // Nach der vollen Dauer des ersten Gliedes folgt das zweite.
    audio->advance_event_chain(10.0);
    assert_eq(audio->effect_state->last_audio_id, PLAYER_HIT_EFFECT, "danach der Treffer"_s);
    assert_false(audio->is_chaining(), "nach dem letzten Glied wartet nichts mehr"_s);
}

// Die Wartezeit ist die gemessene Dauer des Gliedes, kein gewaehlter Abstand.
void TestSkullKeepSounds::test_the_chain_waits_the_measured_duration_of_the_running_link() {
    Ref<OriginalAudioController> audio = _armed_audio();
    Ref<SidEffectRenderResult> hit = audio->get_rendered_effect(HIT_STROKE_EFFECT);
    assert_true(hit != nullptr && hit->duration_seconds > 0.0, "der Hieb muss eine gemessene Dauer haben"_s);
    assert_true(audio->play_event_chain(array({SkullKeepCombatService::SOUND_PLAYER_ATTACKS, SkullKeepCombatService::SOUND_PLAYER_HITS})));
    // Kurz vor Ablauf steht das zweite Glied noch aus ...
    audio->advance_event_chain(hit->duration_seconds * 0.5);
    assert_true(audio->is_chaining(), "auf halber Strecke darf nichts wechseln"_s);
    // ... danach nicht mehr.
    audio->advance_event_chain(hit->duration_seconds);
    assert_false(audio->is_chaining());
}

// Ein stummes Glied haelt die Kette nicht auf.
void TestSkullKeepSounds::test_an_unknown_link_does_not_stall_the_chain() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_true(
        audio->play_event_chain(array({"kein_solches_ereignis"_s, SkullKeepCombatService::SOUND_PLAYER_HITS})),
        "das zweite Glied muss trotzdem klingen"_s);
    assert_eq(audio->effect_state->last_audio_id, PLAYER_HIT_EFFECT);
    assert_false(audio->is_chaining());
}

// Eine leere Kette ist kein Fehler, sondern schlicht kein Klang.
void TestSkullKeepSounds::test_an_empty_chain_is_silent() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_false(audio->play_event_chain(Array()));
    assert_true(audio->effect_state->last_audio_id.is_empty());
    assert_false(audio->is_chaining());
}

// Alle sechs muessen ueberhaupt klingen.
void TestSkullKeepSounds::test_all_six_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : each<String>(COMBAT_EVENTS().keys())) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

// --- Erzdaemon (Z. 300-322) ---------------------------------------------------

// Anflug (Z. 308) und Einschlag (Z. 317) sind zwei Klaenge, in dieser
// Reihenfolge; dazwischen liegt der Sprite-Anflug (Z. 310-314, Nr. 507).
void TestSkullKeepSounds::test_the_archdemon_event_has_two_sounds_in_order() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_eq(events->get_source_line(SkullKeepArchdemonService::SOUND_ATTACKS), "twnq Z. 308"_s);
    assert_eq(events->get_source_line(SkullKeepArchdemonService::SOUND_HITS), "twnq Z. 317"_s);
    // Die Bilderfolge nennt die beiden ueber ihre Konstanten -- der Klangname
    // selbst steht im Dienst.
    String source = FileAccess::get_file_as_string("res://scripts/locations/skull_keep_archdemon_picture.gd"_s);
    Int attacks = source.find("SkullKeepArchdemonService.SOUND_ATTACKS"_s);
    Int hits = source.find("SkullKeepArchdemonService.SOUND_HITS"_s);
    assert_true(attacks >= 0, "der Anflug wird nicht ausgeloest"_s);
    assert_true(hits > attacks, "der Einschlag gehoert HINTER den Anflug"_s);
}

// Der Einschlag wuerfelt seine Tonhoehe (`POKES+1,3+FNR(5)`) -- er klingt
// nicht zweimal gleich.
void TestSkullKeepSounds::test_the_archdemon_impact_rolls_its_pitch() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    bool randomized = false;
    for (Variant entry : each<Variant>(catalog->get_effect("twnq_l317"_s).get("static_pokes"_s, Array()))) {
        if (truthy(entry.to<Dictionary>().get("randomized"_s, false))) {
            randomized = true;
        }
    }
    assert_true(randomized, "Z. 317 wuerfelt die Tonhoehe"_s);
}

// --- Kristall-Raetsel (Z. 2322-2404) ------------------------------------------

// Der Funke steht MITTEN im Text: Z. 2322 druckt zwei Zeilen, Z. 2324 gatet
// und druckt dann die dritte. Wer ihn ans Ende haengt, hoert ihn neun Zeilen
// zu spaet.
void TestSkullKeepSounds::test_the_spark_sounds_between_the_second_and_third_line() {
    Ref<SkullKeepCrystalConversation> conversation =
        make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    conversation->start();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        conversation->handle_letter(letter);
    }
    for (String letter : "FALSCH"_s) {
        conversation->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_shout_enter();
    Int effect_index = -1;
    TypedArray<String> lines_before;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            assert_eq(step->text, SkullKeepCrystalConversation::EFFECT_WRONG_WORD);
            effect_index = index;
            break;
        }
    }
    assert_true(effect_index >= 0, "kein Effektschritt beim falschen Wort"_s);
    for (Int index = 0, index_end = effect_index; index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            lines_before.append(step->text);
        }
    }
    // Die letzten beiden Zeilen davor sind die von Z. 2322 ...
    assert_eq(lines_before.slice(lines_before.size() - 2), array({"DER SPLITTER"_s, "SCHLÄGT MIT"_s}));
    // ... und unmittelbar danach folgt die von Z. 2324.
    Ref<LocationDialogueStep> after = steps[effect_index + 1];
    assert_eq(after->text, "EINEM SINGENDEN"_s);
}

// Der Fluch klingt umgekehrt VOR seinem Text: Z. 2401-2404 stehen direkt
// hinter `HP=0` (Z. 2400), der Text erst ab Z. 2428.
void TestSkullKeepSounds::test_the_curse_sounds_before_its_first_word() {
    Ref<SkullKeepCrystalConversation> conversation =
        make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    conversation->start();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        conversation->handle_letter(letter);
    }
    for (String letter : SkullKeepCrystalConversation::DOOM_WORD) {
        conversation->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_shout_enter();
    assert_eq(conversation->outcome, SkullKeepCrystalConversation::Outcome::DOOM);
    Int effect_index = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            assert_eq(step->text, SkullKeepCrystalConversation::EFFECT_CURSE_KILLS);
            effect_index = index;
            break;
        }
    }
    assert_true(effect_index >= 0, "kein Effektschritt beim Fluch"_s);
    Ref<LocationDialogueStep> after = steps[effect_index + 1];
    assert_eq(after->text, "WAS HAST DU"_s, "der Fluch klingt vor seinem ersten Wort"_s);
}

// Das richtige Wort loest an dieser Stelle KEINEN Klang aus -- Z. 2321
// springt sofort nach 5000, der erste Klang des Abspanns steht dort.
void TestSkullKeepSounds::test_the_winning_word_has_no_sound_of_its_own() {
    Ref<SkullKeepCrystalConversation> conversation =
        make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    conversation->start();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        conversation->handle_letter(letter);
    }
    for (String letter : SkullKeepCrystalConversation::VICTORY_WORD) {
        conversation->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_shout_enter();
    assert_eq(conversation->outcome, SkullKeepCrystalConversation::Outcome::VICTORY);
    for (Ref<LocationDialogueStep> step : steps) {
        assert_true(step->kind != LocationDialogueStep::Kind::EFFECT, "der Siegesruf selbst klingt nicht"_s);
    }
}

// --- Abspann (Z. 5004-5132) ---------------------------------------------------

// Die vier Klaenge des Abspanns stehen in den extrahierten Daten, jeder an
// seiner Zeile.
void TestSkullKeepSounds::test_the_credits_carry_their_four_sounds() {
    String text = FileAccess::get_file_as_string("res://data/skull_keep/skull_keep_credits.json"_s);
    Variant parsed = JSON::parse_string(text);
    assert_true(is<Dictionary>(parsed), "Abspanndaten fehlen"_s);
    Dictionary expected = dict(
        {{5004, "skull_keep_crystal_activated"_s},
         {5030, "skull_keep_crystal_explodes"_s},
         {5042, "skull_keep_shockwave"_s},
         {5132, "skull_keep_sunlight_returns"_s}});
    // **`EFFECT` ist nicht mehr nur Klang.** Seine Klassendoku sah
    // „ortsspezifische Bildschirm-/Toneffekte" immer vor; seit Nr. 246 (die
    // Druckwelle) und Nr. 248 (der Sturz ins Nichts) gibt es beide Arten.
    // Der Test führt sie deshalb NAMENTLICH — eine unbekannte Kennung fällt
    // dann auf, statt lautlos als Klang zu zählen.
    Dictionary screen_effect_ids = dict(
        {{"skull_keep_shockwave_row:0"_s, true},
         {"skull_keep_shockwave_row:1"_s, true},
         {"skull_keep_shockwave_row:2"_s, true},
         {"skull_keep_shockwave_row:3"_s, true},
         {"skull_keep_shockwave_row:4"_s, true},
         {"skull_keep_fall_into_nothing"_s, true},
         {"skull_keep_hero_vanishes"_s, true},
         {"skull_keep_map_off"_s, true}});
    Dictionary seen;
    Int screen_effects = 0;
    for (Variant entry : parsed.to<Dictionary>().get("sequence"_s, Array()).to<Array>()) {
        Dictionary record = entry.to<Dictionary>();
        if (to_string(record.get("kind"_s, ""_s)) != "EFFECT"_s) {
            continue;
        }
        String event_id = to_string(record.get("event_id"_s, ""_s));
        if (event_id.begins_with(SkullKeepController::TILES_PREFIX)) {
            continue;
        }
        if (screen_effect_ids.has(event_id)) {
            screen_effects += 1;
            continue;
        }
        seen.set(to_int(record.get("basic_line"_s, 0)), event_id);
    }
    assert_eq(seen, expected);
    // Fünf Reihen der Druckwelle, die Naht des Sturzes, die Figur und die Karte (Nr. 515).
    assert_eq(screen_effects, 8, "die acht Bildschirmeffekte des Abspanns"_s);
}

// Der erste Klang steht VOR der ersten Textzeile (Z. 5004 gegen Z. 5010),
// die Explosion HINTER "WEISSEN LICHT..." und das Sonnenlicht VOR "DIE
// WOLKENDECKE".
void TestSkullKeepSounds::test_the_credit_sounds_sit_at_their_place_in_the_text() {
    Ref<SkullKeepCredits> credits = make<SkullKeepCredits>();
    assert_true(credits->is_loaded(), "Abspanndaten nicht ladbar"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = credits->build_steps();
    // Davor stehen nur der gluehende Kristall und seine Farbe (Z. 5000/5002).
    assert_eq(steps[2]->kind, LocationDialogueStep::Kind::EFFECT);
    assert_eq(steps[2]->text, "skull_keep_crystal_activated"_s);
    Int explodes = -1;
    Int shockwave = -1;
    Int sunlight = -1;
    Int white_light = -1;
    Int clouds = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            const String subject = step->text;
            if (subject == "skull_keep_crystal_explodes"_s) {
                explodes = index;
            } else if (subject == "skull_keep_shockwave"_s) {
                shockwave = index;
            } else if (subject == "skull_keep_sunlight_returns"_s) {
                sunlight = index;
            }
        } else if (step->kind == LocationDialogueStep::Kind::LINE) {
            if (step->text == "WEISSEN LICHT..."_s) {
                white_light = index;
            } else if (step->text == "DIE WOLKENDECKE"_s && clouds < 0) {
                clouds = index;
            }
        }
    }
    assert_true(white_light >= 0 && clouds >= 0, "die Ankertexte fehlen"_s);
    assert_true(explodes > white_light, "die Explosion gehoert hinter das weisse Licht"_s);
    assert_true(shockwave > explodes, "die Druckwelle klingt nach der Explosion"_s);
    assert_true(sunlight < clouds, "das Sonnenlicht klingt vor der Wolkendecke"_s);
    // **KORREKTUR 2026-09-03 (Abweichung Nr. 240.7).** Hier stand
    // `assert_eq(shockwave, explodes + 1, "die Druckwelle folgt
    // unmittelbar")`. Das war nur wahr, weil zwischen den beiden Klaengen
    // etwas FEHLTE: im Original liegt dort die ganze Farbanimation der
    // Explosion (`twnq` Z. 5030-5040) -- Z. 5030 setzt den weissen Blitz,
    // Z. 5032-5038 treiben die Landschaft durch sechs Farben, Z. 5040
    // schaltet auf Cyan. Erst dann kommt Z. 5042.
    //
    // Der Test hat die Luecke damit festgeschrieben. Statt der Nachbarschaft
    // prueft er jetzt, WAS dazwischen liegt -- das ist die staerkere
    // Zusicherung, und sie faellt auch dann auf, wenn jemand die Animation
    // wieder herausnimmt.
    TypedArray<String> dazwischen;
    for (Int index = explodes + 1, index_end = shockwave; index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        switch (step->kind) {
            case LocationDialogueStep::Kind::SCREEN_COLOR: {
                dazwischen.append(step->text);
                break;
            }
            case LocationDialogueStep::Kind::DELAY: {
                dazwischen.append("DELAY"_s);
                break;
            }
            case LocationDialogueStep::Kind::EFFECT: {
                dazwischen.append(step->text);
                break;
            }
            default: {
                assert_true(false, "unerwarteter Schritt zwischen den Klaengen"_s);
                break;
            }
        }
    }
    assert_eq(
        dazwischen,
        array_of<String>(
            {"background:1"_s, "DELAY"_s, "landscape:10"_s, "DELAY"_s, "landscape:7"_s, "DELAY"_s, "landscape:10"_s, "DELAY"_s,
             "landscape:2"_s, "DELAY"_s, "landscape:9"_s, "DELAY"_s, "landscape:11"_s, "DELAY"_s, "skull_keep_tiles:-3,-2,1;0,-2,1"_s,
             "DELAY"_s, "background:3"_s}),
        "die Farbanimation aus Z. 5030-5040"_s);
}

// Zwei Klaenge unmittelbar hintereinander duerfen sich nicht abschneiden:
// `enqueue_event()` haengt an, statt zu ersetzen.
void TestSkullKeepSounds::test_enqueue_appends_instead_of_cutting_the_running_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_true(audio->enqueue_event("skull_keep_crystal_explodes"_s), "die Explosion bleibt stumm: %s"_s % audio->last_warning);
    String first = audio->effect_state->last_audio_id;
    assert_false(first.is_empty());
    assert_true(audio->enqueue_event("skull_keep_sunlight_returns"_s));
    assert_eq(audio->effect_state->last_audio_id, first, "der laufende Klang darf nicht ersetzt werden"_s);
    assert_true(audio->is_chaining(), "der zweite muss warten"_s);
    audio->advance_event_chain(30.0);
    assert_true(audio->effect_state->last_audio_id != first, "danach kommt der zweite"_s);
}

// Ist nichts mehr zu hoeren, spielt enqueue_event() sofort.
void TestSkullKeepSounds::test_enqueue_plays_at_once_when_nothing_is_running() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_true(audio->enqueue_event("skull_keep_crystal_explodes"_s));
    audio->advance_event_chain(30.0);
    assert_false(audio->is_chaining());
    audio->effect_state->last_audio_id = ""_s;
    assert_true(audio->enqueue_event("skull_keep_sunlight_returns"_s));
    assert_false(audio->effect_state->last_audio_id.is_empty(), "ohne laufenden Klang wird sofort angeschlagen"_s);
}

// --- Die Verdrahtung der uebrigen zwoelf ---------------------------------------
// Alle neunzehn Ereignisse der Feste haben einen Aufrufer.
//
// Die projektweite Fassung dieser Pruefung steht in
// `test_sound_effect_event_mapping.gd::test_every_named_event_has_a_caller`;
// dieser Test hier haelt sie fuer den Ort fest, an dem sie zuerst
// fehlgeschlagen waere.

void TestSkullKeepSounds::test_every_skull_keep_event_has_a_caller() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    String haystack = ""_s;
    for (String path : array_of<String>(
             {"res://scripts/locations/skull_keep_controller.gd"_s, "res://scripts/locations/skull_keep_combat_service.gd"_s,
              "res://scripts/locations/skull_keep_archdemon_service.gd"_s, "res://scripts/locations/skull_keep_crystal_conversation.gd"_s,
              "res://data/skull_keep/skull_keep_credits.json"_s, "res://scripts/magic/spell_casting_service.gd"_s})) {
        haystack += FileAccess::get_file_as_string(path);
    }
    PackedStringArray missing;
    for (String event_id : events->get_event_ids()) {
        if (!event_id.begins_with("skull_keep_"_s)) {
            continue;
        }
        if (!haystack.contains(event_id)) {
            missing.append(event_id);
        }
    }
    assert_eq(missing.size(), 0, "ohne Aufrufer: %s"_s % array({missing}));
}

// --- Die Dauer der Druckwelle (gemessen 2026-08-19) ---------------------------

// `twnq` Z. 5042-5046 war bis zum 2026-08-19 die letzte Klangstelle des
// Spiels ohne gemessene Dauer, und deshalb die letzte ohne Tonhoehe: ohne
// Zeitwert legt `tools/extract_sound_effects.py` die drei Zeilen bewusst
// nicht zusammen (sie klaenge sonst stumm statt einzeltoenig).
//
// Gemessen ist sie jetzt **im Gastsystem** -- CIA-2 Timer A/B im
// Kaskadenmodus, gestartet und gestoppt aus zwei eingefuegten Zeilen
// 5041/5047, waehrend die Originalzeilen unveraendert an ihrer Stelle
// laufen. Herleitung und Gegenproben: docs/sound_loop_repetition_analysis.md
// Abschnitt 14.
void TestSkullKeepSounds::test_the_shockwave_is_a_measured_sweep() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(), "Klangkatalog nicht ladbar"_s);
    Dictionary effect = catalog->get_effect("twnq_l5042"_s);
    assert_false(effect.is_empty(), "twnq_l5042 fehlt im Katalog"_s);
    assert_eq(to_string(effect.get("kind"_s, ""_s)), "sweep"_s, "seit der Messung legt der Extraktor Z. 5042/5044/5046 zusammen"_s);
    Array sweeps = effect.get("sweeps"_s, Array()).to<Array>();
    assert_eq(sweeps.size(), 1);
    Dictionary sweep = sweeps[0].to<Dictionary>();
    assert_eq(to_string(sweep.get("timing_confidence"_s, ""_s)), "measured"_s);
    assert_eq(to_int(sweep.get("iterations"_s, 0)), 5, "fuenf aeussere Durchlaeufe"_s);
    // 2.041.700 Zyklen fuer fuenf Durchlaeufe bei 985.248 Hz (Nr. 514).
    assert_true(
        absf(to_float(sweep.get("seconds_per_iteration"_s, 0.0)) - 0.414454) < 0.000002,
        "Dauer je Durchlauf: %f"_s % to_float(sweep.get("seconds_per_iteration"_s, 0.0)));
    assert_true(
        absf(to_float(sweep.get("duration_seconds"_s, 0.0)) - 2.0723) < 0.0002,
        "Gesamtdauer: %f"_s % to_float(sweep.get("duration_seconds"_s, 0.0)));
}

// Die Tonhoehe wandert: `POKES+1,30+I*20` laeuft von 30 auf 110. Genau daran
// haengt die Streichung aus
// `test_sound_effect_event_mapping.gd::EVENTS_WITHOUT_A_PITCH`.
void TestSkullKeepSounds::test_the_shockwave_sweeps_its_pitch_upward() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    Dictionary sweep = catalog->get_effect("twnq_l5042"_s).get("sweeps"_s, Array()).to<Array>()[0].to<Dictionary>();
    assert_eq(to_string(sweep.get("direction"_s, ""_s)), "rising"_s);
    Array targets = sweep.get("targets"_s, Array()).to<Array>();
    assert_eq(targets.size(), 1);
    Dictionary target = targets[0].to<Dictionary>();
    assert_eq(to_string(target.get("register"_s, ""_s)), "freq_hi"_s);
    assert_eq(to_string(target.get("expression"_s, ""_s)), "30+I*20"_s);
}

// Und sie klingt auch wirklich -- mit einer Tonhoehe groesser null.
//
// Bewusst mit einem FRISCHEN Controller statt mit dem Autoload: der geteilte
// haelt Renderergebnisse ueber die ganze Editorsitzung fest und liefert nach
// einem Katalogneubau die Vorgaengerfassung (siehe
// docs/sound_loop_repetition_analysis.md Abschnitt 10.5).
void TestSkullKeepSounds::test_the_shockwave_now_has_an_audible_pitch() {
    Ref<OriginalAudioController> controller = make<OriginalAudioController>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(controller);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!controller->is_node_ready()) {
        controller->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    Ref<SidEffectRenderResult> rendered = controller->get_rendered_effect(events->get_effect_id("skull_keep_shockwave"_s));
    assert_true(rendered != nullptr, "kein Renderergebnis"_s);
    assert_true(rendered->is_audible(), "die Druckwelle bleibt stumm"_s);
    double highest = 0.0;
    for (Dictionary entry : rendered->voices) {
        Dictionary voice = entry;
        highest = maxf(highest, to_float(voice.get("frequency_hz_high"_s, voice.get("frequency_hz"_s, 0.0))));
    }
    controller->queue_free();
    assert_true(highest > 0.0, "die Stelle klingt weiterhin bei 0 Hz"_s);
}

static const ClassBinder<TestSkullKeepSounds> binder_TestSkullKeepSounds(
    "TestSkullKeepSounds", "res://tests/test_skull_keep_sounds.gd", [](ClassInfo& c) {
        c.test(
            "test_the_six_combat_events_are_mapped_to_their_original_lines",
            &TestSkullKeepSounds::test_the_six_combat_events_are_mapped_to_their_original_lines);
        c.test(
            "test_the_combat_step_is_a_different_line_than_the_location_step",
            &TestSkullKeepSounds::test_the_combat_step_is_a_different_line_than_the_location_step);
        c.test("test_only_the_golem_crumbles_audibly", &TestSkullKeepSounds::test_only_the_golem_crumbles_audibly);
        c.test("test_a_parry_reports_the_parry_sound", &TestSkullKeepSounds::test_a_parry_reports_the_parry_sound);
        c.test("test_a_miss_adds_no_sound_of_its_own", &TestSkullKeepSounds::test_a_miss_adds_no_sound_of_its_own);
        c.test("test_every_hit_reports_the_hit_sound", &TestSkullKeepSounds::test_every_hit_reports_the_hit_sound);
        c.test(
            "test_a_killed_golem_appends_the_crumble_after_the_hit",
            &TestSkullKeepSounds::test_a_killed_golem_appends_the_crumble_after_the_hit);
        c.test("test_a_killed_phantom_stays_silent", &TestSkullKeepSounds::test_a_killed_phantom_stays_silent);
        c.test("test_the_controller_triggers_every_combat_event", &TestSkullKeepSounds::test_the_controller_triggers_every_combat_event);
        c.test(
            "test_a_blocked_combat_step_never_reaches_the_step_line",
            &TestSkullKeepSounds::test_a_blocked_combat_step_never_reaches_the_step_line);
        c.test(
            "test_a_chain_starts_the_first_link_and_holds_the_second",
            &TestSkullKeepSounds::test_a_chain_starts_the_first_link_and_holds_the_second);
        c.test(
            "test_the_chain_waits_the_measured_duration_of_the_running_link",
            &TestSkullKeepSounds::test_the_chain_waits_the_measured_duration_of_the_running_link);
        c.test("test_an_unknown_link_does_not_stall_the_chain", &TestSkullKeepSounds::test_an_unknown_link_does_not_stall_the_chain);
        c.test("test_an_empty_chain_is_silent", &TestSkullKeepSounds::test_an_empty_chain_is_silent);
        c.test("test_all_six_events_produce_a_sound", &TestSkullKeepSounds::test_all_six_events_produce_a_sound);
        c.test("test_the_archdemon_event_has_two_sounds_in_order", &TestSkullKeepSounds::test_the_archdemon_event_has_two_sounds_in_order);
        c.test("test_the_archdemon_impact_rolls_its_pitch", &TestSkullKeepSounds::test_the_archdemon_impact_rolls_its_pitch);
        c.test(
            "test_the_spark_sounds_between_the_second_and_third_line",
            &TestSkullKeepSounds::test_the_spark_sounds_between_the_second_and_third_line);
        c.test("test_the_curse_sounds_before_its_first_word", &TestSkullKeepSounds::test_the_curse_sounds_before_its_first_word);
        c.test("test_the_winning_word_has_no_sound_of_its_own", &TestSkullKeepSounds::test_the_winning_word_has_no_sound_of_its_own);
        c.test("test_the_credits_carry_their_four_sounds", &TestSkullKeepSounds::test_the_credits_carry_their_four_sounds);
        c.test(
            "test_the_credit_sounds_sit_at_their_place_in_the_text",
            &TestSkullKeepSounds::test_the_credit_sounds_sit_at_their_place_in_the_text);
        c.test(
            "test_enqueue_appends_instead_of_cutting_the_running_sound",
            &TestSkullKeepSounds::test_enqueue_appends_instead_of_cutting_the_running_sound);
        c.test(
            "test_enqueue_plays_at_once_when_nothing_is_running", &TestSkullKeepSounds::test_enqueue_plays_at_once_when_nothing_is_running);
        c.test("test_every_skull_keep_event_has_a_caller", &TestSkullKeepSounds::test_every_skull_keep_event_has_a_caller);
        c.test("test_the_shockwave_is_a_measured_sweep", &TestSkullKeepSounds::test_the_shockwave_is_a_measured_sweep);
        c.test("test_the_shockwave_sweeps_its_pitch_upward", &TestSkullKeepSounds::test_the_shockwave_sweeps_its_pitch_upward);
        c.test("test_the_shockwave_now_has_an_audible_pitch", &TestSkullKeepSounds::test_the_shockwave_now_has_an_audible_pitch);
    });

}  // namespace ddd
