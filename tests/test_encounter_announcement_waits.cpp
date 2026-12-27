// Uebersetzt aus tests/test_encounter_announcement_waits.gd
#include "tests/suite.h"

#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"
#include "game/map/world_map_view.h"

namespace ddd {

// Abweichung Nr. 292 — **die Ansage steht auf der Weltkarte, und danach
// wird gewartet.**
//
// Am Gerät gemeldet (2026-09-09): *„zwischen gegner zieht auf spielfigur
// und kampf beginnt steht keine wartezeit. das geht zu schnell. ich sehe
// nie den gegnerzug auf die spielfigur."*
//
// Das Original braucht zwei ganze Zeilen, bevor der Kampfbildschirm
// aufgebaut wird:
//
// ```
//  9 Z=0:SYS5681:PRINT"{05}@{C7}{9D}";:IFPEEK(892)>31GOTO57
// 57 PRINT"{9D}  {13}{99}":SYS5681:K=PEEK(892)-32:PRINTM$(K)"{13}":
//    SYS5681:PRINT"GREIFT AN!{13}":SYS5681
// 58 SYS6041:…:FORI=5TO80:POKES+1,I:POKES+8,90-I:NEXT:…:Q=3:SYS4229:…
// ```
//
// Z. 57 druckt die Ansage, **während der Kartenausschnitt noch die
// Weltkarte zeigt** — mit dem Gegner auf dem Spielerfeld. Erst `SYS4229` am
// Ende von Z. 58 baut das Kampffeld auf, und davor läuft die Sirenenschleife
// über 76 Durchläufe.
//
// Am laufenden Port gemessen (vor dem Bau): „SEESCHLANGE / GREIFT AN!" stand
// nach **einem Frame** im Puffer, und `get_tree().current_scene` war da
// bereits `null`. Sichtbar war davon nichts.
class TestEncounterAnnouncementWaits : public McpTestSuite {
    DDD_CLASS(TestEncounterAnnouncementWaits, McpTestSuite)
public:
    String suite_name() override;
    void test_the_wait_is_the_length_of_the_encounter_sound();
    void test_the_wait_is_long_enough_to_be_seen();
    void test_the_transition_announces_then_waits();
    void test_the_combat_screen_does_not_repeat_the_sound();
};

String TestEncounterAnnouncementWaits::suite_name() {
    return "encounter_announcement_waits"_s;
}

// Die Wartezeit ist kein Näherungswert: sie ist die Dauer der
// Sirenenschleife aus Z. 58, und die rechnet `SidEffectRenderer` aus den am
// Original gemessenen Anweisungszeiten aus. Dieses Prüfmaß hält beide
// Zahlen zusammen — verschiebt sich die Klangdauer, fällt es auf.
void TestEncounterAnnouncementWaits::test_the_wait_is_the_length_of_the_encounter_sound() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(), "Klangkatalog nicht lesbar"_s);
    Dictionary effect = catalog->get_effect("twna_l58"_s);
    assert_false(effect.is_empty(), "twna_l58 fehlt im Katalog"_s);
    if (effect.is_empty()) {
        return;
    }
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    Ref<SidEffectRenderResult> result = renderer->render(effect);
    assert_true(
        absf(result->sweep_seconds - WorldMapView::ENCOUNTER_ANNOUNCE_SECONDS) < 0.01,
        "die Wartezeit (%s s) muss die Schleifendauer aus Z. 58 sein (%s s)"_s
            % array({WorldMapView::ENCOUNTER_ANNOUNCE_SECONDS, result->sweep_seconds}));
}

// Fast eine Sekunde — lang genug, dass der Gegnerzug auf die Spielfigur
// überhaupt zu sehen ist. Ein Wert nahe null wäre der alte Zustand.
void TestEncounterAnnouncementWaits::test_the_wait_is_long_enough_to_be_seen() {
    assert_true(WorldMapView::ENCOUNTER_ANNOUNCE_SECONDS > 0.5, "unter einer halben Sekunde sieht man den Zug nicht"_s);
    assert_true(WorldMapView::ENCOUNTER_ANNOUNCE_SECONDS < 2.0, "und laenger als der Klang darf sie auch nicht sein"_s);
}

// Der Übergang muss die Wartezeit auch wirklich benutzen — und den Klang
// dort spielen, wo Z. 58 ihn spielt.
void TestEncounterAnnouncementWaits::test_the_transition_announces_then_waits() {
    String source = FileAccess::get_file_as_string("res://scripts/map/world_map_view.gd"_s);
    Int start = source.find("func _begin_encounter_transition"_s);
    assert_true(start >= 0, "_begin_encounter_transition() fehlt"_s);
    if (start < 0) {
        return;
    }
    Int body_end = source.find("\n## Die Wartezeit zwischen Ansage"_s, start);
    String body = source.substr(start, maxi(body_end - start, 0));
    Int announce = body.find("_update_status_ingame_screen()"_s);
    Int sound = body.find("_play_sound_events([ENCOUNTER_SOUND_EVENT])"_s);
    Int wait = body.find("await _wait_encounter_announcement()"_s);
    Int switch_ = body.find("_perform_scene_transition("_s);
    assert_true(announce >= 0, "Z. 57: die Ansage gehoert auf die Weltkarte"_s);
    assert_true(sound > announce, "Z. 58: der Klang folgt der Ansage"_s);
    assert_true(wait > sound, "und die Wartezeit ist der Klang"_s);
    assert_true(switch_ > wait, "erst danach SYS4229 -- der Kampfbildschirm"_s);
    // Die Eingabesperre kommt aus `begin_encounter()` -- `try_move()` meldet
    // dann `encounter_in_progress`. Ein zusaetzliches `_is_transitioning`
    // waere dieselbe Sperre unter anderem Namen und hat in der 86. Sitzung
    // genau eine Suite gekippt, die auf diese Kennung prueft.
    assert_false(body.contains("_is_transitioning = true"_s), "die Sperre kommt aus begin_encounter(), nicht aus einem zweiten Merker"_s);
}

// Und der Kampfbildschirm darf den Klang dann nicht ein zweites Mal
// spielen — wohl aber ein Kampf, der gar nicht von der Weltkarte kommt.
void TestEncounterAnnouncementWaits::test_the_combat_screen_does_not_repeat_the_sound() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_field_controller.gd"_s);
    assert_true(
        source.contains("_encounter_sound_already_played()"_s), "der Kampf muss fragen, ob die Weltkarte den Klang schon gespielt hat"_s);
    assert_false(
        source.contains("start_events: Array[String] = [\"world_combat_encounter_starts\"]"_s),
        "der Klang darf nicht mehr unbedingt im Kampfbildschirm stehen"_s);
}

static const ClassBinder<TestEncounterAnnouncementWaits> binder_TestEncounterAnnouncementWaits(
    "TestEncounterAnnouncementWaits", "res://tests/test_encounter_announcement_waits.gd", [](ClassInfo& c) {
        c.test(
            "test_the_wait_is_the_length_of_the_encounter_sound",
            &TestEncounterAnnouncementWaits::test_the_wait_is_the_length_of_the_encounter_sound);
        c.test("test_the_wait_is_long_enough_to_be_seen", &TestEncounterAnnouncementWaits::test_the_wait_is_long_enough_to_be_seen);
        c.test("test_the_transition_announces_then_waits", &TestEncounterAnnouncementWaits::test_the_transition_announces_then_waits);
        c.test(
            "test_the_combat_screen_does_not_repeat_the_sound",
            &TestEncounterAnnouncementWaits::test_the_combat_screen_does_not_repeat_the_sound);
    });

}  // namespace ddd
