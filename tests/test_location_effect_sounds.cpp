// Uebersetzt aus tests/test_location_effect_sounds.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/cities/city_gate_catalog.h"
#include "game/cities/city_gate_conversation.h"
#include "game/cities/city_map_loader.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healing_conversation.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/spell_casting_service.h"
#include "game/training/trainer_catalog.h"
#include "game/training/training_conversation.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft die Ortsklaenge, die an einem GESPRAECH haengen statt an einem
// Schritt -- Heilung, Magie-Empfaenglichkeit und der Stadtzoll.
//
// Alle drei laufen ueber denselben Weg: die Gespraechsklasse meldet einen
// `LocationDialogueStep.Kind.EFFECT` an und kennt selbst kein Audio, der
// Ortscontroller setzt die Effektkennung in ein Klangereignis um.
//
// Warum ein eigener Schritt und nicht ein Aufruf beim Berechnen: das Original
// setzt diese Effekte an eine BESTIMMTE Stelle im Textfluss, und die ist je
// Ort verschieden -- am Treiber nachgesehen, nicht von einer Stelle auf die
// andere geschlossen:
//
//   twnb 504 -> 510    Druidenhuette: erst "LASS MICH DICH HEILEN...",
//                      dann Klang und Blitz
//   twnd 1034 -> 1037  Heiler der Stadt: erst Klang und Blitz, DANN
//                      "NUN BIST DU GEHEILT."
//   twnf 1114/1115/1117  Trainer: der Klang steht ZWISCHEN den beiden
//                      Textbloecken
//   twnj 1009/1011     Stadtzoll: erst "DEIN WEG IST FREI", dann der Klang
//
// Wer den Effekt im Moment der Berechnung ausloest, hoert ihn an drei von
// vier dieser Stellen zu frueh.
class TestLocationEffectSounds : public McpTestSuite {
    DDD_CLASS(TestLocationEffectSounds, McpTestSuite)
public:
    inline static const String HEALER_EFFECT = "twnd_l1034"_s;
    inline static const String DRUID_MAGIC_EFFECT = "twnb_l1004"_s;
    inline static const String TOLL_EFFECT = "twnj_l1011"_s;

    String suite_name() override;
    Ref<OriginalAudioController> _armed_audio();
    void test_the_druid_heals_with_the_healers_sound();
    void test_the_magic_receptivity_sound_and_flash_share_one_variable();
    void test_the_toll_is_its_own_line_with_the_step_registers();
    void test_paying_the_toll_appends_an_effect_step_after_the_text();
    void test_the_controllers_translate_the_effects_into_events();
    void test_all_three_events_produce_a_sound();
    void test_the_text_waits_for_the_sound_loop();
    Ref<CharacterData> _training_character();
    TypedArray<Ref<LocationDialogueStep>> _type(Variant conversation, String keyword);
    Int _index_of_kind(TypedArray<Ref<LocationDialogueStep>> steps, Int kind, String text = ""_s);
    Int _first_line_index(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_city_healer_sounds_before_the_sentence();
    void test_a_refused_treatment_stays_silent();
    void test_the_trainer_sound_sits_between_the_two_text_blocks();
    void test_the_trainers_without_a_second_block_sound_after_the_sentence();
    void test_the_thinker_trains_in_silence();
    void test_the_four_trainer_sounds_are_four_different_places();
    void test_the_bannbrecher_has_two_different_places();
    void test_the_service_picks_the_sound_by_location();
    void test_a_failed_bannbrecher_stays_silent();
    void test_both_special_locations_play_their_result_sound();
};

String TestLocationEffectSounds::suite_name() {
    return "location_effect_sounds"_s;
}

// Das Autoload liest seine Kataloge in `_ready()` -- im Editor also beim
// Editorstart. Eine lange offene Sitzung haelt sonst einen alten Stand
// (gemessen: 67 statt 152 Ereignisse).
Ref<OriginalAudioController> TestLocationEffectSounds::_armed_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    audio->event_catalog->load_from_file();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// --- Die Belege ---------------------------------------------------------------

// Die Druidenhuette heilt mit DEMSELBEN Klang wie der Heiler der Staedte, nur
// unter anderer Zeilennummer (`twnb` Z. 510 gegen `twnd` Z. 1034). Deshalb
// traegt sie keinen eigenen Ereignisnamen -- eine Kopie bekommt keinen
// zweiten Namen, sie steht in `also_at`.
void TestLocationEffectSounds::test_the_druid_heals_with_the_healers_sound() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_eq(events->get_effect_id("healer_treatment"_s), HEALER_EFFECT);
    assert_contains(
        events->get_event("healer_treatment"_s).get("also_at"_s, Array()), "twnb Z.510"_s,
        "die Druidenhuette muss als Kopie eingetragen sein"_s);
}

// Die Magie-Empfaenglichkeit ist der Klang, dessen Tonhoehe und
// Bildschirmfarbe an DERSELBEN Variablen haengen:
//
//   1004 ...:POKES+4,33:K=7:...
//   1005 FORI=0TO66:K=10-K:POKES+1,K*8:POKE53281,K:POKE53280,K:NEXT
//
// `K` kippt zwischen 7 und 3 -- Ton und Blitz laufen im Gleichtakt. Der Blitz
// war im Port schon nachgebaut, der Ton fehlte bis 2026-08-10.
void TestLocationEffectSounds::test_the_magic_receptivity_sound_and_flash_share_one_variable() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String ramp = to_string(catalog->get_effect("twnb_l1005"_s).get("raw_line"_s, ""_s));
    assert_true(ramp.contains("K=10-K"_s), "die kippende Variable: %s"_s % ramp);
    assert_true(ramp.contains("POKES+1,K*8"_s), "sie fuehrt die Tonhoehe"_s);
    assert_true(ramp.contains("POKE53281,K"_s), "und dieselbe Variable die Farbe"_s);
    // Frisch gerendert, nicht ueber das Autoload: dessen Klangkatalog UND
    // dessen Renderzwischenspeicher stammen vom Editorstart.
    Ref<SidEffectRenderResult> rendered =
        make<SidEffectRenderer>()->render_sequence(array({catalog->get_effect(DRUID_MAGIC_EFFECT), catalog->get_effect("twnb_l1005"_s)}));
    assert_true(rendered->is_audible());
    Dictionary voice = rendered->voices[0];
    assert_true(
        absf(to_float(voice["frequency_hz_low"_s]) - 360.8) < 1.0 && absf(to_float(voice["frequency_hz_high"_s]) - 841.9) < 1.0,
        "K=3 und K=7 ergeben 360,8 und 841,9 Hz, sind %.1f und %.1f"_s
            % array({to_float(voice["frequency_hz_low"_s]), to_float(voice["frequency_hz_high"_s])}));
}

// Der Zoll quittiert mit demselben kurzen Rauschklick wie ein Schritt
// (`twnj` Z. 1011 hat die Register von Z. 6100) -- aber es ist eine eigene
// Zeile und deshalb ein eigenes Ereignis.
void TestLocationEffectSounds::test_the_toll_is_its_own_line_with_the_step_registers() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    assert_eq(events->get_effect_id("city_gate_toll_paid"_s), TOLL_EFFECT);
    assert_eq(events->get_source_line("city_gate_toll_paid"_s), "twnj Z. 1011"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String line = to_string(catalog->get_effect(TOLL_EFFECT).get("raw_line"_s, ""_s));
    for (String register_ : array_of<String>({"POKES+5,16"_s, "POKES+1,12"_s, "POKES+4,129"_s})) {
        assert_true(line.contains(register_), "%s fehlt: %s"_s % array({register_, line}));
    }
}

// --- Die Verdrahtung ----------------------------------------------------------

// Der Zollklang wird als Effektschritt angemeldet, und zwar HINTER dem
// Freigabetext. Das Original spielt ihn auf Z. 1011, nach dem PRINT von
// Z. 1009 und den vier Tor-POKEs von Z. 1010.
void TestLocationEffectSounds::test_paying_the_toll_appends_an_effect_step_after_the_text() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 500;
    Ref<CityGateConversation> conversation = make<CityGateConversation>();
    conversation->character_override = character;
    Ref<CityGateData> gate = CityGateCatalog::get_for_city("mubrak"_s);
    assert_true(gate != nullptr, "Mubrak hat ein Tor"_s);
    conversation->map_data = make<CityMapLoader>()->load_city("mubrak"_s);
    conversation->start(gate);
    // Schluesselwort "STADTZOLL", vier Buchstaben wie im Original.
    for (String letter : array_of<String>({"S"_s, "T"_s, "A"_s, "D"_s})) {
        conversation->handle_letter(letter);
    }
    conversation->handle_yes_no(true);                                                // "SIEHST DU DAS EIN?"
    conversation->handle_yes_no(true);                                                // "DAS KOSTET DICH ... WILLST DU"
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);  // "DU BEZAHLEN?"
    assert_true(conversation->gate_opened, "das Tor muss offen sein"_s);
    Int effect_index = -1;
    Int last_line_index = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            assert_eq(step->text, CityGateConversation::EFFECT_TOLL_PAID);
            effect_index = index;
        } else if (step->kind == LocationDialogueStep::Kind::LINE && effect_index < 0) {
            last_line_index = index;
        }
    }
    assert_true(effect_index >= 0, "kein Effektschritt nach dem Bezahlen"_s);
    assert_true(effect_index > last_line_index, "der Klang gehoert HINTER den Text, nicht davor"_s);
}

// Beide Ortscontroller setzen die Effektkennungen in Klangereignisse um.
// Faellt das beim naechsten Umbau heraus, verschwindet der Klang, ohne dass
// ein anderer Test etwas merkt -- ein stummer Pfad meldet sich nicht selbst.
void TestLocationEffectSounds::test_the_controllers_translate_the_effects_into_events() {
    Dictionary expected = dict(
        {{"res://scripts/cities/city_controller.gd"_s, array({"city_gate_toll_paid"_s})},
         {"res://scripts/locations/druid_cottage_controller.gd"_s, array({"healer_treatment"_s, "druid_magic_receptivity_raised"_s})}});
    for (Variant path : expected.keys()) {
        String source = FileAccess::get_file_as_string(path.to<String>());
        assert_false(source.is_empty(), "Steuerung nicht lesbar: %s"_s % path);
        for (Variant event_id : expected[path].to<Array>()) {
            assert_true(source.contains("\"%s\""_s % to_string(event_id)), "%s loest %s nicht aus"_s % array({path, event_id}));
        }
    }
}

// Alle drei muessen ueberhaupt klingen.
void TestLocationEffectSounds::test_all_three_events_produce_a_sound() {
    Ref<OriginalAudioController> audio = _armed_audio();
    for (String event_id : array_of<String>({"healer_treatment"_s, "druid_magic_receptivity_raised"_s, "city_gate_toll_paid"_s})) {
        audio->effect_state->last_audio_id = ""_s;
        assert_true(audio->play_event(event_id), "%s bleibt stumm: %s"_s % array({event_id, audio->last_warning}));
        assert_false(audio->effect_state->last_audio_id.is_empty());
    }
}

// Abweichung Nr. 393: BASIC faehrt den Klang selbst (`twnd` Z. 1035
// `FORI=5TO255STEP5:...:NEXT`) und druckt `NUN BIST DU` erst danach.
void TestLocationEffectSounds::test_the_text_waits_for_the_sound_loop() {
    Ref<OriginalAudioController> audio = _armed_audio();
    assert_true(audio->play_event("healer_treatment"_s), audio->last_warning);
    double remaining = audio->get_current_loop_seconds();
    assert_true(remaining > 1.3 && remaining <= 1.65, "Z. 1035 laeuft 1,6 s: %f"_s % remaining);
    Ref<IngameScreen> screen = make<IngameScreen>();
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::wait_for_sound_loop(), LocationDialogueStep::line("NUN BIST DU"_s)});
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    renderer->sound_loop_seconds = method(audio, &OriginalAudioController::get_current_loop_seconds, "get_current_loop_seconds"_s);
    assert_eq(renderer->render(screen, steps), LocationDialogueRenderer::Pause::DELAY);
    assert_gt(renderer->delay_seconds, 1.0);
    assert_eq(steps.size(), 1, "der Text steht noch aus"_s);
    // Ohne Klang keine Pause.
    renderer->sound_loop_seconds = Callable();
    steps.push_front(LocationDialogueStep::wait_for_sound_loop());
    renderer->render(screen, steps);
    assert_eq(steps.size(), 0);
    screen->free();
}

// --- Heiler und Trainer in den Staedten --------------------------------------

Ref<CharacterData> TestLocationEffectSounds::_training_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 5;
    character->attack = 10;
    character->defense = 10;
    character->strength = 10;
    character->dexterity = 10;
    character->intelligence = 10;
    character->charisma = 10;
    character->pending_combat_training_points = 2;
    character->pending_attribute_training_points = 3;
    return character;
}

TypedArray<Ref<LocationDialogueStep>> TestLocationEffectSounds::_type(Variant conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = invoke(conversation, "handle_letter"_s, letter).to<TypedArray<Ref<LocationDialogueStep>>>();
    }
    return steps;
}

// Die Position eines Schrittes einer bestimmten Art, -1 wenn er fehlt.
Int TestLocationEffectSounds::_index_of_kind(TypedArray<Ref<LocationDialogueStep>> steps, Int kind, String text) {
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        Ref<LocationDialogueStep> step = steps[index];
        if (step->kind == kind && (text.is_empty() || step->text == text)) {
            return index;
        }
    }
    return -1;
}

Int TestLocationEffectSounds::_first_line_index(TypedArray<Ref<LocationDialogueStep>> steps) {
    return _index_of_kind(steps, LocationDialogueStep::Kind::LINE);
}

// Beim Heiler der Staedte klingt es VOR dem Satz -- Z. 1034-1036 stehen vor
// dem "NUN BIST DU GEHEILT" von Z. 1037.
//
// In der Druidenhuette ist es genau umgekehrt (Z. 504 "LASS MICH DICH
// HEILEN...", danach Z. 510-514). Zwei Stellen, dieselbe Behandlung, andere
// Reihenfolge -- beide am Treiber nachgesehen, nicht von der einen auf die
// andere geschlossen.
void TestLocationEffectSounds::test_the_city_healer_sounds_before_the_sentence() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 100;
    character->vitality = 40;
    character->vitality_max = 100;
    character->poison_level = 5;
    Ref<HealingConversation> conversation = make<HealingConversation>(HealerCatalog::get_healer("hypochondrius"_s), character);
    conversation->start();
    _type(conversation, "ENTG"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    // Seit dem 2026-08-23 unterscheidet die Kennung die beiden Behandlungen:
    // der Klang ist derselbe (`twnd` Z. 1034), der Blitz nicht -- Z. 1035
    // rechnet `K=Z-K`, und `Z` ist 5 beim Entgiften, 18 beim Regenerieren
    // (Abweichung Nr. 148).
    Int effect_index = _index_of_kind(steps, LocationDialogueStep::Kind::EFFECT, HealingConversation::EFFECT_TREATMENT_POISON);
    assert_true(effect_index >= 0, "die Behandlung meldet keinen Effekt an"_s);
    assert_true(effect_index < _first_line_index(steps), "der Klang gehoert VOR den Satz (Z. 1034-1036 vor Z. 1037)"_s);
}

// Ohne Gold springt Z. 9000 zurueck, bevor Z. 1034 erreicht wird -- dann darf
// auch nichts klingen. Ein Klang bei einer NICHT stattgefundenen Behandlung
// faellt sonst niemandem auf.
void TestLocationEffectSounds::test_a_refused_treatment_stays_silent() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 0;
    character->vitality = 40;
    character->vitality_max = 100;
    character->poison_level = 5;
    Ref<HealingConversation> conversation = make<HealingConversation>(HealerCatalog::get_healer("hypochondrius"_s), character);
    conversation->start();
    _type(conversation, "ENTG"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(_index_of_kind(steps, LocationDialogueStep::Kind::EFFECT), -1, "ohne Gold gibt es keine Behandlung und keinen Klang"_s);
}

// Bei Questor und ueselguer steht die Uebung ZWISCHEN den beiden Textbloecken
// (Z. 1114 "ALSO GUT, LASS UNS UEBEN...", dann Z. 1115/1116, dann Z. 1117
// "SO, NUN BIST DU GESCHICKTER"). Die Leerzeile dafuer war im Port schon da,
// der Klang fehlte.
void TestLocationEffectSounds::test_the_trainer_sound_sits_between_the_two_text_blocks() {
    Ref<CharacterData> character = _training_character();
    Ref<TrainingConversation> conversation = make<TrainingConversation>(TrainerCatalog::get_trainer("questor"_s), character);
    conversation->start();
    _type(conversation, "DIEB"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(character->dexterity, 11, "das Training muss stattgefunden haben"_s);
    Int effect_index =
        _index_of_kind(steps, LocationDialogueStep::Kind::EFFECT, TrainingConversation::EFFECT_TRAINING_PREFIX + "dexterity"_s);
    assert_true(effect_index >= 0, "kein Effektschritt: %s"_s % effect_index);
    Int lines_before = 0;
    Int lines_after = 0;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::LINE) {
            continue;
        }
        if (index < effect_index) {
            lines_before += 1;
        } else {
            lines_after += 1;
        }
    }
    assert_gt(lines_before, 0, "vor dem Klang steht der erste Textblock"_s);
    assert_gt(lines_after, 0, "nach dem Klang der zweite"_s);
}

// Ator und Arnold haben keinen zweiten Textblock -- dort steht die Uebung
// HINTER dem Satz (Z. 1079-1081 bzw. Z. 1161-1164).
void TestLocationEffectSounds::test_the_trainers_without_a_second_block_sound_after_the_sentence() {
    for (TypedArray<String> entry : array_of<TypedArray<String>>(
             {array_of<String>({"ator"_s, "ANGR"_s, "attack"_s}), array_of<String>({"arnold"_s, "TRAI"_s, "strength"_s})})) {
        Ref<CharacterData> character = _training_character();
        Ref<TrainingConversation> conversation = make<TrainingConversation>(TrainerCatalog::get_trainer(entry[0]), character);
        conversation->start();
        TypedArray<Ref<LocationDialogueStep>> steps = _type(conversation, entry[1]);
        if (_index_of_kind(steps, LocationDialogueStep::Kind::EFFECT) < 0) {
            steps = conversation->handle_yes_no(true);
        }
        Int effect_index =
            _index_of_kind(steps, LocationDialogueStep::Kind::EFFECT, TrainingConversation::EFFECT_TRAINING_PREFIX + entry[2]);
        assert_true(effect_index >= 0, "%s meldet keinen Effekt an"_s % entry[0]);
        assert_true(effect_index > _first_line_index(steps), "%s: der Klang gehoert hinter den Satz"_s % entry[0]);
    }
}

// Jiovans Unterricht in Muspel ist im Original STUMM: `twni` Z. 1310-1322
// enthaelt keine einzige SID-Anweisung, nur zwei Warteschleifen ("IHR
// DENKT...", "ERLEUCHTUNG!"). Vier von fuenf Trainern klingen, der Denker
// nicht.
//
// Dieser Test haelt den Befund fest, damit ihn niemand "hilfsbereit"
// nachtraegt -- ein erfundener Klang ist genauso falsch wie ein fehlender.
void TestLocationEffectSounds::test_the_thinker_trains_in_silence() {
    Ref<CharacterData> character = _training_character();
    Ref<TrainingConversation> conversation = make<TrainingConversation>(TrainerCatalog::get_trainer("jiovan"_s), character);
    conversation->start();
    _type(conversation, "KLUG"_s);
    conversation->handle_yes_no(false);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(character->intelligence, 11, "das Training muss stattgefunden haben"_s);
    // Der Statuskasten (Nr. 542) ist kein Klang.
    for (Ref<LocationDialogueStep> step : steps) {
        assert_true(
            step->kind != LocationDialogueStep::Kind::EFFECT || step->text == StatusPanelHold::SHOW_VALUES,
            "Jiovan macht im Original keinen Ton"_s);
    }
    // Und die Zuordnung kennt gar kein Intelligenzereignis.
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    assert_false(events->has_event("training_intelligence"_s));
}

// Der Stadtcontroller setzt die vier Trainingskennungen in vier
// VERSCHIEDENE Klangstellen um -- gleich klingen sie im Original nicht
// (andere Stosszahl, anderer Rahmenfarbwert, bei Charisma Ringmodulation).
void TestLocationEffectSounds::test_the_four_trainer_sounds_are_four_different_places() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    // UMGEZOGEN 2026-08-19: drei der vier zeigen jetzt auf ihre KOPFZEILE.
    // Seit die Rumpfdauer gemessen ist und der Renderer Register aus dem
    // Schleifenrumpf mitfuehrt, legt der Extraktor Kopf- und Folgezeile
    // zusammen -- der Klang samt seiner Wiederholungen sitzt danach am
    // Kopf. `twne` trug seine SID-Pokes schon immer in der Kopfzeile.
    Dictionary expected = dict(
        {{"training_attack_or_parry"_s, "twnc_l1080"_s},
         {"training_strength"_s, "twne_l1162"_s},
         {"training_dexterity"_s, "twnf_l1114"_s},
         {"training_charisma"_s, "twng_l1114"_s}});
    TypedArray<String> seen;
    for (Variant event_id : expected.keys()) {
        assert_eq(events->get_effect_id(event_id.to<String>()), to_string(expected[event_id]));
        assert_false(seen.has(to_string(expected[event_id])), "zwei Trainer teilen sich eine Zeile"_s);
        seen.append(to_string(expected[event_id]));
    }
    // Charisma ist die Stelle mit Ringmodulation (Steuerbyte 21).
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    // Der Klang sitzt seit dem Umzug an der Kopfzeile; die Rohzeile mit dem
    // Steuerbyte bleibt aber Z. 1115 -- dort steht das Ringmodulationsbit.
    assert_true(
        to_string(catalog->get_effect("twng_l1115"_s).get("raw_line"_s, ""_s)).contains("POKES+4,21"_s),
        "ueselguers Uebung laeuft mit Ringmodulation"_s);
}

// --- Bannbrecher an den Sonderorten ------------------------------------------

// Zwei Klangstellen, beide auf Zeile 3022 -- und trotzdem nicht dieselbe:
//
//   twnk/twnl 3022  Magierorden: die Fuellschleife davor deckt die ganze
//                   Karte ab, die Rampe folgt auf Z. 3024
//   twnq 3022       Schaedelfeste: die Fuellschleife arbeitet mit
//                   `H=5934+35*Y+X` um den Spieler herum und endet auf
//                   `NEXTJ,I` statt `NEXT`
//
// Gleiche Zeilennummer ist kein Beleg fuer denselben Klang. Genau deshalb
// tragen beide einen eigenen Ereignisnamen.
void TestLocationEffectSounds::test_the_bannbrecher_has_two_different_places() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    assert_eq(events->get_effect_id("magic_order_bannbrecher"_s), "twnk_l3022"_s);
    assert_eq(events->get_effect_id("skull_keep_bannbrecher"_s), "twnq_l3022"_s);
    assert_contains(
        events->get_event("magic_order_bannbrecher"_s).get("also_at"_s, Array()), "twnl Z.3022"_s,
        "der Schwarze Turm ist die geprüfte Kopie des Weissen Zirkels"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    assert_true(
        to_string(catalog->get_effect("twnq_l3021"_s).get("raw_line"_s, ""_s)).contains("NEXTJ,I"_s)
            || to_string(catalog->get_effect("twnq_l3022"_s).get("raw_line"_s, ""_s)).contains("NEXTJ,I"_s),
        "die Schaedelfeste schliesst zwei Schleifen auf einmal"_s);
}

// Welcher Klang faellt, entscheidet der ORT -- im Magierorden ist der
// Bannbrecher ohnehin der einzige ausloesbare Zauber.
void TestLocationEffectSounds::test_the_service_picks_the_sound_by_location() {
    assert_eq(SpellCastingService::bannbrecher_sound_event(BannbrecherEffectService::LOCATION_SKULL_KEEP), "skull_keep_bannbrecher"_s);
    assert_eq(SpellCastingService::bannbrecher_sound_event(BannbrecherEffectService::LOCATION_WHITE_CIRCLE), "magic_order_bannbrecher"_s);
    assert_eq(SpellCastingService::bannbrecher_sound_event(BannbrecherEffectService::LOCATION_BLACK_TOWER), "magic_order_bannbrecher"_s);
    // Ohne Ort kein Klang statt eines geratenen.
    assert_eq(SpellCastingService::bannbrecher_sound_event(""_s), ""_s);
}

// Der Fehlschlag ist STUMM: `twnk` Z. 3018 lautet
// `IFRND(TI)*20+1>CHTHENPRINT"GELINGT NICHT!":GOTO100` und fasst den SID nicht
// an -- anders als auf der Weltkarte, wo `twna` Z. 304 auch beim Misslingen
// klingt. Zwei Zauberzweige, zwei verschiedene Antworten; das eine darf nicht
// aus dem anderen geschlossen werden.
void TestLocationEffectSounds::test_a_failed_bannbrecher_stays_silent() {
    // Der Beleg liegt im Katalog: twnk Z. 3018 taucht dort GAR NICHT auf,
    // weil die Zeile keinen einzigen SID-Zugriff enthaelt --
    // `IFRND(TI)*20+1>CHTHENPRINT"GELINGT NICHT!":GOTO100`.
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    assert_false(catalog->has_effect("twnk_l3018"_s), "der Fehlschlag im Magierorden hat keine Klangstelle"_s);
    // Auf der Weltkarte ist es anders: dort klingt auch das Misslingen
    // (twna Z. 304). Das eine darf nicht aus dem anderen geschlossen werden.
    assert_true(catalog->has_effect("twna_l304"_s));
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    assert_true(events->has_event("world_spell_fails"_s));
    assert_false(events->has_event("magic_order_spell_fails"_s));
}

// Beide Sonderorte spielen den Klang ihres Ergebnisses.
void TestLocationEffectSounds::test_both_special_locations_play_their_result_sound() {
    for (String path : array_of<String>(
             {"res://scripts/magic_orders/magic_order_controller.gd"_s, "res://scripts/locations/skull_keep_controller.gd"_s})) {
        String source = FileAccess::get_file_as_string(path);
        assert_false(source.is_empty(), "Steuerung nicht lesbar: %s"_s % path);
        assert_true(
            source.contains("play_shared_event"_s) && source.contains("sound_event_id"_s), "%s spielt den Bannbrecherklang nicht"_s % path);
    }
}

static const ClassBinder<TestLocationEffectSounds> binder_TestLocationEffectSounds(
    "TestLocationEffectSounds", "res://tests/test_location_effect_sounds.gd", [](ClassInfo& c) {
        c.test("test_the_druid_heals_with_the_healers_sound", &TestLocationEffectSounds::test_the_druid_heals_with_the_healers_sound);
        c.test(
            "test_the_magic_receptivity_sound_and_flash_share_one_variable",
            &TestLocationEffectSounds::test_the_magic_receptivity_sound_and_flash_share_one_variable);
        c.test(
            "test_the_toll_is_its_own_line_with_the_step_registers",
            &TestLocationEffectSounds::test_the_toll_is_its_own_line_with_the_step_registers);
        c.test(
            "test_paying_the_toll_appends_an_effect_step_after_the_text",
            &TestLocationEffectSounds::test_paying_the_toll_appends_an_effect_step_after_the_text);
        c.test(
            "test_the_controllers_translate_the_effects_into_events",
            &TestLocationEffectSounds::test_the_controllers_translate_the_effects_into_events);
        c.test("test_all_three_events_produce_a_sound", &TestLocationEffectSounds::test_all_three_events_produce_a_sound);
        c.test("test_the_text_waits_for_the_sound_loop", &TestLocationEffectSounds::test_the_text_waits_for_the_sound_loop);
        c.test(
            "test_the_city_healer_sounds_before_the_sentence", &TestLocationEffectSounds::test_the_city_healer_sounds_before_the_sentence);
        c.test("test_a_refused_treatment_stays_silent", &TestLocationEffectSounds::test_a_refused_treatment_stays_silent);
        c.test(
            "test_the_trainer_sound_sits_between_the_two_text_blocks",
            &TestLocationEffectSounds::test_the_trainer_sound_sits_between_the_two_text_blocks);
        c.test(
            "test_the_trainers_without_a_second_block_sound_after_the_sentence",
            &TestLocationEffectSounds::test_the_trainers_without_a_second_block_sound_after_the_sentence);
        c.test("test_the_thinker_trains_in_silence", &TestLocationEffectSounds::test_the_thinker_trains_in_silence);
        c.test(
            "test_the_four_trainer_sounds_are_four_different_places",
            &TestLocationEffectSounds::test_the_four_trainer_sounds_are_four_different_places);
        c.test("test_the_bannbrecher_has_two_different_places", &TestLocationEffectSounds::test_the_bannbrecher_has_two_different_places);
        c.test("test_the_service_picks_the_sound_by_location", &TestLocationEffectSounds::test_the_service_picks_the_sound_by_location);
        c.test("test_a_failed_bannbrecher_stays_silent", &TestLocationEffectSounds::test_a_failed_bannbrecher_stays_silent);
        c.test(
            "test_both_special_locations_play_their_result_sound",
            &TestLocationEffectSounds::test_both_special_locations_play_their_result_sound);
    });

}  // namespace ddd
