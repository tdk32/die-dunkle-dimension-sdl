// Uebersetzt aus tests/test_implementation_doc_claims.gd
#include "tests/suite.h"

namespace ddd {

// Rückstandsbehauptungen in `docs/*_implementation.md` (Abweichung Nr. 161).
//
// Die Gattung friert am Bautag ein. Elf ihrer Behauptungen wurden am
// 2026-08-22 an der Wirkung nachgeprüft und sind überholt; sie tragen
// seither einen Vermerk an Ort und Stelle.
//
// Diese Suite hält die Fakten fest, die jene Sätze bestreiten. Wer einen
// davon zurückbaut, macht sie rot -- statt dass das Dokument nachträglich
// recht bekommt.
//
// Zwei Dokumente sind ein Sonderfall: `world_viewport_implementation.md`
// und `world_flight_implementation.md` **widersprechen sich selbst**. Die
// Auflösung stand längst darin, nur ganz unten; oben blieb der veraltete
// Satz unangetastet. Wer nach dem Stichwort greppt, findet den falschen
// zuerst. Für die beiden prüft die Suite den Vermerk selbst.
class TestImplementationDocClaims : public McpTestSuite {
    DDD_CLASS(TestImplementationDocClaims, McpTestSuite)
public:
    inline static const String DOCS = "res://docs"_s;

    String suite_name() override;
    String _read(String path);
    String _code(String path);
    void test_the_two_self_contradicting_documents_carry_the_notice_at_the_stale_place();
    void test_the_map_wrap_applies_to_walking_and_to_flying();
    void test_the_combat_screen_has_an_input_handler();
    void test_the_combat_map_loader_builds_its_own_templates();
    void test_spellcasting_enemies_take_their_turn();
    void test_the_hit_marker_knows_its_colour_variants();
    void test_the_status_panel_shows_running_spell_effects();
    void test_the_cursor_is_animated_not_blinking();
    void test_the_training_system_exists();
    void test_two_claims_of_the_same_genre_still_hold();
    void test_the_implementation_document_genre_is_large_enough_to_matter();
};

String TestImplementationDocClaims::suite_name() {
    return "implementation_doc_claims"_s;
}

String TestImplementationDocClaims::_read(String path) {
    return FileAccess::get_file_as_string(path);
}

String TestImplementationDocClaims::_code(String path) {
    String text = _read(path);
    assert_false(text.is_empty(), "%s ist leer oder fehlt"_s % path);
    return text;
}

// --------------------------------------------------------------------------
// Die Sonderfälle: zwei Dokumente, die ihre eigene Auflösung schon tragen
// --------------------------------------------------------------------------

// Der Vermerk muss **bei der veralteten Stelle** stehen, nicht nur unten.
// Genau das war der Fehler: beide Dokumente enthielten ihre Auflösung
// bereits, nur an der Stelle, die niemand als erste liest.
void TestImplementationDocClaims::test_the_two_self_contradicting_documents_carry_the_notice_at_the_stale_place() {
    String viewport = _read("%s/world_viewport_implementation.md"_s % DOCS);
    Int stale_index = viewport.find("Nicht umgesetzt:"_s);
    assert_true(stale_index >= 0, "die Liste `Nicht umgesetzt:` muss auffindbar bleiben"_s);
    Int notice_index = viewport.find("Abweichung Nr. 161"_s);
    assert_true(
        notice_index > stale_index && notice_index < stale_index + 800,
        "der Vermerk muss direkt an der Liste stehen, nicht irgendwo im Dokument"_s);
    String flight = _read("%s/world_flight_implementation.md"_s % DOCS);
    Int section_index = flight.find("## 5. Bewusste Abweichung: kein Kartenrandumschlag"_s);
    assert_true(section_index >= 0, "Abschnitt 5 muss auffindbar bleiben"_s);
    Int flight_notice = flight.find("Abweichung Nr. 161"_s);
    assert_true(
        flight_notice > section_index && flight_notice < section_index + 800, "der Vermerk muss direkt unter der Überschrift stehen"_s);
}

// Und die Sache selbst: der Kartenrandumschlag gilt für **beide**
// Bewegungsarten. Abschnitt 5 behauptete „auch zu Fuß nicht".
void TestImplementationDocClaims::test_the_map_wrap_applies_to_walking_and_to_flying() {
    String player = _code("res://scripts/map/world_player.gd"_s);
    assert_true(player.contains("WorldMapWrapService.wrap_for_map"_s), "der Schritt zu Fuß schlägt um"_s);
    String view = _code("res://scripts/map/world_map_view.gd"_s);
    assert_true(view.contains("WorldMapWrapService.wrap_for_map"_s), "der Flugschritt schlägt ebenfalls um"_s);
}

// --------------------------------------------------------------------------
// Die neun übrigen Behauptungen, an ihrer Wirkung geprüft
// --------------------------------------------------------------------------

// „Bewegungs- und Angriffstasten sind bewusst nicht verdrahtet ... kein
// spielbarer Kampf" (`combat_field_implementation.md`).
void TestImplementationDocClaims::test_the_combat_screen_has_an_input_handler() {
    String controller = _code("res://scripts/combat/combat_field_controller.gd"_s);
    assert_true(controller.contains("ATTACK_KEYCODE"_s), "Angriffstaste"_s);
    assert_true(controller.contains("func _unhandled_input"_s), "Eingabehandler"_s);
}

// „Exakte Kachelverteilung ... nicht rekonstruiert -- der generische
// `world_viewport_reuse`-Pfad ist eine vereinfachte Annäherung" und
// „Vollständige Schiffskampf-Kartengeometrie ... nicht als eigene Vorlage"
// (beide `combat_field_implementation.md`).
void TestImplementationDocClaims::test_the_combat_map_loader_builds_its_own_templates() {
    String loader = _code("res://scripts/combat/combat_map_loader.gd"_s);
    assert_true(loader.contains("_PROCEDURAL_TERRAIN_VARIANTS"_s), "Geländevorlagen"_s);
    assert_true(loader.contains("sea_pirate"_s), "eigene Seevorlagen"_s);
}

// „Die vier `special_ability_id`-Werte 6/7/8/13 bleiben unimplementiert"
// (`combat_attack_implementation.md`).
void TestImplementationDocClaims::test_spellcasting_enemies_take_their_turn() {
    assert_true(_code("res://scripts/combat/combat_state.gd"_s).contains("_try_enemy_spell_cast"_s), "Gegnerzauberzug"_s);
}

// „Kategorieabhängige Marker-Farbvarianten nicht übernommen"
// (`combat_attack_hit_animation_implementation.md`).
void TestImplementationDocClaims::test_the_hit_marker_knows_its_colour_variants() {
    assert_true(_code("res://scripts/combat/combat_state.gd"_s).contains("_enemy_marker_appearance"_s), "Markerfarben je Kategorie"_s);
}

// „Zaubereffekt-Anzeige zeigt nie etwas an, da kein Kampfsystem
// implementiert ist" (`ingame_screen_implementation.md`).
void TestImplementationDocClaims::test_the_status_panel_shows_running_spell_effects() {
    assert_true(_code("res://scripts/ui/ddd_player_status_panel.gd"_s).contains("func set_spell_effects"_s), "Zaubereffektanzeige"_s);
}

// „Cursor-Blinken ist vereinfacht (An/Aus ...)"
// (`ingame_screen_implementation.md`).
void TestImplementationDocClaims::test_the_cursor_is_animated_not_blinking() {
    assert_true(_code("res://scripts/ui/ingame_screen.gd"_s).contains("animated_cursor_codepoint"_s), "animierter Cursor"_s);
    assert_true(_code("res://scripts/ui/ddd_bitmap_label.gd"_s).contains("CURSOR_FRAME_COUNT"_s), "Bildstreifen statt An/Aus"_s);
}

// „Trainingspunkte werden gespeichert, aber das spätere Training ist
// außerhalb dieses Auftrags" (`king_level_up_implementation.md`).
void TestImplementationDocClaims::test_the_training_system_exists() {
    assert_true(FileAccess::file_exists("res://scripts/training/trainer_catalog.gd"_s), "Trainerkatalog"_s);
    assert_true(FileAccess::file_exists("res://scripts/training/training_service.gd"_s), "Trainingsdienst"_s);
}

// --------------------------------------------------------------------------
// Bewegliches Prüfmaß
// --------------------------------------------------------------------------

// Aus „elf Behauptungen sind überholt" folgt nicht „in dieser Gattung
// stimmt nichts mehr". Zwei ausdrücklich geprüfte Sätze **gelten**, und
// sie stehen hier, damit der nächste Aufräumlauf sie nicht mit wegwischt.
void TestImplementationDocClaims::test_two_claims_of_the_same_genre_still_hold() {
    // `combat_field_implementation.md`: der Mapping-Eintrag der
    // Seeschlange bleibt bewusst UNRESOLVED -- als Fixture für
    // „Kampfgrafik unbekannt".
    String assets = _read("res://tests/test_combat_assets.gd"_s);
    assert_false(assets.is_empty(), "die Fixture-Suite muss es geben"_s);
    // `combat_attack_hit_animation_implementation.md`: mehrere Gegner
    // greifen weiterhin nacheinander an, nicht gleichzeitig. Das Original
    // kennt keine Sprites, also gibt es dort nichts Gleichzeitiges.
    assert_false(
        DirAccess::dir_exists_absolute("res://scripts/combat/rendering"_s), "es gibt weiterhin kein Renderer-Paket -- siehe Nr. 155"_s);
}

// Und die Probe: die Gattung selbst muss auffindbar bleiben. Ein Lauf,
// der „nichts zu prüfen" fände, wäre von einem kaputten Sucher nicht zu
// unterscheiden.
void TestImplementationDocClaims::test_the_implementation_document_genre_is_large_enough_to_matter() {
    Int count = 0;
    Ref<DirAccess> dir = DirAccess::open(DOCS);
    assert_true(dir != nullptr, "docs/ muss lesbar sein"_s);
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        if (!dir->current_is_dir() && entry.ends_with("_implementation.md"_s)) {
            count += 1;
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
    assert_true(count >= 40, "die Gattung umfasst mindestens vierzig Dokumente, gezählt %d"_s % count);
}

static const ClassBinder<TestImplementationDocClaims> binder_TestImplementationDocClaims(
    "TestImplementationDocClaims", "res://tests/test_implementation_doc_claims.gd", [](ClassInfo& c) {
        c.test(
            "test_the_two_self_contradicting_documents_carry_the_notice_at_the_stale_place",
            &TestImplementationDocClaims::test_the_two_self_contradicting_documents_carry_the_notice_at_the_stale_place);
        c.test(
            "test_the_map_wrap_applies_to_walking_and_to_flying",
            &TestImplementationDocClaims::test_the_map_wrap_applies_to_walking_and_to_flying);
        c.test("test_the_combat_screen_has_an_input_handler", &TestImplementationDocClaims::test_the_combat_screen_has_an_input_handler);
        c.test(
            "test_the_combat_map_loader_builds_its_own_templates",
            &TestImplementationDocClaims::test_the_combat_map_loader_builds_its_own_templates);
        c.test("test_spellcasting_enemies_take_their_turn", &TestImplementationDocClaims::test_spellcasting_enemies_take_their_turn);
        c.test(
            "test_the_hit_marker_knows_its_colour_variants", &TestImplementationDocClaims::test_the_hit_marker_knows_its_colour_variants);
        c.test(
            "test_the_status_panel_shows_running_spell_effects",
            &TestImplementationDocClaims::test_the_status_panel_shows_running_spell_effects);
        c.test("test_the_cursor_is_animated_not_blinking", &TestImplementationDocClaims::test_the_cursor_is_animated_not_blinking);
        c.test("test_the_training_system_exists", &TestImplementationDocClaims::test_the_training_system_exists);
        c.test("test_two_claims_of_the_same_genre_still_hold", &TestImplementationDocClaims::test_two_claims_of_the_same_genre_still_hold);
        c.test(
            "test_the_implementation_document_genre_is_large_enough_to_matter",
            &TestImplementationDocClaims::test_the_implementation_document_genre_is_large_enough_to_matter);
    });

}  // namespace ddd
