// Uebersetzt aus tests/test_inventory_overview.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/inventory_overview_menu.h"
#include "game/items/inventory_overview_page.h"
#include "game/items/inventory_overview_service.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/magic/ingredient_catalog.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/world_flag_catalog.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft die originalgetreue, schreibgeschuetzte Inventuranzeige
// (InventoryOverviewService/InventoryOverviewMenu, Taste "I").
// Quellen: `ddd.twna.prg` Z. 540-580 (Weltkarte/Taktikkampf) und
// `ddd.twnm.prg`/`ddd.twnp.prg` Z. 14000-14182 (Dungeon), siehe
// docs/inventory_overview_pages_analysis.md. Getrennt von
// test_inventory_menu.gd (interaktives Ausruesten, Tasten W/R).
//
// Die Erwartungen holen ihre Namen aus EquipmentCatalog/SpellCatalog/
// IngredientCatalog statt sie abzuschreiben -- geprueft wird die REGEL
// (welcher Eintrag mit welchem Buchstaben auf welcher Seite steht), nicht
// der Wortlaut der Katalogdaten.
class TestInventoryOverview : public McpTestSuite {
    DDD_CLASS(TestInventoryOverview, McpTestSuite)
public:
    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<CharacterData> _character();
    Ref<GameFlagState> _flag_state();
    Ref<QuestItemState> _quest_items();
    Ref<IngameScreen> _load_screen();
    Ref<InventoryOverviewPage> _page(TypedArray<Ref<InventoryOverviewPage>> pages, String page_id);
    void test_page_order_and_titles_match_original();
    void test_only_the_magic_weapons_page_has_no_colon();
    void test_no_page_overflows_the_ten_screen_rows();
    void test_worn_summary_for_default_character();
    void test_worn_summary_grammar_endings_for_equipped_character();
    void test_weapon_letters_run_through_all_four_pages();
    void test_magic_weapons_never_appear_on_another_page();
    void test_armor_page_always_lists_clothing_and_restarts_letters_at_a();
    void test_shields_page_has_no_letter_prefix();
    void test_empty_category_page_still_has_title_and_no_items();
    void test_spell_pages_split_white_and_black_and_keep_running_letters();
    void test_non_player_spell_id_never_appears();
    void test_ingredient_page_always_lists_all_eight_with_two_digits();
    void test_ingredient_order_follows_the_original_addresses();
    void test_misc_page_is_empty_without_state();
    void test_misc_page_lists_owned_items_in_original_order();
    void test_misc_page_shows_only_what_is_owned();
    void test_owning_the_shard_hides_the_dragon_claw_like_the_original();
    void test_torch_count_has_no_leading_zero();
    void test_misc_entry_is_recognised_from_either_source();
    void test_dungeon_variant_has_its_own_two_texts();
    void test_both_variants_differ_only_in_those_two_texts();
    void test_overview_replaces_status_panel_and_restores_it_on_close();
    void test_any_key_advances_pages_and_closes_after_last_page();
    void test_rendered_page_has_a_blank_line_below_the_title();
    void test_closed_signal_emitted_once_on_close();
    Ref<CharacterData> _full_character();
    void _grant_all_misc_items(Ref<GameFlagState> flags, Ref<QuestItemState> items);
    Ref<InputEventKey> _key_event(Int keycode);
};

String TestInventoryOverview::suite_name() {
    return "inventory_overview"_s;
}

Ref<SceneTree> TestInventoryOverview::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

// Realistische Grundwerte (siehe test_inventory_menu.gd fuer die
// Begruendung, warum reset_for_tests() allein nicht genuegt).
Ref<CharacterData> TestInventoryOverview::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->strength = 15;
    character->dexterity = 15;
    return character;
}

Ref<GameFlagState> TestInventoryOverview::_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    Ref<GameFlagState> state = make<GameFlagState>();
    assert_true(state->configure(catalog), state->last_error);
    return state;
}

Ref<QuestItemState> TestInventoryOverview::_quest_items() {
    Ref<QuestItemState> state = make<QuestItemState>();
    assert_true(state->load_default(), state->last_error);
    return state;
}

Ref<IngameScreen> TestInventoryOverview::_load_screen() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    Ref<IngameScreen> scene = cast<IngameScreen>(packed_scene->instantiate());
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

// Liefert bei einer fehlenden Seite eine leere Ersatzseite statt `null` --
// eine Nullreferenz wuerde den ganzen Suitenlauf abbrechen, statt nur
// diesen einen Test scheitern zu lassen.
Ref<InventoryOverviewPage> TestInventoryOverview::_page(TypedArray<Ref<InventoryOverviewPage>> pages, String page_id) {
    for (Ref<InventoryOverviewPage> page : pages) {
        if (page->page_id == page_id) {
            return page;
        }
    }
    assert_true(false, "Seite fehlt: %s"_s % page_id);
    return make<InventoryOverviewPage>();
}

// --- Seitenfolge ------------------------------------------------------

// Elf Seiten, nicht sechs: die Satzseite plus zehn Listenseiten. Die
// Reihenfolge ist die Druckreihenfolge von twna Z. 540-565.
void TestInventoryOverview::test_page_order_and_titles_match_original() {
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(_character());
    assert_eq(pages.size(), 11);
    TypedArray<String> ids;
    TypedArray<String> titles;
    for (Ref<InventoryOverviewPage> page : pages) {
        ids.append(page->page_id);
        titles.append(page->title);
    }
    assert_eq(
        ids, array_of<String>(
                 {"worn_summary"_s, "one_handed_weapons"_s, "two_handed_weapons"_s, "ranged_weapons"_s, "magic_weapons"_s, "armor"_s,
                  "shields"_s, "white_magic"_s, "black_magic"_s, "ingredients"_s, "misc"_s}));
    assert_eq(
        titles, array_of<String>(
                    {""_s, "EINHANDWAFFEN:"_s, "ZWEIHANDWAFFEN:"_s, "FERNWAFFEN:"_s, "MAGISCHE WAFFEN"_s, "RÜSTUNGEN:"_s, "SCHILDE:"_s,
                     "WEISSE MAGIE:"_s, "SCHWARZE MAGIE:"_s, "INGREDIENZEN:"_s, "SONSTIGES:"_s}));
}

// Genau eine Ueberschrift steht ohne Doppelpunkt -- byteweise geprueft in
// twna (@23969) und twnm (@18944).
void TestInventoryOverview::test_only_the_magic_weapons_page_has_no_colon() {
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(_character());
    for (Ref<InventoryOverviewPage> page : pages) {
        if (page->page_id == "worn_summary"_s) {
            assert_eq(page->title, ""_s);
        } else if (page->page_id == "magic_weapons"_s) {
            assert_false(page->title.ends_with(":"_s), "MAGISCHE WAFFEN steht ohne Doppelpunkt"_s);
        } else {
            assert_true(page->title.ends_with(":"_s), "%s braucht einen Doppelpunkt"_s % page->page_id);
        }
    }
}

// Jede Seite muss in die zehn Zeilen des rechten Fensters passen
// (GOSUB567 loescht I=2..11): Ueberschrift + Leerzeile + hoechstens acht
// Eintraege. Geprueft mit einem Charakter, der ALLES besitzt.
void TestInventoryOverview::test_no_page_overflows_the_ten_screen_rows() {
    Ref<CharacterData> character = _full_character();
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> items = _quest_items();
    _grant_all_misc_items(flags, items);
    for (Ref<InventoryOverviewPage> page : InventoryOverviewService::build_pages(character, flags, items)) {
        Int rows = page->lines.size();
        if (page->title != ""_s) {
            rows += 2;
        }
        assert_true(rows <= 10, "%s belegt %d Zeilen"_s % array({page->page_id, rows}));
    }
}

// --- Satzseite --------------------------------------------------------

// Originaltext Z. 569-580: Startzustand (HAENDE/KLEIDUNG/kein Schild).
void TestInventoryOverview::test_worn_summary_for_default_character() {
    TypedArray<String> lines = InventoryOverviewService::build_pages(_character())[0]->lines;
    assert_eq(
        lines, array_of<String>(
                   {"DU TRÄGST DEINE"_s, "KLEIDUNG."_s, "ALS WAFFE HAST"_s, "DU JETZT DEINE"_s, EquipmentCatalog::get_weapon(0)->item_name,
                    "BEREIT."_s, "DU BENUTZT ABER"_s, "KEINEN SCHILD."_s}));
}

// Grammatik-Endungen Z. 570-572 (Ruestung, unbestimmter Artikel) und
// Z. 574-576 (Waffe, "DEIN...") -- Stichprobe je grammatischem Geschlecht.
void TestInventoryOverview::test_worn_summary_grammar_endings_for_equipped_character() {
    Ref<CharacterData> character = _character();
    character->owned_armor_ids = array_of<Int>({
        1  // WAFFENROCK -- maskulin ("EINEN")
    });
    character->equipped_armor_id = 1;
    character->owned_weapon_ids = array_of<Int>({
        6  // MORGENSTERN -- maskulin ("DEINEN")
    });
    character->equipped_weapon_id = 6;
    character->owned_shield_ids = array_of<Int>({
        1  // GROSSER SCHILD
    });
    character->equipped_shield_id = 1;
    TypedArray<String> lines = InventoryOverviewService::build_pages(character)[0]->lines;
    assert_eq(lines[0], "DU TRÄGST DEINE"_s);
    assert_eq(lines[1], "KLEIDUNG UND"_s);
    assert_eq(lines[2], "DARÜBER EINEN"_s);
    assert_true(lines[3].ends_with("."_s), "der Ruestungsname schliesst den Satz ab"_s);
    assert_eq(lines[4], "ALS WAFFE HAST"_s);
    assert_eq(lines[5], "DU JETZT DEINEN"_s);
    assert_eq(lines[7], "BEREIT."_s);
    assert_eq(lines[8], "DU BENUTZT DEN"_s);
    assert_eq(lines[9], "GROSSEN SCHILD."_s);
    assert_eq(lines.size(), 10, "mit Ruestung sind es genau die zehn Originalzeilen"_s);
    character->owned_armor_ids = array_of<Int>({
        2  // LEDERRÜSTUNG -- feminin ("EINE")
    });
    character->equipped_armor_id = 2;
    character->owned_weapon_ids = array_of<Int>({
        1  // MESSER -- neutral ("DEIN")
    });
    character->equipped_weapon_id = 1;
    character->owned_shield_ids = array_of<Int>({
        0  // KLEINER SCHILD
    });
    character->equipped_shield_id = 0;
    lines = InventoryOverviewService::build_pages(character)[0]->lines;
    assert_eq(lines[2], "DARÜBER EINE"_s);
    assert_eq(lines[5], "DU JETZT DEIN"_s);
    assert_eq(lines[9], "KLEINEN SCHILD."_s);
    character->owned_armor_ids = array_of<Int>({
        3  // KETTENHEMD -- neutral ("EIN")
    });
    character->equipped_armor_id = 3;
    lines = InventoryOverviewService::build_pages(character)[0]->lines;
    assert_eq(lines[2], "DARÜBER EIN"_s);
}

// --- Ausruestungsseiten ------------------------------------------------

// Original-Buchstabenpraefix CHR$(J+65): der Buchstabe zaehlt ueber ALLE
// Waffenseiten hinweg durch (A-G, H-K, L-P, Q-S), er faengt nicht je Seite
// neu an. "HAENDE" ist immer gelistet (permanente Grundausstattung, `ORJ=0`).
void TestInventoryOverview::test_weapon_letters_run_through_all_four_pages() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({2, 8, 13, 17});
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(character);
    [&] {
        const TypedArray<String> part1 = _page(pages, "one_handed_weapons"_s)->lines;
        const TypedArray<String> part2 = array_of<String>(
            {"A %s"_s % EquipmentCatalog::get_weapon(0)->item_name, "C %s"_s % EquipmentCatalog::get_weapon(2)->item_name});
        return assert_eq(part1, part2);
    }();
    [&] {
        const TypedArray<String> part1 = _page(pages, "two_handed_weapons"_s)->lines;
        const TypedArray<String> part2 = array_of<String>({"I %s"_s % EquipmentCatalog::get_weapon(8)->item_name});
        return assert_eq(part1, part2);
    }();
    [&] {
        const TypedArray<String> part1 = _page(pages, "ranged_weapons"_s)->lines;
        const TypedArray<String> part2 = array_of<String>({"N %s"_s % EquipmentCatalog::get_weapon(13)->item_name});
        return assert_eq(part1, part2);
    }();
    [&] {
        const TypedArray<String> part1 = _page(pages, "magic_weapons"_s)->lines;
        const TypedArray<String> part2 = array_of<String>({"R %s"_s % EquipmentCatalog::get_weapon(17)->item_name});
        return assert_eq(part1, part2);
    }();
}

// Z. 543/14060-14070: Index 16-18 sind eine EIGENE Seite. Der Port ordnete
// sie frueher nach Grip in EINHANDWAFFEN/FERNWAFFEN ein -- diese
// Vereinfachung ist zurueckgenommen, und dieser Test haelt sie fest.
void TestInventoryOverview::test_magic_weapons_never_appear_on_another_page() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({16, 17, 18});
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(character);
    assert_eq(_page(pages, "magic_weapons"_s)->lines.size(), 3);
    for (String page_id : array_of<String>({"one_handed_weapons"_s, "two_handed_weapons"_s, "ranged_weapons"_s})) {
        for (String line : _page(pages, page_id)->lines) {
            for (Int index : array_of<Int>({16, 17, 18})) {
                assert_false(
                    line.ends_with(EquipmentCatalog::get_weapon(index)->item_name), "%s gehoert nicht auf %s"_s % array({line, page_id}));
            }
        }
    }
}

// Z. 544: `ORJ=19` -- KLEIDUNG steht immer in der Liste, und die
// Ruestungsbuchstaben fangen wieder bei A an (Original CHR$(J+46)).
void TestInventoryOverview::test_armor_page_always_lists_clothing_and_restarts_letters_at_a() {
    Ref<CharacterData> character = _character();
    character->owned_armor_ids = array_of<Int>({5});
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(character), "armor"_s)->lines;
    assert_eq(
        lines,
        array_of<String>({"A %s"_s % EquipmentCatalog::get_armor(0)->item_name, "F %s"_s % EquipmentCatalog::get_armor(5)->item_name}));
}

// Z. 545: Schilde werden ohne Buchstabe gelistet -- die einzige
// Ausruestungsseite ohne Praefix.
void TestInventoryOverview::test_shields_page_has_no_letter_prefix() {
    Ref<CharacterData> character = _character();
    character->owned_shield_ids = array_of<Int>({0});
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(character), "shields"_s)->lines;
    assert_eq(lines, array_of<String>({EquipmentCatalog::get_shield(0)->item_name}));
}

// Leere Kategorien zeigen trotzdem ihre Ueberschrift -- das Original
// blaettert immer durch alle Seiten, auch ohne Eintraege.
void TestInventoryOverview::test_empty_category_page_still_has_title_and_no_items() {
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(_character());
    assert_eq(_page(pages, "two_handed_weapons"_s)->title, "ZWEIHANDWAFFEN:"_s);
    assert_true(_page(pages, "two_handed_weapons"_s)->lines.is_empty());
}

// --- Zauberseiten ------------------------------------------------------

// Z. 546/547: J=0..7 weiss, J=8..15 schwarz, jeweils `PEEK(49304+J)` und
// `CHR$(J+65)` -- der Buchstabe laeuft ueber beide Seiten von A bis P durch.
void TestInventoryOverview::test_spell_pages_split_white_and_black_and_keep_running_letters() {
    Ref<CharacterData> character = _character();
    character->known_spell_ids = array_of<Int>({1, 8, 9, 16});
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(character);
    [&] {
        const TypedArray<String> part1 = _page(pages, "white_magic"_s)->lines;
        const TypedArray<String> part2 =
            array_of<String>({"A %s"_s % SpellCatalog::get_spell(1)->display_name, "H %s"_s % SpellCatalog::get_spell(8)->display_name});
        return assert_eq(part1, part2);
    }();
    [&] {
        const TypedArray<String> part1 = _page(pages, "black_magic"_s)->lines;
        const TypedArray<String> part2 =
            array_of<String>({"I %s"_s % SpellCatalog::get_spell(9)->display_name, "P %s"_s % SpellCatalog::get_spell(16)->display_name});
        return assert_eq(part1, part2);
    }();
}

// Der Gegner-Betaeubungszauber (ID 100) ist kein Spielerzauber und darf
// auch dann auf keiner Seite auftauchen, wenn er im Charakter steht.
void TestInventoryOverview::test_non_player_spell_id_never_appears() {
    Ref<CharacterData> character = _character();
    character->known_spell_ids = array_of<Int>({SpellCatalog::ENEMY_STUN_SPELL_ID});
    TypedArray<Ref<InventoryOverviewPage>> pages = InventoryOverviewService::build_pages(character);
    assert_true(_page(pages, "white_magic"_s)->lines.is_empty());
    assert_true(_page(pages, "black_magic"_s)->lines.is_empty());
}

// --- Ingredienzen ------------------------------------------------------

// Z. 548: die Seite hat KEINE Besitzbedingung -- alle acht Zutaten stehen
// immer da, auch mit Menge 0. Ueberschrift + Leerzeile + acht Eintraege
// fuellen die zehn Zeilen des Kastens exakt aus.
void TestInventoryOverview::test_ingredient_page_always_lists_all_eight_with_two_digits() {
    Ref<CharacterData> character = _character();
    character->set_ingredient_quantity(0, 0);
    character->set_ingredient_quantity(1, 7);
    character->set_ingredient_quantity(7, 99);
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(character), "ingredients"_s)->lines;
    assert_eq(lines.size(), IngredientCatalog::INGREDIENT_COUNT);
    assert_eq(lines[0], "00 %s"_s % IngredientCatalog::get_ingredient_name(0));
    assert_eq(lines[1], "07 %s"_s % IngredientCatalog::get_ingredient_name(1));
    assert_eq(lines[7], "99 %s"_s % IngredientCatalog::get_ingredient_name(7));
    for (String line : lines) {
        assert_true(line.substr(0, 2).is_valid_int(), "jede Menge ist zweistellig: %s"_s % line);
        assert_eq(line[2], " "_s);
    }
}

// Die Reihenfolge ist die Reihenfolge der Adressen 49336..49343, nicht
// alphabetisch.
void TestInventoryOverview::test_ingredient_order_follows_the_original_addresses() {
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(_character()), "ingredients"_s)->lines;
    for (Int ingredient_id = 0; ingredient_id < IngredientCatalog::INGREDIENT_COUNT; ++ingredient_id) {
        assert_true(
            lines[ingredient_id].ends_with(IngredientCatalog::get_ingredient_name(ingredient_id)),
            "Platz %d gehoert %s"_s % array({ingredient_id, IngredientCatalog::get_ingredient_name(ingredient_id)}));
    }
}

// --- Sonstiges ---------------------------------------------------------

// Ohne Flaggen-/Questzustand bleibt die Seite leer -- kein Absturz, kein
// erfundener Eintrag.
void TestInventoryOverview::test_misc_page_is_empty_without_state() {
    Ref<InventoryOverviewPage> page = _page(InventoryOverviewService::build_pages(_character()), "misc"_s);
    assert_eq(page->title, "SONSTIGES:"_s);
    assert_true(page->lines.is_empty());
}

// Z. 549-565: die Reihenfolge steht fest und ist NICHT die der Adressen.
// Geprueft ohne Splitter, damit der Sprungfehler (naechster Test) die
// Drachenkralle nicht verschluckt.
void TestInventoryOverview::test_misc_page_lists_owned_items_in_original_order() {
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> items = _quest_items();
    _grant_all_misc_items(flags, items);
    items->consume_quest_item("crystal_shard"_s);
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(_character(), flags, items), "misc"_s)->lines;
    assert_eq(
        lines, array_of<String>(
                   {"DRACHENKRALLE"_s, "GLASFLÖTE"_s, "FEUERRING"_s, "EICHENDOLCH"_s, "KOMPASS"_s, "SEXTANT"_s, "LAMPE"_s, "3 FACKELN"_s}));
}

// Nur Vorhandenes wird gelistet.
void TestInventoryOverview::test_misc_page_shows_only_what_is_owned() {
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> items = _quest_items();
    flags->set_flag("original_49347_sextant_obtained"_s, true);
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(_character(), flags, items), "misc"_s)->lines;
    assert_eq(lines, array_of<String>({"SEXTANT"_s}));
}

// ORIGINALFEHLER, bewusst nachgebaut: Z. 549 endet auf `GOTO552` statt
// `GOTO550` (Dungeon: Z. 14152 `GOTO14155` statt `GOTO14153`) und
// ueberspringt die Drachenkrallen-Pruefung. Wer den Splitter hat, sieht die
// Drachenkralle nie -- egal ob er sie besitzt.
void TestInventoryOverview::test_owning_the_shard_hides_the_dragon_claw_like_the_original() {
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> items = _quest_items();
    _grant_all_misc_items(flags, items);
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(_character(), flags, items), "misc"_s)->lines;
    assert_true(lines.has("SPLITTER"_s));
    assert_false(lines.has("DRACHENKRALLE"_s), "der Sprungfehler des Originals verschluckt sie"_s);
    assert_true(lines.has("GLASFLÖTE"_s), "die Kette laeuft danach normal weiter"_s);
}

// Z. 565: die Fackelzahl steht OHNE fuehrende Null vor dem Wort -- anders
// als die zweistelligen Ingredienzenmengen.
void TestInventoryOverview::test_torch_count_has_no_leading_zero() {
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> items = _quest_items();
    flags->set_value("original_49356_fackel_count"_s, 7);
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(_character(), flags, items), "misc"_s)->lines;
    assert_eq(lines, array_of<String>({"7 FACKELN"_s}));
    flags->set_value("original_49356_fackel_count"_s, 0);
    lines = _page(InventoryOverviewService::build_pages(_character(), flags, items), "misc"_s)->lines;
    assert_true(lines.is_empty(), "ohne Fackeln steht die Zeile gar nicht da"_s);
}

// Der Port setzt bei manchen Gegenstaenden die Weltflagge, bei manchen den
// Questgegenstand und bei manchen beides. Die Anzeige muss jede der
// Quellen allein erkennen.
void TestInventoryOverview::test_misc_entry_is_recognised_from_either_source() {
    Ref<QuestItemState> items_only = _quest_items();
    items_only->grant_quest_item("glass_flute"_s);
    TypedArray<String> lines = _page(InventoryOverviewService::build_pages(_character(), nullptr, items_only), "misc"_s)->lines;
    assert_eq(lines, array_of<String>({"GLASFLÖTE"_s}));
    Ref<GameFlagState> flags_only = _flag_state();
    flags_only->set_flag("original_49350_glass_flute_obtained"_s, true);
    lines = _page(InventoryOverviewService::build_pages(_character(), flags_only, nullptr), "misc"_s)->lines;
    assert_eq(lines, array_of<String>({"GLASFLÖTE"_s}));
}

// --- Dungeonfassung ----------------------------------------------------

// twnm/twnp fuehren eine eigene Kopie des Unterprogramms mit zwei
// abweichenden Texten. Beide byteweise geprueft (twna @24482
// "INGREDIENZEN:" gegen twnm @19504 "INGREDENZIEN:"; twna @25341
// "ALS WAFFE HAST" gegen twnm @20432 "ALS WAFFE HÄLST").
void TestInventoryOverview::test_dungeon_variant_has_its_own_two_texts() {
    TypedArray<Ref<InventoryOverviewPage>> world =
        InventoryOverviewService::build_pages(_character(), nullptr, nullptr, InventoryOverviewService::VARIANT_WORLD());
    TypedArray<Ref<InventoryOverviewPage>> dungeon =
        InventoryOverviewService::build_pages(_character(), nullptr, nullptr, InventoryOverviewService::VARIANT_DUNGEON());
    assert_eq(_page(world, "ingredients"_s)->title, "INGREDIENZEN:"_s);
    assert_eq(_page(dungeon, "ingredients"_s)->title, "INGREDENZIEN:"_s);
    assert_true(world[0]->lines.has("ALS WAFFE HAST"_s));
    assert_true(dungeon[0]->lines.has("ALS WAFFE HÄLST"_s));
}

// Alles Uebrige ist zwischen beiden Fassungen gleich -- der Test wuerde
// anschlagen, wenn eine kuenftige Aenderung nur eine Fassung traefe.
void TestInventoryOverview::test_both_variants_differ_only_in_those_two_texts() {
    Ref<CharacterData> character = _full_character();
    Ref<GameFlagState> flags = _flag_state();
    Ref<QuestItemState> items = _quest_items();
    _grant_all_misc_items(flags, items);
    TypedArray<Ref<InventoryOverviewPage>> world =
        InventoryOverviewService::build_pages(character, flags, items, InventoryOverviewService::VARIANT_WORLD());
    TypedArray<Ref<InventoryOverviewPage>> dungeon =
        InventoryOverviewService::build_pages(character, flags, items, InventoryOverviewService::VARIANT_DUNGEON());
    assert_eq(world.size(), dungeon.size());
    Int differences = 0;
    for (Int index = 0, index_end = world.size(); index < index_end; ++index) {
        if (world[index]->title != dungeon[index]->title) {
            differences += 1;
        }
        for (Int line_index = 0, line_index_end = world[index]->lines.size(); line_index < line_index_end; ++line_index) {
            if (world[index]->lines[line_index] != dungeon[index]->lines[line_index]) {
                differences += 1;
            }
        }
    }
    assert_eq(differences, 2);
}

// --- Menuesteuerung ----------------------------------------------------

// Die Anzeige ersetzt die Statuswerte im rechten Fenster, nicht den
// 12-Zeilen-Textbereich, und stellt sie beim Schliessen wieder her.
void TestInventoryOverview::test_overview_replaces_status_panel_and_restores_it_on_close() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<Control> status_container = screen->get_status_panel_container();
    Ref<Control> overview_container = cast<Control>(screen->get_node("ContentRoot/InventoryOverviewContainer"_s));
    Ref<DddBitmapLabel> message_label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    String message_before = message_label->text;
    Ref<InventoryOverviewMenu> overview = make<InventoryOverviewMenu>();
    overview->open(screen, _character());
    assert_false(status_container->visible, "Statuswerte muessen waehrend der Anzeige verdeckt sein"_s);
    assert_true(overview_container->visible);
    assert_eq(message_label->text, message_before, "Inventuranzeige darf den 12-Zeilen-Textbereich nicht veraendern"_s);
    while (overview->is_open) {
        overview->handle_input(_key_event(KEY_SPACE));
    }
    assert_true(status_container->visible, "Statusbereich muss nach dem Schliessen vollstaendig wiederhergestellt sein"_s);
    assert_false(overview_container->visible);
    screen->queue_free();
}

// Original: "beliebige Taste" (`POKE198,0:WAIT198,1`) schaltet weiter --
// genau ein Tastendruck je Seite, elf insgesamt.
void TestInventoryOverview::test_any_key_advances_pages_and_closes_after_last_page() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<InventoryOverviewMenu> overview = make<InventoryOverviewMenu>();
    overview->open(screen, _character());
    assert_true(overview->is_open);
    Int presses = 0;
    while (overview->is_open) {
        overview->handle_input(_key_event(KEY_A));
        presses += 1;
    }
    assert_eq(presses, 11, "elf Seiten, elf Tastendruecke"_s);
    screen->queue_free();
}

// Zwischen Ueberschrift und erstem Eintrag steht eine Leerzeile (Z. 541:
// Ueberschrift auf I=2, Eintragsschleife erhoeht I vor dem ersten Druck
// auf 4). Die Satzseite hat weder Ueberschrift noch Leerzeile.
void TestInventoryOverview::test_rendered_page_has_a_blank_line_below_the_title() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<DddBitmapLabel> body_label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/InventoryOverviewContainer/BodyLabel"_s));
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({2});
    Ref<InventoryOverviewMenu> overview = make<InventoryOverviewMenu>();
    overview->open(screen, character);
    assert_false(body_label->text.contains("\n\n"_s), "die Satzseite hat keine Leerzeile"_s);
    overview->handle_input(_key_event(KEY_SPACE));
    PackedStringArray lines = body_label->text.split("\n"_s);
    assert_eq(lines[0], "EINHANDWAFFEN:"_s);
    assert_eq(lines[1], ""_s);
    assert_eq(lines[2], "A %s"_s % EquipmentCatalog::get_weapon(0)->item_name);
    while (overview->is_open) {
        overview->handle_input(_key_event(KEY_SPACE));
    }
    screen->queue_free();
}

void TestInventoryOverview::test_closed_signal_emitted_once_on_close() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<InventoryOverviewMenu> overview = make<InventoryOverviewMenu>();
    // Array statt int als Zaehler -- GDScript-Lambdas erfassen lokale
    // Werttypen wie int als Kopie, Referenztypen wie Array dagegen als
    // Referenz auf dasselbe Objekt.
    Array closed_count = array({0});
    overview->closed.connect(lambda(this, [=, this]() mutable -> void { closed_count.set(0, closed_count[0] + 1); }));
    overview->open(screen, _character());
    while (overview->is_open) {
        overview->handle_input(_key_event(KEY_SPACE));
    }
    assert_eq(closed_count[0], 1);
    screen->queue_free();
}

// --- Hilfen ------------------------------------------------------------

// Ein Charakter, der jede Waffe, jede Ruestung, jeden Schild, jeden Zauber
// und volle Zutatenvorraete besitzt -- fuer die Grenzfaelle der Seitenhoehe.
Ref<CharacterData> TestInventoryOverview::_full_character() {
    Ref<CharacterData> character = _character();
    for (Ref<WeaponData> weapon : EquipmentCatalog::get_all_weapons()) {
        character->owned_weapon_ids.append(weapon->index);
    }
    for (Ref<ArmorData> armor : EquipmentCatalog::get_all_armor()) {
        character->owned_armor_ids.append(armor->index);
    }
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        character->owned_shield_ids.append(shield->index);
    }
    for (Int spell_id = 1; spell_id < 17; ++spell_id) {
        character->known_spell_ids.append(spell_id);
    }
    for (Int ingredient_id = 0; ingredient_id < IngredientCatalog::INGREDIENT_COUNT; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 99);
    }
    return character;
}

void TestInventoryOverview::_grant_all_misc_items(Ref<GameFlagState> flags, Ref<QuestItemState> items) {
    items->grant_quest_item("crystal_shard"_s);
    items->grant_quest_item("dragon_claw"_s);
    flags->set_flag("original_49358_dragon_claw_obtained_from_princess"_s, true);
    flags->set_flag("original_49350_glass_flute_obtained"_s, true);
    flags->set_flag("original_49348_feuerring_obtained"_s, true);
    flags->set_flag("original_49349_eichendolch_obtained"_s, true);
    flags->set_flag("original_49354_kompass_obtained"_s, true);
    flags->set_flag("original_49347_sextant_obtained"_s, true);
    flags->set_flag("original_49355_lampe_obtained"_s, true);
    flags->set_value("original_49356_fackel_count"_s, 3);
}

Ref<InputEventKey> TestInventoryOverview::_key_event(Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    return event;
}

static const ClassBinder<TestInventoryOverview> binder_TestInventoryOverview(
    "TestInventoryOverview", "res://tests/test_inventory_overview.gd", [](ClassInfo& c) {
        c.test("test_page_order_and_titles_match_original", &TestInventoryOverview::test_page_order_and_titles_match_original);
        c.test("test_only_the_magic_weapons_page_has_no_colon", &TestInventoryOverview::test_only_the_magic_weapons_page_has_no_colon);
        c.test("test_no_page_overflows_the_ten_screen_rows", &TestInventoryOverview::test_no_page_overflows_the_ten_screen_rows);
        c.test("test_worn_summary_for_default_character", &TestInventoryOverview::test_worn_summary_for_default_character);
        c.test(
            "test_worn_summary_grammar_endings_for_equipped_character",
            &TestInventoryOverview::test_worn_summary_grammar_endings_for_equipped_character);
        c.test("test_weapon_letters_run_through_all_four_pages", &TestInventoryOverview::test_weapon_letters_run_through_all_four_pages);
        c.test("test_magic_weapons_never_appear_on_another_page", &TestInventoryOverview::test_magic_weapons_never_appear_on_another_page);
        c.test(
            "test_armor_page_always_lists_clothing_and_restarts_letters_at_a",
            &TestInventoryOverview::test_armor_page_always_lists_clothing_and_restarts_letters_at_a);
        c.test("test_shields_page_has_no_letter_prefix", &TestInventoryOverview::test_shields_page_has_no_letter_prefix);
        c.test(
            "test_empty_category_page_still_has_title_and_no_items",
            &TestInventoryOverview::test_empty_category_page_still_has_title_and_no_items);
        c.test(
            "test_spell_pages_split_white_and_black_and_keep_running_letters",
            &TestInventoryOverview::test_spell_pages_split_white_and_black_and_keep_running_letters);
        c.test("test_non_player_spell_id_never_appears", &TestInventoryOverview::test_non_player_spell_id_never_appears);
        c.test(
            "test_ingredient_page_always_lists_all_eight_with_two_digits",
            &TestInventoryOverview::test_ingredient_page_always_lists_all_eight_with_two_digits);
        c.test(
            "test_ingredient_order_follows_the_original_addresses",
            &TestInventoryOverview::test_ingredient_order_follows_the_original_addresses);
        c.test("test_misc_page_is_empty_without_state", &TestInventoryOverview::test_misc_page_is_empty_without_state);
        c.test(
            "test_misc_page_lists_owned_items_in_original_order",
            &TestInventoryOverview::test_misc_page_lists_owned_items_in_original_order);
        c.test("test_misc_page_shows_only_what_is_owned", &TestInventoryOverview::test_misc_page_shows_only_what_is_owned);
        c.test(
            "test_owning_the_shard_hides_the_dragon_claw_like_the_original",
            &TestInventoryOverview::test_owning_the_shard_hides_the_dragon_claw_like_the_original);
        c.test("test_torch_count_has_no_leading_zero", &TestInventoryOverview::test_torch_count_has_no_leading_zero);
        c.test(
            "test_misc_entry_is_recognised_from_either_source", &TestInventoryOverview::test_misc_entry_is_recognised_from_either_source);
        c.test("test_dungeon_variant_has_its_own_two_texts", &TestInventoryOverview::test_dungeon_variant_has_its_own_two_texts);
        c.test(
            "test_both_variants_differ_only_in_those_two_texts", &TestInventoryOverview::test_both_variants_differ_only_in_those_two_texts);
        c.test(
            "test_overview_replaces_status_panel_and_restores_it_on_close",
            &TestInventoryOverview::test_overview_replaces_status_panel_and_restores_it_on_close);
        c.test(
            "test_any_key_advances_pages_and_closes_after_last_page",
            &TestInventoryOverview::test_any_key_advances_pages_and_closes_after_last_page);
        c.test(
            "test_rendered_page_has_a_blank_line_below_the_title",
            &TestInventoryOverview::test_rendered_page_has_a_blank_line_below_the_title);
        c.test("test_closed_signal_emitted_once_on_close", &TestInventoryOverview::test_closed_signal_emitted_once_on_close);
    });

}  // namespace ddd
