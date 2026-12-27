// Uebersetzt aus tests/test_sound_effect_event_mapping.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_state.h"
#include "game/dungeon3d/dungeon_trap_data.h"
#include "game/dungeon3d/dungeon_trap_result.h"
#include "game/map/world_tile_types.h"
#include "game/ui/c64_palette.h"
#include "game/world/travel_state.h"
#include "game/world/world_catapult_result.h"
#include "game/world/world_catapult_service.h"
#include "game/world/world_lava_result.h"
#include "game/world/world_lava_service.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft die Zuordnung Spielereignis -> Klangstelle (Stufe A4, siehe
// docs/sound_effect_event_mapping_analysis.md) und ihre Anbindung an den
// Weltkarten-Kampf.
//
// Der Kern jedes Tests ist derselbe: ein Ereignisname darf nur gelten, wenn
// die Originalzeile dahintersteht. Deshalb prueft die Suite nicht nur, DASS
// ein Ereignis eine Klangstelle hat, sondern dass es die Zeile ist, in der
// das Original die zugehoerige Meldung druckt.
class TestSoundEffectEventMapping : public McpTestSuite {
    DDD_CLASS(TestSoundEffectEventMapping, McpTestSuite)
public:
    inline static const String MAPPING_PATH = "res://data/audio/sound_effect_events.json"_s;
    // Die drei zentralen Kampfunterroutinen der Weltkarte.
    inline static const String HIT_SUBROUTINE = "twna_l590"_s;    // Rauschen hoch
    inline static const String MAGIC_SUBROUTINE = "twna_l591"_s;  // Dreieck mit Ringmodulation
    inline static const String LOW_SUBROUTINE = "twna_l592"_s;    // Rauschen tief
    // --- Anbindung an die Dungeonfallen ------------------------------------------

    // Die Fallentabelle des Originals (twnm/twnp Z. 5200-5292), Zweig fuer Zweig:
    // Fallentyp -> Ereignisname, Bildschirmfarbe, Belegzeile.
    //
    // Die Farbe steht hier bewusst als Zahl und nicht als Konstantenname: sie ist
    // der Wert, den `POKE53281` im Original schreibt, und genau daran soll dieser
    // Test scheitern, wenn jemand sie verstellt.
    static const TypedArray<Array>& TRAP_BRANCHES();
    // --- Die Messung ueber ALLE Ereignisse ---------------------------------------

    // Ereignisse, die bewusst keine Tonhoehe haben -- NAMENTLICH, mit Grund.
    //
    // Warum diese Liste ueberhaupt existiert: ein fehlender Klang erzeugt keine
    // Fehlermeldung. 36 Ereignisse klangen monatelang bei 0 Hz, gegen den
    // Quelltext unauffaellig und gegen alle Tests gruen; sichtbar wurde es erst
    // durch eine Messung ueber alle Ereignisse. Genau die steht deshalb jetzt
    // hier -- nicht als Werkzeug, das jemand von Hand aufrufen muesste.
    //
    // Wer eine Zeile streicht, hat einen Klang repariert. Wer eine hinzufuegt,
    // schuldet den Grund daneben.
    static const Dictionary& EVENTS_WITHOUT_A_PITCH();
    // --- Hat jedes Ereignis einen Aufrufer? ---------------------------------------

    // Ereignisse, die im Spielcode NIEMAND ausloest -- und warum.
    //
    // **Die Liste ist am 2026-08-10 leer geworden**: jedes der 152 Ereignisse
    // hat einen Aufrufer. Zuletzt gestrichen wurden
    // `world_combat_player_poisoned` (Sumpfgas im Kampf, twna Z. 71 -> 271-274,
    // siehe docs/combat_swamp_gas_analysis.md) und `world_takeoff` (Flug auf der
    // Feuerechse, twna Z. 22 -> 43-56, siehe docs/world_flight_analysis.md).
    //
    // Sie bleibt trotzdem stehen: der Test meldet auch den umgekehrten Fall --
    // ein Ereignis, dessen Aufrufer wieder verschwindet, faellt sofort auf.
    static const Dictionary& EVENTS_WITHOUT_A_CALLER();

    String suite_name() override;
    Ref<SoundEffectEventCatalog> _catalog();
    Dictionary _event(Ref<SoundEffectEventCatalog> catalog, String event_id);
    void test_mapping_exists_and_covers_the_world_map_completely();
    void test_sites_without_an_event_carry_their_reason();
    void test_mirrored_dungeon_lines_are_verified_not_assumed();
    void test_every_event_carries_driver_line_and_raw_source();
    void test_player_miss_maps_to_the_high_noise_subroutine();
    void test_enemy_parry_maps_to_the_ring_modulated_subroutine();
    void test_player_hit_maps_to_the_low_noise_subroutine();
    void test_step_sound_is_bound_to_the_travel_mode();
    void test_on_gosub_lists_are_counted_for_every_target();
    void test_spell_sounds_follow_the_jump_table();
    void test_one_effect_serves_many_events();
    void test_controller_resolves_an_event_to_a_playable_effect();
    void test_unmapped_event_is_reported_not_fatal();
    void test_combat_result_carries_the_sound_event_next_to_the_message();
    void test_combat_state_starts_with_an_empty_enemy_sound_list();
    void test_shared_controller_is_reachable_under_the_autoload_name();
    void test_editor_run_stays_silent_but_still_renders();
    void test_step_sound_variant_follows_the_travel_mode();
    void test_variant_index_out_of_range_returns_nothing();
    void test_controller_plays_a_variant_by_index();
    void test_every_trap_branch_has_a_mapped_sound();
    void test_trap_branches_point_at_their_original_line();
    void test_astral_drain_alternates_between_two_subroutines();
    void test_evaded_trap_sounds_only_the_evasion();
    void test_explosion_flash_travels_inside_the_effect();
    void test_trap_sound_and_flash_are_not_parallel_lists();
    void test_trap_result_carries_its_sound_next_to_the_message();
    void test_world_turn_events_are_all_mapped();
    void test_poison_acquisition_uses_a_different_subroutine_than_poison_damage();
    void test_turn_result_carries_the_sound_next_to_the_damage();
    void test_swamp_gas_poisoning_carries_the_ring_modulated_sound();
    void test_swamp_gas_is_silent_when_the_dexterity_check_holds();
    void test_lava_sounds_even_when_the_step_is_fatal();
    void test_catapult_launch_and_impact_are_two_moments();
    void test_healer_treatment_is_rendered_as_one_sound_over_three_lines();
    void test_every_named_event_renders_with_a_pitch();
    String _executable_code();
    PackedStringArray _gd_files(String root);
    void test_every_named_event_has_a_caller();
};

String TestSoundEffectEventMapping::suite_name() {
    return "sound_effect_event_mapping"_s;
}

Ref<SoundEffectEventCatalog> TestSoundEffectEventMapping::_catalog() {
    Ref<SoundEffectEventCatalog> catalog = make<SoundEffectEventCatalog>();
    assert_true(catalog->load_from_file(MAPPING_PATH), "Ereigniszuordnung laedt nicht: %s"_s % catalog->last_error);
    return catalog;
}

Dictionary TestSoundEffectEventMapping::_event(Ref<SoundEffectEventCatalog> catalog, String event_id) {
    assert_true(catalog->has_event(event_id), "Ereignis fehlt: %s"_s % event_id);
    return catalog->get_event(event_id);
}

// --- Die Zuordnungsdatei -----------------------------------------------------

void TestSoundEffectEventMapping::test_mapping_exists_and_covers_the_world_map_completely() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary metadata = catalog->get_metadata();
    Dictionary counts = metadata.get("counts"_s, Dictionary()).to<Dictionary>();
    assert_gt(catalog->get_event_count(), 50, "zu wenige benannte Ereignisse"_s);
    // Fuer diese Treiber wird Vollstaendigkeit BEHAUPTET. Bleibt dort je eine
    // Stelle uebrig, ist eine Klangzeile unbenannt -- genau die Luecke, die A4
    // schliessen soll.
    for (String driver : array_of<String>({"twna"_s, "twnm"_s, "twnp"_s})) {
        assert_contains(metadata.get("covered_drivers"_s, Array()), driver);
    }
    assert_eq(
        to_int(counts.get("uncovered_in_covered_drivers"_s, -1)), 0,
        "jede klangausloesende Zeile eines gedeckten Treibers braucht einen Namen"_s);
    // Seit 2026-08-10 ist das ALLE: jede der 291 Ausloeserstellen des Spiels
    // ist entweder ein benanntes Ereignis, eine geprueft gespiegelte Kopie
    // oder mit Begruendung als Nicht-Ereignis abgelegt.
    assert_eq(to_int(counts.get("uncovered_sites"_s, -1)), 0, "es darf keine unbenannte Ausloeserstelle mehr geben"_s);
    //
    // Die drei Toepfe sind ueberschneidungsfrei; `mirrored_sites` gehoert
    // NICHT dazu, die Zahl liegt quer darueber (auch ein Nicht-Ereignis kann
    // eine geprueft gespiegelte Kopie sein).
    assert_eq(
        to_int(counts.get("events"_s, 0)) + to_int(counts.get("copied_sites"_s, 0)) + to_int(counts.get("non_event_sites"_s, 0)),
        to_int(counts.get("trigger_sites"_s, -1)), "Ereignisse + Kopien + Nicht-Ereignisse muessen alle Stellen ergeben"_s);
}

// Eine Auslöserstelle ohne Ereignisnamen ist nicht automatisch offene Arbeit:
// manche sind die Fortsetzung der Zeile davor (Rampe, Loslassen des Gates),
// manche erreicht das Programm nie, manche spielen EINEN TON einer Notenfolge
// (Musik ist kein Spielereignis), und manche sind ein weiteres Bild einer
// Bewegungsfolge. Alle vier sind Behauptungen und tragen deshalb eine
// Begruendung; sonst waere „vollstaendig" nur eine Frage der Buchfuehrung.
void TestSoundEffectEventMapping::test_sites_without_an_event_carry_their_reason() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Array non_events = catalog->get_metadata().get("non_event_sites"_s, Array()).to<Array>();
    assert_gt(non_events.size(), 0, "die Liste darf nicht leer sein"_s);
    for (Variant entry : non_events) {
        Dictionary site = entry.to<Dictionary>();
        assert_contains(array({"continuation"_s, "unreachable"_s, "melody"_s, "animation"_s}), to_string(site.get("kind"_s, ""_s)));
        assert_gt(
            to_string(site.get("reason"_s, ""_s)).length(), 20,
            "%s Z.%d ohne Begruendung"_s % array({site.get("driver"_s, "?"_s), to_int(site.get("line"_s, 0))}));
    }
}

// Die beiden Ego-Dungeons teilen sich ihren Maschinenraum. Das Werkzeug
// uebernimmt einen Namen nur dann in den Spiegeltreiber, wenn die Zeile dort
// ZEICHEN FUER ZEICHEN gleich ist -- geprueft, nicht behauptet. Weicht eine
// ab, landet sie in `mirror_rejected` und bleibt Arbeit.
void TestSoundEffectEventMapping::test_mirrored_dungeon_lines_are_verified_not_assumed() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary metadata = catalog->get_metadata();
    Dictionary counts = metadata.get("counts"_s, Dictionary()).to<Dictionary>();
    assert_gt(to_int(counts.get("mirrored_sites"_s, 0)), 60, "die Treiberfamilien teilen sich den grossen Teil ihrer Klangzeilen"_s);
    // Eine zurueckgewiesene Zeile ist kein Fehler, sondern der Beweis, dass
    // die Pruefung arbeitet: twnj Z. 6100 legt die Stimme anders still als
    // twnd Z. 6100 und ist deshalb KEINE Kopie. Sie darf danach nur nicht
    // unbenannt liegenbleiben -- dafuer steht sie als Urteil im
    // `also_at` von `location_step`.
    Array rejected = metadata.get("mirror_rejected"_s, Array()).to<Array>();
    assert_contains(rejected, "twnj Z.6100"_s);
    Dictionary step = _event(catalog, "location_step"_s);
    assert_contains(step.get("also_at"_s, Array()), "twnj Z.6100"_s);
    assert_contains(step.get("also_at"_s, Array()), "twnb Z.202"_s);
    // Gegenprobe am Einzelfall: die Gruft des Vampirgrafen gibt es nur in
    // twnp, deshalb traegt sie einen eigenen Namen statt `dungeon_`.
    Dictionary crypt = _event(catalog, "kroloc_count_absorbs_magic"_s);
    assert_eq(to_string(crypt.get("driver"_s, ""_s)), "twnp"_s);
    assert_eq(crypt.get("also_at"_s, Array()).to<Array>().size(), 0, "die Grafenkampfschleife steht nur in einem Treiber"_s);
    // Und der gemeinsame Teil traegt die Zweitfundstelle sichtbar mit.
    Dictionary shared = _event(catalog, "dungeon_step"_s);
    assert_contains(shared.get("also_at"_s, Array()), "twnp Z.220"_s);
}

// Jeder Eintrag muss seinen Beleg mitbringen. Ein Ereignisname ohne
// Originalzeile waere genau die Erfindung, die A4 vermeiden soll.
void TestSoundEffectEventMapping::test_every_event_carries_driver_line_and_raw_source() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    for (String event_id : catalog->get_event_ids()) {
        Dictionary event = catalog->get_event(event_id);
        assert_true(to_string(event.get("driver"_s, ""_s)).begins_with("twn"_s), "Treiber fehlt: %s"_s % event_id);
        assert_true(to_int(event.get("line"_s, 0)) > 0, "Zeilennummer fehlt: %s"_s % event_id);
        assert_true(!to_string(event.get("raw_line"_s, ""_s)).is_empty(), "Originalzeile fehlt: %s"_s % event_id);
        assert_true(!to_string(event.get("evidence"_s, ""_s)).is_empty(), "Begruendung fehlt: %s"_s % event_id);
        assert_gt(catalog->get_effect_ids(event_id).size(), 0, "keine Klangstelle: %s"_s % event_id);
    }
}

// --- Die belegten Einzelzuordnungen ------------------------------------------

// twna Z. 126: PRINT"VERFEHLT!";:GOSUB590 -- der Fehlschlag klingt wie der
// Treffer NICHT, sondern benutzt das hohe Rauschen.
void TestSoundEffectEventMapping::test_player_miss_maps_to_the_high_noise_subroutine() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary event = _event(catalog, "world_combat_player_miss"_s);
    assert_eq(to_int(event["line"_s]), 126);
    assert_eq(catalog->get_effect_id("world_combat_player_miss"_s), HIT_SUBROUTINE);
    assert_contains(event["print_texts"_s], "VERFEHLT!"_s);
}

// twna Z. 131: GOSUB591:...PRINT"HAT PARIERT." -- die Parade ist der
// ringmodulierte Klang, nicht das Rauschen.
void TestSoundEffectEventMapping::test_enemy_parry_maps_to_the_ring_modulated_subroutine() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary event = _event(catalog, "world_combat_enemy_parries"_s);
    assert_eq(to_int(event["line"_s]), 131);
    assert_eq(catalog->get_effect_id("world_combat_enemy_parries"_s), MAGIC_SUBROUTINE);
    assert_contains(event["print_texts"_s], "HAT PARIERT."_s);
}

// twna Z. 133: der Treffer benutzt das TIEFE Rauschen (GOSUB592).
void TestSoundEffectEventMapping::test_player_hit_maps_to_the_low_noise_subroutine() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary event = _event(catalog, "world_combat_player_hits"_s);
    assert_eq(to_int(event["line"_s]), 133);
    assert_eq(catalog->get_effect_id("world_combat_player_hits"_s), LOW_SUBROUTINE);
}

// Der Schrittklang haengt am Reisemodus, nicht am Gelaende:
// twna Z. 582 ONPEEK(49157)GOSUB584,585,585,586,584.
void TestSoundEffectEventMapping::test_step_sound_is_bound_to_the_travel_mode() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary event = _event(catalog, "world_step"_s);
    assert_eq(to_int(event["line"_s]), 582);
    assert_true(
        to_string(event["raw_line"_s]).contains("ONPEEK(49157)GOSUB584,585,585,586,584"_s),
        "die Sprungliste muss als Beleg mitgefuehrt werden"_s);
    // Alle drei Ziele der Liste, nicht nur das erste.
    Array effect_ids = Array(catalog->get_effect_ids("world_step"_s));
    assert_contains(effect_ids, "twna_l584"_s);
    assert_contains(effect_ids, "twna_l585"_s);
    assert_contains(effect_ids, "twna_l586"_s);
}

// `ON X GOSUB a,b,c` ruft je nach X eine von mehreren Zeilen. Ein Muster, das
// nur die erste zaehlt, laesst zwei der drei Schrittklaenge auf
// caller_count 0 stehen -- sie saehen dann aus wie toter Code.
void TestSoundEffectEventMapping::test_on_gosub_lists_are_counted_for_every_target() {
    Ref<OriginalSoundEffectCatalog> effects = make<OriginalSoundEffectCatalog>();
    assert_true(effects->load_from_file());
    assert_eq(
        to_int(effects->get_effect("twna_l585"_s).get("caller_count"_s, -1)), 2, "twna Z. 585 steht zweimal in der Liste von Z. 582"_s);
    assert_eq(to_int(effects->get_effect("twna_l586"_s).get("caller_count"_s, -1)), 1);
    assert_eq(to_int(effects->get_effect("twna_l584"_s).get("caller_count"_s, -1)), 4, "zweimal aus Z. 582, dazu Z. 90 und Z. 215"_s);
}

// Die Zauberklaenge haengen an den Sprungtabellen twna Z. 300/301. Die
// Gegenprobe laeuft ueber die Astralkosten der Sprungziele -- deshalb steht
// der Zaubername im Ereignisnamen, nicht die Zeilennummer.
void TestSoundEffectEventMapping::test_spell_sounds_follow_the_jump_table() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    assert_eq(to_int(_event(catalog, "world_spell_gewandtheit"_s)["line"_s]), 345);
    assert_eq(to_int(_event(catalog, "world_spell_gift_neutral"_s)["line"_s]), 309);
    assert_eq(to_int(_event(catalog, "world_spell_totenbann"_s)["line"_s]), 329);
    assert_eq(to_int(_event(catalog, "world_spell_mag_bombe"_s)["line"_s]), 381);
}

// Dieselbe Klangstelle bedient viele Ereignisse -- das ist der Grund, warum
// die Rueckrichtung eine Liste ist und der Spielcode nie mit effect_ids
// arbeiten sollte.
void TestSoundEffectEventMapping::test_one_effect_serves_many_events() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary by_effect = catalog->get_metadata().get("events_by_effect"_s, Dictionary()).to<Dictionary>();
    assert_gt(by_effect.get(MAGIC_SUBROUTINE, Array()).to<Array>().size(), 3, "twna Z. 591 traegt mehrere Ereignisse"_s);
}

// --- Anbindung an den Controller ---------------------------------------------

void TestSoundEffectEventMapping::test_controller_resolves_an_event_to_a_playable_effect() {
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
    assert_gt(controller->event_catalog->get_event_count(), 50);
    assert_true(controller->play_event("world_combat_enemy_parries"_s), "Ereignis muss abspielbar sein: %s"_s % controller->last_warning);
    assert_eq(controller->effect_state->last_audio_id, MAGIC_SUBROUTINE);
    controller->queue_free();
}

// Eine nicht zugeordnete Stelle ist kein Absturz, sondern eine benannte
// Luecke -- 228 Ausloeserstellen ausserhalb der Weltkarte sind noch offen.
void TestSoundEffectEventMapping::test_unmapped_event_is_reported_not_fatal() {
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
    assert_false(controller->play_event("gibt_es_nicht"_s));
    assert_true(controller->last_warning.contains("gibt_es_nicht"_s));
    assert_false(controller->play_event(""_s), "leere Kennung ist stumm, nicht laut"_s);
    controller->queue_free();
}

// --- Anbindung an den Kampf --------------------------------------------------

// Der Klang reist mit der Meldung, weil er im Original auf derselben Zeile
// steht. Ein Ergebnis mit "HAT PARIERT." muss deshalb auch das Paradeereignis
// tragen.
void TestSoundEffectEventMapping::test_combat_result_carries_the_sound_event_next_to_the_message() {
    Ref<CombatActionResult> result = make<CombatActionResult>();
    assert_eq(result->sound_event_id, ""_s, "ohne Aktion kein Klang"_s);
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    // Die vier Ereignisse, die CombatState setzt, muessen alle zugeordnet sein
    // -- sonst laeuft der Kampf stumm, ohne dass ein Test es merkt.
    for (String event_id : array_of<String>(
             {"world_combat_player_miss"_s, "world_combat_enemy_parries"_s, "world_combat_player_hits"_s, "world_combat_shot_blocked"_s,
              "world_combat_enemy_misses"_s, "world_combat_enemy_hits"_s, "world_combat_player_parries"_s,
              "world_combat_enemy_shot_blocked"_s, "world_combat_enemy_casts_spell"_s, "world_combat_spell_warded"_s,
              "world_combat_enemy_spell_hits"_s, "world_combat_enemy_flees"_s, "world_combat_enemy_poison_damage"_s,
              "world_combat_encounter_starts"_s})) {
        assert_true(
            catalog->has_event(event_id), "CombatState/CombatFieldController setzt '%s', die Zuordnung kennt es nicht"_s % event_id);
        assert_true(!catalog->get_effect_id(event_id).is_empty(), "'%s' hat keine Klangstelle"_s % event_id);
    }
}

void TestSoundEffectEventMapping::test_combat_state_starts_with_an_empty_enemy_sound_list() {
    Ref<CombatState> combat = make<CombatState>();
    assert_eq(combat->last_enemy_turn_sound_events.size(), 0);
    combat->clear();
    assert_eq(combat->last_enemy_turn_sound_events.size(), 0);
}

// --- Autoload und Sprunglisten -----------------------------------------------

// Das Autoload `OriginalAudio` ist auch im Editor da, weil das Skript `@tool`
// ist -- die Testsuiten finden es also. Gemessen, nicht angenommen: dieser
// Test faellt um, wenn jemand `@tool` entfernt oder das Autoload umbenennt.
void TestSoundEffectEventMapping::test_shared_controller_is_reachable_under_the_autoload_name() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    Ref<Node> direct = tree->root->get_node_or_null("OriginalAudio"_s);
    Ref<OriginalAudioController> shared = OriginalAudioController::find_shared();
    assert_true(shared == direct, "find_shared() muss genau den Autoloadknoten liefern"_s);
    assert_true(shared != nullptr, "Autoload OriginalAudio fehlt -- steht es in project.godot und ist das Skript @tool?"_s);
    assert_gt(shared->event_catalog->get_event_count(), 50, "das Autoload muss seine Kataloge geladen haben"_s);
}

// Im Editor darf NICHTS tatsaechlich klingen: das Autoload laeuft dort mit,
// und ein Testlauf ueber 244 Suiten wuerde sonst die Kampfklaenge ueber die
// Lautsprecher schicken. Gebremst wird nur der letzte Schritt -- Synthese,
// Zwischenspeicher und Zustand laufen weiter, sonst pruefte der Test etwas
// anderes als das Spiel tut.
void TestSoundEffectEventMapping::test_editor_run_stays_silent_but_still_renders() {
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
    assert_true(controller->play_event("world_combat_enemy_parries"_s));
    assert_eq(controller->effect_state->last_audio_id, MAGIC_SUBROUTINE, "der Zustand muss gesetzt sein"_s);
    assert_true(controller->get_rendered_effect(MAGIC_SUBROUTINE)->is_audible(), "gerendert wird trotzdem"_s);
    if (Engine::is_editor_hint()) {
        Ref<AudioStreamPlayer> player = cast<AudioStreamPlayer>(controller->get_node_or_null("EffectPlayer"_s));
        assert_true(player != nullptr);
        assert_false(player->get_playing(), "im Editor darf der Player nicht laufen"_s);
    }
    controller->queue_free();
}

// twna Z. 582: ONPEEK(49157)GOSUB584,585,585,586,584 -- die Reihenfolge der
// Liste IST die Verteilungstabelle. Zu Fuss (1) und Feuerechse (5) teilen
// sich 584, Pferd (2) und Einhorn (3) die 585, das Schiff (4) hat 586.
void TestSoundEffectEventMapping::test_step_sound_variant_follows_the_travel_mode() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    assert_eq(catalog->get_effect_id_at("world_step"_s, TravelState::Mode::ON_FOOT - 1), "twna_l584"_s);
    assert_eq(catalog->get_effect_id_at("world_step"_s, TravelState::Mode::HORSE - 1), "twna_l585"_s);
    assert_eq(catalog->get_effect_id_at("world_step"_s, TravelState::Mode::MOUNT - 1), "twna_l585"_s);
    assert_eq(catalog->get_effect_id_at("world_step"_s, TravelState::Mode::SHIP - 1), "twna_l586"_s);
    assert_eq(catalog->get_effect_id_at("world_step"_s, TravelState::Mode::FLYING_MOUNT - 1), "twna_l584"_s);
}

// Ein Index ausserhalb der Liste liefert "" statt zu klemmen -- er waere ein
// Zeichen dafuer, dass die Aufrufseite von einer anderen Listenlaenge
// ausgeht, und das soll auffallen statt still den falschen Klang zu spielen.
void TestSoundEffectEventMapping::test_variant_index_out_of_range_returns_nothing() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    assert_eq(catalog->get_effect_id_at("world_step"_s, 5), ""_s);
    assert_eq(catalog->get_effect_id_at("world_step"_s, -1), ""_s);
}

void TestSoundEffectEventMapping::test_controller_plays_a_variant_by_index() {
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
    assert_true(
        controller->play_event_variant("world_step"_s, TravelState::Mode::SHIP - 1),
        "Schiffsklang muss abspielbar sein: %s"_s % controller->last_warning);
    assert_eq(controller->effect_state->last_audio_id, "twna_l586"_s);
    assert_false(controller->play_event_variant("world_step"_s, 99));
    assert_true(controller->last_warning.contains("99"_s));
    controller->queue_free();
}

const TypedArray<Array>& TestSoundEffectEventMapping::TRAP_BRANCHES() {
    static const TypedArray<Array> value = array_of<Array>(
        {array({DungeonTrapResult::Type::TREASURE, "dungeon_treasure_gold_found"_s, -1, 5206}),
         array({DungeonTrapResult::Type::ROCKFALL, "dungeon_trap_rockfall"_s, 4, 5221}),
         array({DungeonTrapResult::Type::WIND, "dungeon_magic_wind_blows_out_light"_s, -1, 5233}),
         array({DungeonTrapResult::Type::ACID, "dungeon_trap_acid"_s, 3, 5241}),
         array({DungeonTrapResult::Type::GAS, "dungeon_trap_gas"_s, 13, 5251}),
         array({DungeonTrapResult::Type::ASTRAL_FIELD, "dungeon_trap_astral_drain"_s, 3, 5262}),
         array({DungeonTrapResult::Type::ARROW, "dungeon_trap_arrow"_s, 14, 5271}),
         array({DungeonTrapResult::Type::NEEDLE, "dungeon_trap_needle"_s, 5, 5281}),
         array({DungeonTrapResult::Type::EXPLOSION, "dungeon_trap_explosion"_s, -1, 5290})});
    return value;
}

// Der wichtigste Test dieses Abschnitts: ein stummer Pfad meldet sich nicht
// von selbst. Er zaehlt nicht die Ereignisse ab, die jemand eingetragen hat,
// sondern fragt DungeonTrapData nach allen, die es setzen kann -- ein neuer
// Fallenzweig ohne Zuordnung faellt damit auf, ohne dass jemand die Liste
// hier nachtraegt.
void TestSoundEffectEventMapping::test_every_trap_branch_has_a_mapped_sound() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    for (Int trap_type = DungeonTrapResult::Type::TREASURE, trap_type_end = DungeonTrapResult::Type::EXPLOSION + 1;
         trap_type < trap_type_end; ++trap_type) {
        for (bool evaded : array_of<bool>({false, true})) {
            TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(trap_type, evaded);
            assert_false(steps.is_empty(), "Fallenzweig %d ohne Klang"_s % trap_type);
            for (Dictionary entry : steps) {
                Dictionary step = entry;
                String event_id = to_string(step.get("sound_event_id"_s, ""_s));
                assert_true(catalog->has_event(event_id), "DungeonTrapData setzt '%s', die Zuordnung kennt es nicht"_s % event_id);
                assert_false(
                    catalog->get_effect_id_at(event_id, to_int(step.get("variant_index"_s, 0))).is_empty(),
                    "'%s' hat keine Klangstelle %d"_s % array({event_id, to_int(step.get("variant_index"_s, 0))}));
            }
        }
    }
}

void TestSoundEffectEventMapping::test_trap_branches_point_at_their_original_line() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    for (Array entry : TRAP_BRANCHES()) {
        Array branch = entry;
        Int trap_type = branch[0].to<Int>();
        String event_id = branch[1].to<String>();
        Int flash = branch[2].to<Int>();
        Int line = branch[3].to<Int>();
        TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(trap_type, false);
        Dictionary first = steps[0];
        assert_eq(to_string(first.get("sound_event_id"_s, ""_s)), event_id, "Fallenzweig %d spielt das falsche Ereignis"_s % trap_type);
        assert_eq(to_int(first.get("flash_color_index"_s, -99)), flash, "Fallenzweig %d blitzt in der falschen Farbe"_s % trap_type);
        Dictionary event = _event(catalog, event_id);
        assert_eq(to_string(event.get("driver"_s, ""_s)), "twnm"_s);
        assert_eq(to_int(event.get("line"_s, 0)), line);
    }
}

// Z. 5262 ist der einzige Zweig mit zwei Klangstellen: die Schleife wechselt
// zwischen `POKE53281,3:GOSUB30050` und `POKE53281,4:GOSUB30054`. Die
// Reihenfolge in der Zuordnungsdatei IST diese Abfolge -- wer sie vertauscht,
// haengt den hellen Blitz an den dunklen Klang.
void TestSoundEffectEventMapping::test_astral_drain_alternates_between_two_subroutines() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(DungeonTrapResult::Type::ASTRAL_FIELD, false);
    assert_eq(steps.size(), 2 * DungeonTrapData::ASTRAL_SOUND_PAIRS, "FORI=0TO9 sind zehn Paare"_s);
    assert_eq(to_int(steps[0].get("flash_color_index"_s, -1)), 3);
    assert_eq(to_int(steps[1].get("flash_color_index"_s, -1)), 4);
    assert_eq(catalog->get_effect_id_at("dungeon_trap_astral_drain"_s, 0), "twnm_l30050"_s);
    assert_eq(catalog->get_effect_id_at("dungeon_trap_astral_drain"_s, 1), "twnm_l30054"_s);
}

// Z. 5212 springt nach dem Ausweichklang mit `GOTO100` zurueck in die
// Hauptschleife -- die Typtabelle ab Z. 5220 wird gar nicht mehr erreicht.
// Ein ausgewichener Steinschlag hat also weder Steinschlagklang noch dessen
// Blitz, egal welcher Typ gewuerfelt wurde.
void TestSoundEffectEventMapping::test_evaded_trap_sounds_only_the_evasion() {
    for (Array entry : TRAP_BRANCHES()) {
        Array branch = entry;
        Int trap_type = branch[0].to<Int>();
        if (trap_type == DungeonTrapResult::Type::TREASURE) {
            // Der Goldfund (H=0) kehrt in Z. 5208 zurueck, bevor der
            // Ausweichwurf in Z. 5212 ueberhaupt stattfindet.
            continue;
        }
        TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(trap_type, true);
        assert_eq(steps.size(), 1, "Fallenzweig %d klingt beim Ausweichen mehrfach"_s % trap_type);
        assert_eq(to_string(steps[0].get("sound_event_id"_s, ""_s)), "dungeon_trap_evaded"_s);
        assert_eq(to_int(steps[0].get("flash_color_index"_s, -1)), -1, "Z. 5212 hat kein POKE53281"_s);
    }
}

// Die Explosion ist der einzige Fallenzweig, dessen Klang nicht per GOSUB auf
// eine gemeinsame Unterroutine geht, sondern inline in der Zeile steht --
// und deshalb der einzige, dessen `POKE53281` zum EFFEKT gehoert statt zum
// Aufrufer. Der Schritt traegt hier bewusst keine Farbe; sie kommt ueber
// screen_flash_changed aus dem gerenderten Effekt.
void TestSoundEffectEventMapping::test_explosion_flash_travels_inside_the_effect() {
    TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(DungeonTrapResult::Type::EXPLOSION, false);
    assert_eq(to_int(steps[0].get("flash_color_index"_s, -99)), -1, "die Explosion darf ihren Blitz nicht doppelt bekommen"_s);
    Ref<OriginalSoundEffectCatalog> effects = make<OriginalSoundEffectCatalog>();
    assert_true(effects->load_from_file());
    Dictionary effect = effects->get_effect("twnm_l5290"_s);
    Array flashes = effect.get("screen_flashes"_s, Array()).to<Array>();
    assert_eq(flashes.size(), 1, "Z. 5290 setzt genau einen Bildschirmblitz"_s);
    Dictionary flash = flashes[0].to<Dictionary>();
    assert_eq(to_int(flash.get("register"_s, 0)), C64Palette::BACKGROUND_REGISTER);
    assert_eq(to_int(flash.get("value"_s, -1)), 7, "POKE53281,7 in Z. 5290"_s);
}

// Gegenprobe zur Bauform: Klang und Blitz sind KEINE parallelen Listen. Zwei
// der neun Zweige klingen ohne Farbe, einer faerbt aus dem Effekt heraus --
// wer nach Position paart, haengt den falschen Klang an den falschen Blitz.
void TestSoundEffectEventMapping::test_trap_sound_and_flash_are_not_parallel_lists() {
    Int without_flash = 0;
    for (Array entry : TRAP_BRANCHES()) {
        Array branch = entry;
        TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(to_int(branch[0]), false);
        for (Dictionary step_entry : steps) {
            Dictionary step = step_entry;
            if (to_int(step.get("flash_color_index"_s, -1)) < 0) {
                without_flash += 1;
            }
        }
    }
    assert_eq(without_flash, 3, "Goldfund (5206), Magischer Wind (5233) und Explosion (5290) tragen keine Farbe am Schritt"_s);
}

// Die Falle traegt ihren Klang im Ergebnisobjekt, genau wie die Meldung --
// im Original stehen beide auf derselben Zeile.
void TestSoundEffectEventMapping::test_trap_result_carries_its_sound_next_to_the_message() {
    Ref<DungeonTrapResult> empty = make<DungeonTrapResult>();
    assert_eq(empty->sound_steps.size(), 0, "ohne Falle kein Klang"_s);
    Ref<CharacterData> character = make<CharacterData>();
    character->dexterity = 0;  // GE=0 > FNR(22) ist nie wahr: nie ausgewichen
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(4711);
    Dictionary seen;
    for (Int i = 0; i < 400; ++i) {
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(character, 9, rng);
        if (trap->trap_type == DungeonTrapResult::Type::NONE) {
            continue;
        }
        seen.set(trap->trap_type, true);
        assert_false(trap->sound_steps.is_empty(), "Falle %d ohne Klang im Ergebnis"_s % trap->trap_type);
        assert_false(trap->messages.is_empty(), "Falle %d ohne Meldung"_s % trap->trap_type);
    }
    assert_gt(seen.size(), 6, "der Lauf muss die meisten Fallenzweige treffen"_s);
}

// --- Anbindung an Weltkarten-Zugereignisse und Katapult -----------------------

// Gift (Z. 259), Hunger (Z. 263), Sumpfgasvergiftung (Z. 266), Lava (Z. 285)
// und die beiden Katapultklaenge (Z. 449/453). Dieselbe Rolle wie die
// Kampfliste weiter oben: faellt um, sobald der Spielcode ein Ereignis setzt,
// das die Zuordnung nicht kennt -- also genau dann, wenn ein Pfad stumm
// liefe, ohne dass es jemand merkt.
void TestSoundEffectEventMapping::test_world_turn_events_are_all_mapped() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    for (String event_id : array_of<String>(
             {"world_poison_damage"_s, "world_starvation_damage"_s, "world_poisoned"_s, "world_lava_burns"_s, "world_catapult_fires"_s,
              "world_catapult_impact"_s})) {
        assert_true(catalog->has_event(event_id), "Weltkarte setzt '%s', die Zuordnung kennt es nicht"_s % event_id);
        assert_false(catalog->get_effect_id(event_id).is_empty(), "'%s' hat keine Klangstelle"_s % event_id);
    }
}

// Z. 259 und Z. 263 rufen `GOSUB592`, Z. 266 dagegen `GOSUB591` -- zwei
// Meldungen, die im Original oft zusammen erscheinen, sind eben nicht
// derselbe Klang.
void TestSoundEffectEventMapping::test_poison_acquisition_uses_a_different_subroutine_than_poison_damage() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    assert_eq(catalog->get_effect_id("world_poison_damage"_s), LOW_SUBROUTINE);
    assert_eq(catalog->get_effect_id("world_starvation_damage"_s), LOW_SUBROUTINE);
    assert_eq(catalog->get_effect_id("world_lava_burns"_s), LOW_SUBROUTINE);
    assert_eq(catalog->get_effect_id("world_poisoned"_s), MAGIC_SUBROUTINE);
}

// Der Klang steht im Ergebnisobjekt neben dem Schaden, nicht in einem
// eigenen Kanal -- im Original steht beides auf derselben Zeile.
void TestSoundEffectEventMapping::test_turn_result_carries_the_sound_next_to_the_damage() {
    Ref<WorldTurnResult> empty = make<WorldTurnResult>();
    assert_eq(empty->sound_event_ids.size(), 0, "ohne Zug kein Klang"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260810);
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(rng);
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 200;
    character->poison_level = 5;
    character->food = 0;
    bool saw_poison = false;
    bool saw_hunger = false;
    for (Int i = 0; i < 200; ++i) {
        character->vitality = 200;
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        assert_eq(
            result->poison_damage_applied, result->sound_event_ids.has("world_poison_damage"_s),
            "Giftschaden und Giftklang duerfen nicht auseinanderlaufen"_s);
        assert_eq(
            result->hunger_damage_applied, result->sound_event_ids.has("world_starvation_damage"_s),
            "Hungerschaden und Hungerklang duerfen nicht auseinanderlaufen"_s);
        saw_poison = saw_poison || result->poison_damage_applied;
        saw_hunger = saw_hunger || result->hunger_damage_applied;
    }
    assert_true(saw_poison, "der Lauf muss Giftschaden getroffen haben"_s);
    assert_true(saw_hunger, "der Lauf muss Hungerschaden getroffen haben"_s);
}

// Z. 265 "SUMPFGAS!" ist stumm, der Klang haengt an "VERGIFTET!" in Z. 266.
// Beides faellt NICHT zusammen: dazwischen liegt die Geschicklichkeitsprobe
// ("IFGE=>FNR(20)THENRETURN", siehe docs/combat_swamp_gas_analysis.md) -- wer
// sie besteht, sieht die Meldung und hoert nichts.
void TestSoundEffectEventMapping::test_swamp_gas_poisoning_carries_the_ring_modulated_sound() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(99);
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(rng);
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 200;
    character->food = 10;
    Int triggered = 0;
    for (Int i = 0; i < 200; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_SWAMP);
        assert_eq(result->swamp_gas_poisoned, result->sound_event_ids.has("world_poisoned"_s));
        if (result->swamp_gas_triggered) {
            triggered += 1;
        }
    }
    assert_gt(triggered, 0, "der Lauf muss Sumpfgas getroffen haben"_s);
}

// Gegenprobe zur Zeile darueber: bei Hoechstgeschicklichkeit (GE=20 erreicht
// jeden FNR(20)-Wurf) erscheint "SUMPFGAS!" weiterhin, aber nie ein Klang und
// nie eine Vergiftung.
void TestSoundEffectEventMapping::test_swamp_gas_is_silent_when_the_dexterity_check_holds() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(99);
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(rng);
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 200;
    character->food = 10;
    character->dexterity = 20;
    Int triggered = 0;
    for (Int i = 0; i < 200; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_SWAMP);
        assert_false(result->swamp_gas_poisoned, "GE=20 besteht jede Probe"_s);
        assert_false(result->sound_event_ids.has("world_poisoned"_s), "ohne Vergiftung kein Klang"_s);
        if (result->swamp_gas_triggered) {
            triggered += 1;
        }
    }
    assert_gt(triggered, 0, "der Lauf muss Sumpfgas getroffen haben"_s);
    assert_eq(character->poison_level, 0, "der Giftfaktor darf nicht steigen"_s);
}

// Z. 285 `GOSUB592` steht VOR `HP=HP-30` -- der Lavaschritt klingt also auch
// dann, wenn er toedlich war. (Die Gegenprobe fuer den Feuerring, Z. 284,
// steht in der Suite `world_lava_and_island_access`, weil sie einen
// eingerichteten Spielstand braucht.)
void TestSoundEffectEventMapping::test_lava_sounds_even_when_the_step_is_fatal() {
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 200;
    Ref<WorldLavaResult> burned =
        WorldLavaService::evaluate(WorldTileTypes::Id::TERRAIN_LAVA, character, nullptr, Vector2i(5, 5), Vector2i::UP);
    assert_eq(burned->outcome, WorldLavaResult::Outcome::BURNED);
    assert_eq(burned->sound_event_id, "world_lava_burns"_s);
    character->vitality = 10;
    Ref<WorldLavaResult> deadly =
        WorldLavaService::evaluate(WorldTileTypes::Id::TERRAIN_LAVA, character, nullptr, Vector2i(5, 5), Vector2i::UP);
    assert_true(deadly->is_dead());
    assert_eq(deadly->sound_event_id, "world_lava_burns"_s, "Z. 285 klingt VOR dem Schadensabzug, also auch beim toedlichen Schritt"_s);
    Ref<WorldLavaResult> no_lava =
        WorldLavaService::evaluate(WorldTileTypes::Id::TERRAIN_GRASSLAND, character, nullptr, Vector2i(5, 5), Vector2i::UP);
    assert_eq(no_lava->sound_event_id, ""_s);
}

// Zwei Momente desselben Schusses: Z. 449 vor der Flugschleife, Z. 453 darin.
// Ohne Schiff (Z. 440) bleibt beides stumm.
void TestSoundEffectEventMapping::test_catapult_launch_and_impact_are_two_moments() {
    Ref<WorldCatapultResult> result = make<WorldCatapultResult>();
    assert_eq(result->launch_sound_event_id, ""_s);
    assert_eq(result->impact_sound_event_id, ""_s);
    Ref<TravelState> travel = make<TravelState>();
    travel->mode = TravelState::Mode::ON_FOOT;
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    Ref<WorldCatapultResult> on_foot = WorldCatapultService::fire(travel, nullptr, nullptr, Vector2i(5, 5), Vector2i::UP, character, rng);
    assert_eq(on_foot->outcome, WorldCatapultResult::Outcome::NOT_ON_A_SHIP);
    assert_eq(on_foot->launch_sound_event_id, ""_s, "Z. 440 springt vor Z. 449 weg -- ohne Schiff kein Abschussklang"_s);
}

// --- Heilerbehandlung: der Klang steht auf drei Zeilen ------------------------

// Die Behandlung war die Stelle, an der die Zeilenweise-Rendern-Grenze
// aufgefallen ist: Z. 1034 setzt Huellkurve und Gate beider Stimmen, Z. 1035
// faehrt die Tonhoehe hoch, Z. 1036 nimmt die Gates zurueck. Einzeln
// gerendert ergibt keine der drei einen brauchbaren Ton.
//
// Seit 2026-08-10 rechnet `tools/extract_sound_effects.py` die Zeilengruppe
// aus dem Kontrollfluss und der Renderer spielt sie als EINEN Klang.
void TestSoundEffectEventMapping::test_healer_treatment_is_rendered_as_one_sound_over_three_lines() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    Dictionary event = _event(catalog, "healer_treatment"_s);
    assert_eq(to_string(event.get("driver"_s, ""_s)), "twnd"_s);
    assert_eq(to_int(event.get("line"_s, 0)), 1034);
    // Neunmal dasselbe Programmstueck: Druidenhuette plus acht Ortstreiber.
    assert_eq(event.get("also_at"_s, Array()).to<Array>().size(), 8, "die wortgleichen Kopien muessen im Eintrag sichtbar bleiben"_s);
    Ref<OriginalSoundEffectCatalog> effects = make<OriginalSoundEffectCatalog>();
    assert_true(effects->load_from_file());
    assert_eq(
        effects->get_effect("twnd_l1034"_s).get("sequence"_s, Array()), array({"twnd_l1034"_s, "twnd_l1035"_s, "twnd_l1036"_s}),
        "die drei Zeilen muessen als Folge im Katalog stehen"_s);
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
    Ref<SidEffectRenderResult> rendered = controller->get_rendered_effect("twnd_l1034"_s);
    assert_true(rendered != nullptr && rendered->is_audible(), "die Behandlung muss klingen: %s"_s % controller->last_warning);
    assert_eq(rendered->voices.size(), 2, "Dreieck und Rauschen zusammen"_s);
    for (Dictionary entry : rendered->voices) {
        Dictionary voice = entry;
        assert_gt(to_float(voice.get("frequency_hz"_s, 0.0)), 0.0, "ohne Z. 1035 haette die Stimme keine Tonhoehe"_s);
    }
    controller->queue_free();
}

const Dictionary& TestSoundEffectEventMapping::EVENTS_WITHOUT_A_PITCH() {
    static const Dictionary value = Dictionary();
    return value;
}

// Jedes benannte Ereignis muss einen hoerbaren Klang MIT Tonhoehe ergeben.
//
// `is_audible()` allein genuegt dafuer nicht: ein Effekt mit stehender
// Huellkurve und Frequenzregister 0 gilt als hoerbar und ist es auch -- er
// klingt nur voellig anders als im Original. Deshalb wird die Tonhoehe
// mitgeprueft.
void TestSoundEffectEventMapping::test_every_named_event_renders_with_a_pitch() {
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
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    PackedStringArray silent;
    PackedStringArray pitchless;
    PackedStringArray unexpectedly_fine;
    for (String event_id : catalog->get_event_ids()) {
        String effect_id = catalog->get_effect_id(event_id);
        Ref<SidEffectRenderResult> rendered = controller->get_rendered_effect(effect_id);
        bool known = EVENTS_WITHOUT_A_PITCH().has(event_id);
        if (rendered == nullptr || !rendered->is_audible()) {
            if (!known) {
                silent.append("%s (%s)"_s % array({event_id, effect_id}));
            }
            continue;
        }
        double highest = 0.0;
        for (Dictionary entry : rendered->voices) {
            Dictionary voice = entry;
            highest = maxf(highest, to_float(voice.get("frequency_hz_high"_s, voice.get("frequency_hz"_s, 0.0))));
        }
        if (highest <= 0.0 && !known) {
            pitchless.append("%s (%s)"_s % array({event_id, effect_id}));
        } else if (highest > 0.0 && known) {
            unexpectedly_fine.append(event_id);
        }
    }
    controller->queue_free();
    assert_eq(silent.size(), 0, "stumm gerendert: %s"_s % ", "_s.join(silent));
    assert_eq(pitchless.size(), 0, "klingt bei 0 Hz: %s"_s % ", "_s.join(pitchless));
    assert_eq(
        unexpectedly_fine.size(), 0,
        "repariert, aber noch als Ausnahme gefuehrt -- Zeile in EVENTS_WITHOUT_A_PITCH streichen: %s"_s % ", "_s.join(unexpectedly_fine));
}

const Dictionary& TestSoundEffectEventMapping::EVENTS_WITHOUT_A_CALLER() {
    static const Dictionary value = Dictionary();
    return value;
}

// Sammelt den ausfuehrbaren Code des Projekts -- **ohne Kommentarzeilen**.
//
// Der Unterschied ist nicht theoretisch: `fire_castle_lava_burns` und
// `dungeon_spell_mag_licht` galten am 2026-08-10 als verdrahtet, weil ihr
// Name in einem erklaerenden Kommentar stand. Beide waren nie ausgeloest
// worden.
// **Zeilenweise in einen String zu haengen ist hier quadratisch.** Der
// gesammelte Code ist ueber 2 MB gross; `code += zeile` legt bei jedem
// Anhaengen eine neue Kopie an, und dieser eine Test brauchte dadurch
// **24,7 s**. Das ist mehr als die 20 s, nach denen der MCP-Server seinen
// Keepalive-Ping aufgibt -- und weil der Testlaeufer den Transport nur
// ZWISCHEN Tests bedient, riss er mitten im Gesamtlauf die Verbindung ab
// (`code 1011, reason keepalive ping timeout`). Genau daran ist der volle
// `test_run` seit der 86. Sitzung immer an derselben Stelle gescheitert:
// `sound_effect_event_mapping` ist die 289. Suite.
//
// `PackedStringArray` und ein Verbund ueber den Zeilenumbruch sind linear
// und liefern **denselben** String: das Original haengte an jede behaltene
// Zeile einen Umbruch und danach die JSON-Datei, der Verbund erzeugt
// dieselbe Folge.
String TestSoundEffectEventMapping::_executable_code() {
    PackedStringArray parts;
    for (String path : _gd_files("res://scripts"_s)) {
        String text = FileAccess::get_file_as_string(path);
        for (String line : text.split("\n"_s)) {
            if (line.strip_edges().begins_with("#"_s)) {
                continue;
            }
            parts.append(line);
        }
    }
    // Die Abspannsequenz der Schaedelfeste traegt ihre Klaenge als Daten.
    parts.append(FileAccess::get_file_as_string("res://data/skull_keep/skull_keep_credits.json"_s));
    return "\n"_s.join(parts);
}

PackedStringArray TestSoundEffectEventMapping::_gd_files(String root) {
    PackedStringArray found;
    Ref<DirAccess> directory = DirAccess::open(root);
    if (directory == nullptr) {
        return found;
    }
    directory->list_dir_begin();
    String name = directory->get_next();
    while (name != ""_s) {
        String path = "%s/%s"_s % array({root, name});
        if (directory->current_is_dir()) {
            found.append_array(_gd_files(path));
        } else if (name.ends_with(".gd"_s)) {
            found.append(path);
        }
        name = directory->get_next();
    }
    directory->list_dir_end();
    return found;
}

// Der rote Faden des Kapitels, als Test: ein Klang ohne Aufrufer meldet sich
// nicht von selbst.
void TestSoundEffectEventMapping::test_every_named_event_has_a_caller() {
    Ref<SoundEffectEventCatalog> catalog = _catalog();
    String code = _executable_code();
    assert_true(code.length() > 100000, "der Codeblock wirkt zu klein: %d Zeichen"_s % code.length());
    PackedStringArray missing;
    PackedStringArray unexpectedly_wired;
    for (String event_id : catalog->get_event_ids()) {
        bool wired = code.contains("\"%s\""_s % event_id);
        if (EVENTS_WITHOUT_A_CALLER().has(event_id)) {
            if (wired) {
                unexpectedly_wired.append(event_id);
            }
        } else if (!wired) {
            missing.append(event_id);
        }
    }
    assert_eq(missing.size(), 0, "ohne Aufrufer: %s"_s % ", "_s.join(missing));
    assert_eq(
        unexpectedly_wired.size(), 0,
        "jetzt verdrahtet, aber noch als Luecke gefuehrt -- Zeile in EVENTS_WITHOUT_A_CALLER streichen: %s"_s
            % ", "_s.join(unexpectedly_wired));
}

static const ClassBinder<TestSoundEffectEventMapping> binder_TestSoundEffectEventMapping(
    "TestSoundEffectEventMapping", "res://tests/test_sound_effect_event_mapping.gd", [](ClassInfo& c) {
        c.test(
            "test_mapping_exists_and_covers_the_world_map_completely",
            &TestSoundEffectEventMapping::test_mapping_exists_and_covers_the_world_map_completely);
        c.test(
            "test_sites_without_an_event_carry_their_reason", &TestSoundEffectEventMapping::test_sites_without_an_event_carry_their_reason);
        c.test(
            "test_mirrored_dungeon_lines_are_verified_not_assumed",
            &TestSoundEffectEventMapping::test_mirrored_dungeon_lines_are_verified_not_assumed);
        c.test(
            "test_every_event_carries_driver_line_and_raw_source",
            &TestSoundEffectEventMapping::test_every_event_carries_driver_line_and_raw_source);
        c.test(
            "test_player_miss_maps_to_the_high_noise_subroutine",
            &TestSoundEffectEventMapping::test_player_miss_maps_to_the_high_noise_subroutine);
        c.test(
            "test_enemy_parry_maps_to_the_ring_modulated_subroutine",
            &TestSoundEffectEventMapping::test_enemy_parry_maps_to_the_ring_modulated_subroutine);
        c.test(
            "test_player_hit_maps_to_the_low_noise_subroutine",
            &TestSoundEffectEventMapping::test_player_hit_maps_to_the_low_noise_subroutine);
        c.test("test_step_sound_is_bound_to_the_travel_mode", &TestSoundEffectEventMapping::test_step_sound_is_bound_to_the_travel_mode);
        c.test(
            "test_on_gosub_lists_are_counted_for_every_target",
            &TestSoundEffectEventMapping::test_on_gosub_lists_are_counted_for_every_target);
        c.test("test_spell_sounds_follow_the_jump_table", &TestSoundEffectEventMapping::test_spell_sounds_follow_the_jump_table);
        c.test("test_one_effect_serves_many_events", &TestSoundEffectEventMapping::test_one_effect_serves_many_events);
        c.test(
            "test_controller_resolves_an_event_to_a_playable_effect",
            &TestSoundEffectEventMapping::test_controller_resolves_an_event_to_a_playable_effect);
        c.test("test_unmapped_event_is_reported_not_fatal", &TestSoundEffectEventMapping::test_unmapped_event_is_reported_not_fatal);
        c.test(
            "test_combat_result_carries_the_sound_event_next_to_the_message",
            &TestSoundEffectEventMapping::test_combat_result_carries_the_sound_event_next_to_the_message);
        c.test(
            "test_combat_state_starts_with_an_empty_enemy_sound_list",
            &TestSoundEffectEventMapping::test_combat_state_starts_with_an_empty_enemy_sound_list);
        c.test(
            "test_shared_controller_is_reachable_under_the_autoload_name",
            &TestSoundEffectEventMapping::test_shared_controller_is_reachable_under_the_autoload_name);
        c.test(
            "test_editor_run_stays_silent_but_still_renders", &TestSoundEffectEventMapping::test_editor_run_stays_silent_but_still_renders);
        c.test(
            "test_step_sound_variant_follows_the_travel_mode",
            &TestSoundEffectEventMapping::test_step_sound_variant_follows_the_travel_mode);
        c.test(
            "test_variant_index_out_of_range_returns_nothing",
            &TestSoundEffectEventMapping::test_variant_index_out_of_range_returns_nothing);
        c.test("test_controller_plays_a_variant_by_index", &TestSoundEffectEventMapping::test_controller_plays_a_variant_by_index);
        c.test("test_every_trap_branch_has_a_mapped_sound", &TestSoundEffectEventMapping::test_every_trap_branch_has_a_mapped_sound);
        c.test(
            "test_trap_branches_point_at_their_original_line",
            &TestSoundEffectEventMapping::test_trap_branches_point_at_their_original_line);
        c.test(
            "test_astral_drain_alternates_between_two_subroutines",
            &TestSoundEffectEventMapping::test_astral_drain_alternates_between_two_subroutines);
        c.test("test_evaded_trap_sounds_only_the_evasion", &TestSoundEffectEventMapping::test_evaded_trap_sounds_only_the_evasion);
        c.test(
            "test_explosion_flash_travels_inside_the_effect", &TestSoundEffectEventMapping::test_explosion_flash_travels_inside_the_effect);
        c.test(
            "test_trap_sound_and_flash_are_not_parallel_lists",
            &TestSoundEffectEventMapping::test_trap_sound_and_flash_are_not_parallel_lists);
        c.test(
            "test_trap_result_carries_its_sound_next_to_the_message",
            &TestSoundEffectEventMapping::test_trap_result_carries_its_sound_next_to_the_message);
        c.test("test_world_turn_events_are_all_mapped", &TestSoundEffectEventMapping::test_world_turn_events_are_all_mapped);
        c.test(
            "test_poison_acquisition_uses_a_different_subroutine_than_poison_damage",
            &TestSoundEffectEventMapping::test_poison_acquisition_uses_a_different_subroutine_than_poison_damage);
        c.test(
            "test_turn_result_carries_the_sound_next_to_the_damage",
            &TestSoundEffectEventMapping::test_turn_result_carries_the_sound_next_to_the_damage);
        c.test(
            "test_swamp_gas_poisoning_carries_the_ring_modulated_sound",
            &TestSoundEffectEventMapping::test_swamp_gas_poisoning_carries_the_ring_modulated_sound);
        c.test(
            "test_swamp_gas_is_silent_when_the_dexterity_check_holds",
            &TestSoundEffectEventMapping::test_swamp_gas_is_silent_when_the_dexterity_check_holds);
        c.test("test_lava_sounds_even_when_the_step_is_fatal", &TestSoundEffectEventMapping::test_lava_sounds_even_when_the_step_is_fatal);
        c.test(
            "test_catapult_launch_and_impact_are_two_moments",
            &TestSoundEffectEventMapping::test_catapult_launch_and_impact_are_two_moments);
        c.test(
            "test_healer_treatment_is_rendered_as_one_sound_over_three_lines",
            &TestSoundEffectEventMapping::test_healer_treatment_is_rendered_as_one_sound_over_three_lines);
        c.test("test_every_named_event_renders_with_a_pitch", &TestSoundEffectEventMapping::test_every_named_event_renders_with_a_pitch);
        c.test("test_every_named_event_has_a_caller", &TestSoundEffectEventMapping::test_every_named_event_has_a_caller);
    });

}  // namespace ddd
