// Uebersetzt aus tests/test_location_step_sound.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"

namespace ddd {

// Prueft, WANN der Schrittklang an einem Ort erklingt -- das Gegenstueck zu
// `test_world_step_sound.gd` fuer alles, was keine Weltkarte ist.
//
// Das Original hat denselben Klang in ZWOELF Treibern stehen, jedes Mal auf
// Zeile 6100:
//
//   6100 POKES+4,0:POKES+5,16:POKES+1,12:POKES+4,129:GOTO100
//
// Zwei Orte scheren aus und tragen ihn woanders -- beides nachgeprueft, nicht
// angenommen:
//
//   twnb Z. 202    Druidenhuette (mit `POKEJ,27` davor, dem Neuzeichnen)
//   twnn Z. 30010  Drachenlager (als Unterroutine, gerufen aus Z. 218)
//
// Beobachtet wird `effect_state.last_audio_id` am geteilten Controller. Die
// Wiedergabe ist im Editor gebremst, der Zustand wird aber gesetzt.
class TestLocationStepSound : public McpTestSuite {
    DDD_CLASS(TestLocationStepSound, McpTestSuite)
public:
    // Die Klangstelle, die alle Ortstreiber teilen.
    inline static const String LOCATION_STEP_EFFECT = "twnd_l6100"_s;
    // Das Drachenlager ruft dieselben Register aus einer Unterroutine.
    inline static const String DRAGON_LAIR_STEP_EFFECT = "twnn_l30010"_s;

    String suite_name() override;
    Ref<OriginalAudioController> _audio();
    Ref<OriginalAudioController> _arm();
    void test_the_location_step_is_its_own_line_with_the_same_registers();
    void test_twelve_drivers_share_the_line();
    void test_the_dragon_lair_has_its_own_event_with_the_same_registers();
    void test_both_events_actually_produce_a_sound();
    void test_the_shared_shortcut_reaches_the_autoload();
    void test_every_location_controller_triggers_a_step_sound();
};

String TestLocationStepSound::suite_name() {
    return "location_step_sound"_s;
}

Ref<OriginalAudioController> TestLocationStepSound::_audio() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    return audio;
}

// Setzt den beobachteten Zustand zurueck, damit ein Rest aus einem frueheren
// Test nicht als Treffer durchgeht.
//
// Und laedt die Zuordnung neu. Das ist KEINE Vorsichtsmassnahme, sondern eine
// Umgebungsnotwendigkeit: das Autoload liest seine Kataloge einmal in
// `_ready()`, und im Editor heisst das "beim Start des Editors". Eine seit
// gestern offene Editorsitzung haelt deshalb den Stand von gestern -- gemessen
// am 2026-08-10: 67 statt 152 Ereignisse, und `location_step` fehlte darin
// noch. Im laufenden Spiel gibt es das Problem nicht, dort aendert sich die
// Datei zur Laufzeit nicht.
//
// Verwandt mit der bekannten Falle "reimport repariert eine veraltete KLASSE,
// kein veraltetes OBJEKT" -- hier ist es nicht einmal das Objekt, sondern
// seine geladenen Daten.
Ref<OriginalAudioController> TestLocationStepSound::_arm() {
    Ref<OriginalAudioController> audio = _audio();
    audio->event_catalog->load_from_file();
    audio->effect_state->last_audio_id = ""_s;
    return audio;
}

// --- Die Zuordnung selbst ----------------------------------------------------

// Der Ortsschritt und der Weltkartenschritt zu Fuss sind DERSELBE Klang, aber
// NICHT dieselbe Zeile: `twna` Z. 584 raeumt mit `SYS6041` auf, `twnd`
// Z. 6100 nullt stattdessen selbst das Steuerbyte. Wer das eine fuer das
// andere einsetzt, hoert keinen Unterschied -- und traegt trotzdem eine
// falsche Belegzeile im Code.
void TestLocationStepSound::test_the_location_step_is_its_own_line_with_the_same_registers() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file(), events->last_error);
    assert_eq(events->get_effect_id("location_step"_s), LOCATION_STEP_EFFECT);
    assert_eq(events->get_source_line("location_step"_s), "twnd Z. 6100"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String location_line = to_string(catalog->get_effect(LOCATION_STEP_EFFECT).get("raw_line"_s, ""_s));
    String world_line = to_string(catalog->get_effect("twna_l584"_s).get("raw_line"_s, ""_s));
    for (String registers : array_of<String>({"POKES+5,16"_s, "POKES+1,12"_s, "POKES+4,129"_s})) {
        assert_true(location_line.contains(registers), "dem Ortsschritt fehlt %s: %s"_s % array({registers, location_line}));
        assert_true(world_line.contains(registers), "dem Weltkartenschritt fehlt %s"_s % registers);
    }
    assert_false(location_line.contains("SYS6041"_s), "Z. 6100 nullt das Steuerbyte selbst, statt SYS6041 zu rufen"_s);
    assert_true(world_line.contains("SYS6041"_s));
}

// Zwoelf Treiber teilen sich die Zeile. Faellt einer aus der Liste, ist
// entweder eine Kopie uebersehen worden oder ein Ort hat seinen eigenen
// Klang -- beides muss auffallen.
void TestLocationStepSound::test_twelve_drivers_share_the_line() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    Array also_at = events->get_event("location_step"_s).get("also_at"_s, Array()).to<Array>();
    assert_eq(also_at.size(), 12, "zwoelf Kopien erwartet (elf mal Z. 6100 plus twnb Z. 202), sind %d"_s % also_at.size());
    assert_contains(also_at, "twnb Z.202"_s, "die Druidenhuette traegt ihn auf Z. 202"_s);
    for (String driver : array_of<String>({"twnc"_s, "twne"_s, "twnk"_s, "twnl"_s, "twno"_s, "twnq"_s})) {
        assert_contains(also_at, "%s Z.6100"_s % driver, "%s fehlt in der Kopienliste"_s % driver);
    }
}

// Das Drachenlager hat einen EIGENEN Ereignisnamen, obwohl der Klang
// derselbe ist: seine Zeile ist eine Unterroutine (Z. 30010), gerufen aus
// der gemeinsamen Bewegungszeile 218. Ein Ortstreiber, der aus der Reihe
// faellt, bekommt einen eigenen Namen -- keine stille Zweitverwendung.
void TestLocationStepSound::test_the_dragon_lair_has_its_own_event_with_the_same_registers() {
    Ref<SoundEffectEventCatalog> events = make<SoundEffectEventCatalog>();
    assert_true(events->load_from_file());
    assert_eq(events->get_effect_id("dragon_lair_step"_s), DRAGON_LAIR_STEP_EFFECT);
    assert_eq(events->get_source_line("dragon_lair_step"_s), "twnn Z. 218"_s);
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file());
    String line = to_string(catalog->get_effect(DRAGON_LAIR_STEP_EFFECT).get("raw_line"_s, ""_s));
    assert_true(line.contains("POKES+5,16"_s) && line.contains("POKES+1,12"_s), "dieselben Register wie ueberall: %s"_s % line);
    assert_true(line.contains("RETURN"_s), "es ist eine Unterroutine"_s);
}

// --- Der Klang im Spiel ------------------------------------------------------

// Beide Ereignisse muessen ueberhaupt klingen. Ein Ereignisname, der auf eine
// stumme Klangstelle zeigt, faellt sonst nirgends auf -- der rote Faden
// dieses Kapitels.
void TestLocationStepSound::test_both_events_actually_produce_a_sound() {
    Ref<OriginalAudioController> audio = _arm();
    assert_true(audio->play_event("location_step"_s), "Ortsschritt bleibt stumm: %s"_s % audio->last_warning);
    assert_eq(audio->effect_state->last_audio_id, LOCATION_STEP_EFFECT);
    audio->effect_state->last_audio_id = ""_s;
    assert_true(audio->play_event("dragon_lair_step"_s), "Drachenlagerschritt bleibt stumm: %s"_s % audio->last_warning);
    assert_eq(audio->effect_state->last_audio_id, DRAGON_LAIR_STEP_EFFECT);
}

// Die Bequemlichkeitsmethode, ueber die alle sieben Ortssteuerungen gehen.
// Ohne sie stuenden `find_shared()`, die null-Pruefung und `play_event()` in
// jeder von ihnen noch einmal.
void TestLocationStepSound::test_the_shared_shortcut_reaches_the_autoload() {
    Ref<OriginalAudioController> audio = _arm();
    assert_true(OriginalAudioController::play_shared_event("location_step"_s));
    assert_eq(audio->effect_state->last_audio_id, LOCATION_STEP_EFFECT);
    // Ein unbekanntes Ereignis ist kein Absturz, sondern Stille.
    assert_false(OriginalAudioController::play_shared_event("gibtesnicht"_s));
}

// --- Wer ruft ihn ------------------------------------------------------------

// Der Klang haengt am ausgefuehrten Schritt, und zwar in JEDER Ortssteuerung.
// Dieser Test liest den Quelltext, statt sieben Szenen zu starten: er haelt
// fest, DASS die Stelle verdrahtet ist. Wann genau sie feuert, steht in den
// Tests der jeweiligen Steuerung.
//
// Warum ueberhaupt so grob: ein stummer Pfad meldet sich nicht von selbst.
// Faellt beim naechsten Umbau einer Steuerung der Aufruf heraus, verschwindet
// der Klang, ohne dass irgendein anderer Test etwas merkt.
void TestLocationStepSound::test_every_location_controller_triggers_a_step_sound() {
    Dictionary expected = dict(
        {{"res://scripts/cities/city_controller.gd"_s, "location_step"_s},
         {"res://scripts/magic_orders/magic_order_controller.gd"_s, "location_step"_s},
         {"res://scripts/locations/skull_keep_controller.gd"_s, "location_step"_s},
         {"res://scripts/locations/druid_cottage_controller.gd"_s, "location_step"_s},
         {"res://scripts/fire_castle/fire_castle_controller.gd"_s, "location_step"_s},
         {"res://scripts/dragon_lair/dragon_lair_controller.gd"_s, "dragon_lair_step"_s}});
    for (Variant path : expected.keys()) {
        String source = FileAccess::get_file_as_string(path.to<String>());
        assert_false(source.is_empty(), "Steuerung nicht lesbar: %s"_s % path);
        assert_true(source.contains("\"%s\""_s % to_string(expected[path])), "%s loest keinen Schrittklang aus"_s % path);
    }
}

static const ClassBinder<TestLocationStepSound> binder_TestLocationStepSound(
    "TestLocationStepSound", "res://tests/test_location_step_sound.gd", [](ClassInfo& c) {
        c.test(
            "test_the_location_step_is_its_own_line_with_the_same_registers",
            &TestLocationStepSound::test_the_location_step_is_its_own_line_with_the_same_registers);
        c.test("test_twelve_drivers_share_the_line", &TestLocationStepSound::test_twelve_drivers_share_the_line);
        c.test(
            "test_the_dragon_lair_has_its_own_event_with_the_same_registers",
            &TestLocationStepSound::test_the_dragon_lair_has_its_own_event_with_the_same_registers);
        c.test("test_both_events_actually_produce_a_sound", &TestLocationStepSound::test_both_events_actually_produce_a_sound);
        c.test("test_the_shared_shortcut_reaches_the_autoload", &TestLocationStepSound::test_the_shared_shortcut_reaches_the_autoload);
        c.test(
            "test_every_location_controller_triggers_a_step_sound",
            &TestLocationStepSound::test_every_location_controller_triggers_a_step_sound);
    });

}  // namespace ddd
