// Uebersetzt aus tests/test_existing_implementation_audit_claims.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_monster_stats.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Die vier Bestandsaudits sind Momentaufnahmen, keine Rueckstandsplaene
// (Abweichung Nr. 155).
//
// `docs/*_existing_implementation_audit.md` halten fest, was am Tag ihrer
// Entstehung (2026-08-03/04) da war und was nicht. Seither ist vieles davon
// gebaut worden -- nachgezogen wurde es nie, denn wer einen Punkt erledigt,
// hakt ihn dort ab, wo er ihn gebaut hat. Am 2026-08-21 wurden alle
// Rueckstandsbehauptungen der vier Dokumente an der Quelle nachgeprueft:
// **17 von ihnen sind ueberholt**, vier gelten unveraendert.
//
// Diese Suite haelt beide Seiten fest:
//
// - Die WIRKUNG jeder widerlegten Behauptung wird geprueft. Wer eine davon
//   zurueckbaut, macht diese Suite rot, statt das Dokument nachtraeglich
//   recht zu geben.
// - Die vier Behauptungen, die STIMMEN, werden ebenfalls geprueft. Das ist
//   das bewegliche Pruefmass: ohne sie wuerde die Suite auch dann gruen
//   bleiben, wenn jemand pauschal "in den Audits stimmt nichts mehr"
//   annimmt. Genau diese Pauschale waere der naechste Fehler.
// - Und die Gattung selbst: jedes neue `*_existing_implementation_audit.md`
//   braucht den Verfallsvermerk im Kopf.
class TestExistingImplementationAuditClaims : public McpTestSuite {
    DDD_CLASS(TestExistingImplementationAuditClaims, McpTestSuite)
public:
    inline static const String AUDIT_DOCS_DIRECTORY = "res://docs"_s;
    inline static const String AUDIT_DOCS_SUFFIX = "_existing_implementation_audit.md"_s;
    inline static const String SNAPSHOT_MARKER = "Momentaufnahme vom"_s;

    String suite_name() override;
    String _read(String path);
    PackedStringArray _audit_documents();
    void test_every_audit_document_carries_the_snapshot_notice();
    void test_the_central_audio_architecture_exists();
    void test_the_animated_cursor_is_wired_in_the_start_menu_and_character_creation();
    void test_the_productive_boot_chain_uses_the_original_intro();
    void test_the_scroller_and_the_graphics_of_the_intro_are_built();
    void test_the_dungeon_encounter_pool_is_not_empty();
    void test_a_roll_on_a_locked_index_still_yields_no_encounter();
    void test_all_thirty_two_dungeon_monsters_have_combat_values();
    void test_the_dungeon_encounter_service_no_longer_reads_the_world_catalogue();
    void test_the_dragon_lair_knows_the_off_target_message_and_the_posts();
    void test_the_weapon_hint_has_its_second_half();
    void test_the_rescue_demo_is_a_stepped_sequence();
    void test_the_king_pays_the_dragon_claw_reward();
    void test_the_round_timer_exists();
    void test_the_message_window_has_both_width_constants();
    void test_the_start_menu_has_pixel_assets_with_a_manifest();
    void test_the_pixel_comparison_tools_exist();
    void test_the_diagnostic_return_scene_field_is_still_unread();
    void test_there_is_still_no_message_prompt_state_model();
    void test_there_is_still_no_combat_rendering_package();
    void test_the_faulty_title_logo_is_still_unused();
    void _collect_mentions(String path, String needle, TypedArray<String> found);
};

String TestExistingImplementationAuditClaims::suite_name() {
    return "existing_implementation_audit_claims"_s;
}

String TestExistingImplementationAuditClaims::_read(String path) {
    return FileAccess::get_file_as_string(path);
}

PackedStringArray TestExistingImplementationAuditClaims::_audit_documents() {
    PackedStringArray found;
    Ref<DirAccess> dir = DirAccess::open(AUDIT_DOCS_DIRECTORY);
    if (dir == nullptr) {
        return found;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        if (!dir->current_is_dir() && entry.ends_with(AUDIT_DOCS_SUFFIX)) {
            found.append("%s/%s"_s % array({AUDIT_DOCS_DIRECTORY, entry}));
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
    found.sort();
    return found;
}

// Die Gattung. Ein Bestandsaudit ohne Verfallsvermerk liest sich wie eine
// Rueckstandsliste -- genau der Fehler, den Nr. 155 aufgeloest hat. Ein
// neues Audit ohne Vermerk macht diesen Test rot.
void TestExistingImplementationAuditClaims::test_every_audit_document_carries_the_snapshot_notice() {
    PackedStringArray documents = _audit_documents();
    assert_eq(documents.size(), 4, "Zahl der Bestandsaudits (bei einem neuen Dokument diese Suite ergaenzen)"_s);
    for (String path : documents) {
        assert_true(_read(path).contains(SNAPSHOT_MARKER), "%s traegt keinen Verfallsvermerk im Kopf"_s % path);
    }
}

// --------------------------------------------------------------------------
// boot_intro_existing_implementation_audit.md -- vier widerlegte Aussagen
// --------------------------------------------------------------------------

// Behauptung: "Zentrale Audioarchitektur -- existiert nicht
// (`scripts/audio/` ist leer/nicht vorhanden) -- fehlt vollstaendig".
void TestExistingImplementationAuditClaims::test_the_central_audio_architecture_exists() {
    assert_true(FileAccess::file_exists("res://scripts/audio/original_audio_controller.gd"_s), "OriginalAudioController"_s);
    assert_true(FileAccess::file_exists("res://scripts/audio/original_sound_effect_catalog.gd"_s), "Klangkatalog"_s);
    assert_true(FileAccess::file_exists("res://scripts/audio/sid_effect_renderer.gd"_s), "SID-Renderer"_s);
    // Und sie haengt am produktiven Vorspann, ist also nicht nur vorhanden.
    assert_true(
        _read("res://scripts/boot/original_intro_controller.gd"_s).contains("OriginalAudioController"_s),
        "Der Vorspann kennt den Audiocontroller nicht"_s);
}

// Behauptung: der animierte Cursor sei "nur im Ingame-Meldungsfenster
// verdrahtet, nicht in Boot/Intro/Startmenue/Charaktererstellung".
void TestExistingImplementationAuditClaims::test_the_animated_cursor_is_wired_in_the_start_menu_and_character_creation() {
    for (String scene_path :
         array_of<String>({"res://scenes/boot/start_menu.tscn"_s, "res://scenes/character/character_creation.tscn"_s})) {
        assert_true(_read(scene_path).contains("scripts/boot/start_menu_cursor.gd"_s), "%s hat keinen animierten Cursor"_s % scene_path);
    }
    // Das Meldungsfenster blinkt nicht mehr nur an/aus, es animiert.
    assert_true(
        _read("res://scripts/ui/ingame_screen.gd"_s).contains("animated_cursor_codepoint"_s),
        "Das Meldungsfenster benutzt die Cursoranimation nicht"_s);
}

// Behauptung: "Der produktive `IntroController` muss vollstaendig ersetzt
// werden (Stufe 15)" -- er ist ersetzt.
void TestExistingImplementationAuditClaims::test_the_productive_boot_chain_uses_the_original_intro() {
    String boot = _read("res://scripts/core/boot.gd"_s);
    assert_true(boot.contains("res://scenes/boot/original_intro.tscn"_s), "BootController laedt nicht die Originalintroszene"_s);
    assert_false(boot.contains("res://scenes/intro/intro.tscn"_s), "BootController haengt noch am Fanremake-Vorspann"_s);
}

// Behauptung im Fazit: "Die groesste echte Neurecherche betrifft Audio und
// die Laufschrift-Technik -- beide bislang nicht untersucht."
void TestExistingImplementationAuditClaims::test_the_scroller_and_the_graphics_of_the_intro_are_built() {
    assert_true(FileAccess::file_exists("res://scripts/boot/original_intro_scroller.gd"_s), "Laufschrift"_s);
    assert_true(FileAccess::file_exists("res://scripts/boot/original_intro_sparkle_star.gd"_s), "Funkelstern des Drachenbildes"_s);
    String intro = _read("res://scripts/boot/original_intro_controller.gd"_s);
    for (String node_name : array_of<String>({"Scroller"_s, "BackgroundGraphic"_s, "OverlayGraphic"_s})) {
        assert_true(intro.contains(node_name), "Der Vorspann kennt %s nicht"_s % node_name);
    }
}

// --------------------------------------------------------------------------
// combat_existing_implementation_audit.md -- drei widerlegte Aussagen
// --------------------------------------------------------------------------

// Behauptung (Abschnitt 7a, "kritischster Einzelbefund"): der
// Kandidatenfilter treffe auf keinen Eintrag zu, `build_encounter()`
// liefere immer `null`, und das sei "nicht in dieser Sitzung behoben".
//
// Auf einer Ebene, die alle 32 Indizes freischaltet, muss JEDER Wurf eine
// Begegnung ergeben.
void TestExistingImplementationAuditClaims::test_the_dungeon_encounter_pool_is_not_empty() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    Int built = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        rng->set_seed(seed_value);
        Ref<WorldEncounterData> encounter = DungeonEncounterService::build_encounter(8, nullptr, Vector2i::ZERO, rng);
        if (encounter != nullptr) {
            built += 1;
            assert_ne(encounter->enemy_name, ""_s, "Begegnung ohne Gegnernamen (Seed %d)"_s % seed_value);
        }
    }
    assert_eq(built, 200, "Auf Ebene 8 darf kein Wurf leer ausgehen"_s);
}

// Bewegliches Pruefmass zum Test darueber: der Pool darf nicht dadurch
// "nicht leer" sein, dass immer eine Begegnung kommt. Das Original
// verwirft einen Wurf auf eine noch nicht freigeschaltete ID ersatzlos
// (INT(Index/4) < Ebene, Zeile 240) -- auf Ebene 1 gilt das fuer 28 der
// 32 Indizes.
void TestExistingImplementationAuditClaims::test_a_roll_on_a_locked_index_still_yields_no_encounter() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    Int built = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        rng->set_seed(seed_value);
        if (DungeonEncounterService::build_encounter(1, nullptr, Vector2i::ZERO, rng) != nullptr) {
            built += 1;
        }
    }
    assert_gt(built, 0, "Auf Ebene 1 muessen die Indizes 0-3 durchkommen"_s);
    assert_true(built < 200, "Auf Ebene 1 duerfen die Indizes 4-31 NICHT durchkommen"_s);
}

// Behauptung: "20 von 32 bereits mit Kampfwerten vorhanden".
void TestExistingImplementationAuditClaims::test_all_thirty_two_dungeon_monsters_have_combat_values() {
    assert_eq(DungeonMonsterStats::MONSTER_COUNT, 32, "Zahl der Dungeonmonster"_s);
    for (Int index = 0; index < DungeonMonsterStats::MONSTER_COUNT; ++index) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        assert_false(stats.is_empty(), "Dungeonmonster %d ohne Kampfwerte"_s % index);
    }
}

// Behauptung: die Klasse greife auf `WorldEnemyCatalog`/`world_enemies.json`
// zu. Sie tut es nicht mehr -- das war die Ursache des leeren Pools.
void TestExistingImplementationAuditClaims::test_the_dungeon_encounter_service_no_longer_reads_the_world_catalogue() {
    String body = _read("res://scripts/dungeon3d/dungeon_encounter_service.gd"_s);
    String code_only = ""_s;
    for (String line : body.split("\n"_s)) {
        if (!line.strip_edges().begins_with("#"_s)) {
            code_only += line + "\n"_s;
        }
    }
    assert_false(code_only.contains("WorldEnemyCatalog"_s), "Der Dungeon zieht wieder den Weltkartenkatalog"_s);
    assert_true(code_only.contains("DungeonMonsterStats"_s), "DungeonMonsterStats"_s);
}

// --------------------------------------------------------------------------
// dragon_lair_existing_implementation_audit.md -- vier widerlegte Aussagen
// --------------------------------------------------------------------------

// Behauptung (3.1): die Fehlermeldung bei falscher Position koenne
// "strukturell nie auftreten", und die zwei Kettenpfosten seien "nicht
// modelliert".
void TestExistingImplementationAuditClaims::test_the_dragon_lair_knows_the_off_target_message_and_the_posts() {
    String combat = _read("res://scripts/dragon_lair/dragon_lair_combat_service.gd"_s);
    assert_true(combat.contains("MSG_OFF_TARGET"_s), "Fehlermeldung bei falscher Spalte"_s);
    String movement = _read("res://scripts/dragon_lair/dragon_lair_movement_service.gd"_s);
    assert_true(movement.contains("Pfosten"_s), "Kettenpfosten im Bewegungsdienst"_s);
}

// Behauptung (3.2): "Bestehender `MSG_WEAPON_HINT` zeigt nur den Basistext,
// nie die Zusatzzeile."
void TestExistingImplementationAuditClaims::test_the_weapon_hint_has_its_second_half() {
    String controller = _read("res://scripts/dragon_lair/dragon_lair_controller.gd"_s);
    assert_true(controller.contains("MSG_WEAPON_HINT_READY_APPEND"_s), "Zusatzzeile"_s);
    // Der Trennstrich gehoert dazu: Z. 5347 endet OHNE {13}, Z. 5348 haengt
    // an -- die Bildschirmzeile lautet "LEIDLICH. DU UM-".
    assert_true(controller.contains("\" DU UM-\""_s), "die angehaengte offene Zeile"_s);
}

// Behauptung (3.3): der Code fasse die Rettungsdemo "in einen einzigen
// `MSG_VICTORY`-Textblock" zusammen und verliere die schrittweise
// Praesentation.
void TestExistingImplementationAuditClaims::test_the_rescue_demo_is_a_stepped_sequence() {
    assert_true(FileAccess::file_exists("res://scripts/dragon_lair/sheila_rescue_sequence.gd"_s), "SheilaRescueSequence"_s);
    String sequence = _read("res://scripts/dragon_lair/sheila_rescue_sequence.gd"_s);
    // Das Original haelt in Z. 6020-6138 einundzwanzigmal an (GOSUB900).
    // Ein einziger Textblock haette keine Schritte.
    assert_gt(sequence.count("StepKind.TEXT"_s), 6, "Textbloecke der Rettungsdemo"_s);
}

// Behauptung (3.4): die Koenigsbelohnung von 1000 Gold sei "im bestehenden
// Code nicht vorhanden".
void TestExistingImplementationAuditClaims::test_the_king_pays_the_dragon_claw_reward() {
    assert_true(FileAccess::file_exists("res://scripts/kings/king_dragon_claw_reward_service.gd"_s), "KingDragonClawRewardService"_s);
}

// --------------------------------------------------------------------------
// start_ui_and_combat_existing_implementation_audit.md -- sechs widerlegte
// Aussagen
// --------------------------------------------------------------------------

// Behauptung (Abschnitt 7): 'grep -ri "round_timer|RoundTimer|auto.wait" --
// keine Treffer ... fehlt vollstaendig / nicht implementiert', und
// (Abschnitt 5) "Rundentimer-Kopplung: Keine".
void TestExistingImplementationAuditClaims::test_the_round_timer_exists() {
    assert_true(FileAccess::file_exists("res://scripts/turns/round_timer_service.gd"_s), "RoundTimerService"_s);
    assert_true(FileAccess::file_exists("res://scripts/turns/round_timer_state.gd"_s), "RoundTimerState"_s);
    assert_true(
        _read("res://scripts/ui/ingame_screen.gd"_s).contains("round_timer"_s)
            || _read("res://scripts/map/world_map_view.gd"_s).contains("RoundTimerService"_s),
        "Keine Kopplung des Timers an eine Spielschleife"_s);
}

// Behauptung (Abschnitt 5): "`MESSAGE_LOG_LINE_WIDTH = 15` -- eine einzige
// Konstante fuer alle Zeilen. Der Auftrag verlangt aber explizit zwei
// Konstanten ... Nicht erfuellt."
void TestExistingImplementationAuditClaims::test_the_message_window_has_both_width_constants() {
    assert_eq(IngameScreen::MESSAGE_LOG_LINE_WIDTH, 16, "Breite ohne Dreieck"_s);
    assert_eq(IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE, 15, "Breite mit Dreieck"_s);
    assert_eq(
        IngameScreen::MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE, IngameScreen::MESSAGE_LOG_LINE_WIDTH - 1,
        "Die Dreieckszeile ist exakt einen Zeichenplatz schmaler"_s);
}

// Behauptung (Abschnitt 1): Layout/Farben/Cursoranimation der Startseite
// seien "noch nicht pixelgenau mit VICE abgeglichen".
void TestExistingImplementationAuditClaims::test_the_start_menu_has_pixel_assets_with_a_manifest() {
    for (String asset_path : array_of<String>(
             {"res://assets/boot/start_menu/start_menu_background.png"_s, "res://assets/boot/start_menu/start_menu_cursor.png"_s,
              "res://assets/boot/start_menu/start_menu_manifest.json"_s})) {
        assert_true(FileAccess::file_exists(asset_path), asset_path);
    }
}

// Behauptung (Abschnitt 8): "`tools/compare_combat_reference_frames.py`,
// `tools/generate_combat_visual_diff.py` existieren nicht -- Stufe 33
// dieses Auftrags ist echte Neuentwicklung."
void TestExistingImplementationAuditClaims::test_the_pixel_comparison_tools_exist() {
    for (String tool_path :
         array_of<String>({"res://tools/compare_combat_reference_frames.py"_s, "res://tools/generate_combat_visual_diff.py"_s})) {
        assert_true(FileAccess::file_exists(tool_path), tool_path);
    }
}

// --------------------------------------------------------------------------
// Das bewegliche Pruefmass: was in den Audits WEITERHIN stimmt
// --------------------------------------------------------------------------
// Ohne diese vier Tests bliebe die Suite auch dann gruen, wenn jemand die
// Audits pauschal fuer erledigt erklaerte. Sie stimmen -- und zwar heute.

// `GameStateData.encounter_return_scene` wird geschrieben, aber von keiner
// Szenenentscheidung gelesen (combat-Audit Abschnitt 5).
void TestExistingImplementationAuditClaims::test_the_diagnostic_return_scene_field_is_still_unread() {
    TypedArray<String> readers;
    _collect_mentions("res://scripts"_s, "encounter_return_scene"_s, readers);
    assert_eq(
        readers, array({"scripts/core/game_state.gd"_s}),
        "encounter_return_scene hat einen Leser bekommen -- Audit Abschnitt 5 nachziehen"_s);
}

// Es gibt weiterhin kein zentrales Promptzustandsmodell
// (start_ui-Audit Abschnitt 5).
void TestExistingImplementationAuditClaims::test_there_is_still_no_message_prompt_state_model() {
    TypedArray<String> hits;
    _collect_mentions("res://scripts"_s, "MessagePromptState"_s, hits);
    assert_eq(hits, Array(), "MessagePromptState gebaut -- Audit Abschnitt 5 nachziehen"_s);
}

// `scripts/combat/rendering/` gibt es weiterhin nicht -- laut Audit selbst
// vermutlich auch nicht noetig, weil das Original keine Animationen hat
// (start_ui-Audit Abschnitt 8).
void TestExistingImplementationAuditClaims::test_there_is_still_no_combat_rendering_package() {
    assert_false(
        DirAccess::dir_exists_absolute("res://scripts/combat/rendering"_s),
        "scripts/combat/rendering/ gebaut -- Audit Abschnitt 8 nachziehen"_s);
}

// `title_screen_logo.png` ist weiterhin ein verwaistes Werkzeugergebnis
// (boot_intro-Audit Abschnitt 2).
void TestExistingImplementationAuditClaims::test_the_faulty_title_logo_is_still_unused() {
    TypedArray<String> users;
    _collect_mentions("res://scripts"_s, "title_screen_logo"_s, users);
    _collect_mentions("res://scenes"_s, "title_screen_logo"_s, users);
    assert_eq(users, Array(), "title_screen_logo.png wird benutzt -- Audit Abschnitt 2 nachziehen"_s);
}

void TestExistingImplementationAuditClaims::_collect_mentions(String path, String needle, TypedArray<String> found) {
    Ref<DirAccess> dir = DirAccess::open(path);
    if (dir == nullptr) {
        return;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        String full = "%s/%s"_s % array({path, entry});
        if (dir->current_is_dir()) {
            _collect_mentions(full, needle, found);
        } else if (entry.ends_with(".gd"_s) || entry.ends_with(".tscn"_s)) {
            if (_read(full).contains(needle)) {
                found.append(full.trim_prefix("res://"_s));
            }
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
    found.sort();
}

static const ClassBinder<TestExistingImplementationAuditClaims> binder_TestExistingImplementationAuditClaims(
    "TestExistingImplementationAuditClaims", "res://tests/test_existing_implementation_audit_claims.gd", [](ClassInfo& c) {
        c.test(
            "test_every_audit_document_carries_the_snapshot_notice",
            &TestExistingImplementationAuditClaims::test_every_audit_document_carries_the_snapshot_notice);
        c.test(
            "test_the_central_audio_architecture_exists",
            &TestExistingImplementationAuditClaims::test_the_central_audio_architecture_exists);
        c.test(
            "test_the_animated_cursor_is_wired_in_the_start_menu_and_character_creation",
            &TestExistingImplementationAuditClaims::test_the_animated_cursor_is_wired_in_the_start_menu_and_character_creation);
        c.test(
            "test_the_productive_boot_chain_uses_the_original_intro",
            &TestExistingImplementationAuditClaims::test_the_productive_boot_chain_uses_the_original_intro);
        c.test(
            "test_the_scroller_and_the_graphics_of_the_intro_are_built",
            &TestExistingImplementationAuditClaims::test_the_scroller_and_the_graphics_of_the_intro_are_built);
        c.test(
            "test_the_dungeon_encounter_pool_is_not_empty",
            &TestExistingImplementationAuditClaims::test_the_dungeon_encounter_pool_is_not_empty);
        c.test(
            "test_a_roll_on_a_locked_index_still_yields_no_encounter",
            &TestExistingImplementationAuditClaims::test_a_roll_on_a_locked_index_still_yields_no_encounter);
        c.test(
            "test_all_thirty_two_dungeon_monsters_have_combat_values",
            &TestExistingImplementationAuditClaims::test_all_thirty_two_dungeon_monsters_have_combat_values);
        c.test(
            "test_the_dungeon_encounter_service_no_longer_reads_the_world_catalogue",
            &TestExistingImplementationAuditClaims::test_the_dungeon_encounter_service_no_longer_reads_the_world_catalogue);
        c.test(
            "test_the_dragon_lair_knows_the_off_target_message_and_the_posts",
            &TestExistingImplementationAuditClaims::test_the_dragon_lair_knows_the_off_target_message_and_the_posts);
        c.test(
            "test_the_weapon_hint_has_its_second_half", &TestExistingImplementationAuditClaims::test_the_weapon_hint_has_its_second_half);
        c.test(
            "test_the_rescue_demo_is_a_stepped_sequence",
            &TestExistingImplementationAuditClaims::test_the_rescue_demo_is_a_stepped_sequence);
        c.test(
            "test_the_king_pays_the_dragon_claw_reward", &TestExistingImplementationAuditClaims::test_the_king_pays_the_dragon_claw_reward);
        c.test("test_the_round_timer_exists", &TestExistingImplementationAuditClaims::test_the_round_timer_exists);
        c.test(
            "test_the_message_window_has_both_width_constants",
            &TestExistingImplementationAuditClaims::test_the_message_window_has_both_width_constants);
        c.test(
            "test_the_start_menu_has_pixel_assets_with_a_manifest",
            &TestExistingImplementationAuditClaims::test_the_start_menu_has_pixel_assets_with_a_manifest);
        c.test("test_the_pixel_comparison_tools_exist", &TestExistingImplementationAuditClaims::test_the_pixel_comparison_tools_exist);
        c.test(
            "test_the_diagnostic_return_scene_field_is_still_unread",
            &TestExistingImplementationAuditClaims::test_the_diagnostic_return_scene_field_is_still_unread);
        c.test(
            "test_there_is_still_no_message_prompt_state_model",
            &TestExistingImplementationAuditClaims::test_there_is_still_no_message_prompt_state_model);
        c.test(
            "test_there_is_still_no_combat_rendering_package",
            &TestExistingImplementationAuditClaims::test_there_is_still_no_combat_rendering_package);
        c.test(
            "test_the_faulty_title_logo_is_still_unused",
            &TestExistingImplementationAuditClaims::test_the_faulty_title_logo_is_still_unused);
    });

}  // namespace ddd
