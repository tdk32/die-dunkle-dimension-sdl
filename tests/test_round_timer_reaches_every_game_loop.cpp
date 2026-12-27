// Uebersetzt aus tests/test_round_timer_reaches_every_game_loop.gd
#include "tests/suite.h"

namespace ddd {

// Der Leerlauf-/Rundentimer gehoert in JEDE Eingabeschleife des Spiels
// (Abweichung Nr. 124).
//
// Das Original zaehlt in jeder `GET`-Schleife mit: `Z=Z+1`, und beim
// Erreichen der Grenze faellt ein Zug von selbst (`WARTEN...` bzw. `KEINE`
// bei der Richtungsabfrage). Der Zaehler ist kein Weltkartenmerkmal --
// dieselbe Schleife steht in beiden Kampfsystemen, in der Dungeon-
// erkundung und mit den Grenzwerten 299/499 in jedem Ortstreiber (siehe
// docs/original_round_timer_and_auto_wait_analysis.md).
//
// Bis zum 2026-08-21 stand dort unter "Offen", der Kampftimer sei "gemessen,
// aber noch nicht gebaut: weder CombatFieldController noch
// Dungeon3DController kennen eine Zaehlschleife", und das Verhalten in den
// Sonderorten sei ungeprueft. Beides war erledigt -- neun Controller
// verdrahten den Timer.
//
// Diese Suite haelt das fest, und zwar so, dass sie beim naechsten neuen
// Ort von selbst rot wird: sie scannt `scripts/` nach ALLEN Szenen mit
// Tastatureingabe und verlangt fuer jede entweder einen Timer oder einen
// Platz auf der begruendeten Ausnahmeliste.
class TestRoundTimerReachesEveryGameLoop : public McpTestSuite {
    DDD_CLASS(TestRoundTimerReachesEveryGameLoop, McpTestSuite)
public:
    // Die fuenf Bildschirme ohne Timer -- und warum. (Sechs waren es bis zum
    // 2026-09-04: der Fanremake-Vorspann ist mit Nr. 252 aus dem Baum.) Keiner von ihnen ist eine
    // SPIELschleife: im Original zaehlt dort nichts, weil es dort keinen Zug
    // gibt.
    static const Dictionary& LOOPS_WITHOUT_A_TURN();
    // Was als Verdrahtung zaehlt.
    static const TypedArray<String>& TIMER_MARKERS();

    String suite_name() override;
    PackedStringArray _scripts_with_keyboard_input();
    void _scan(String path, PackedStringArray found);
    bool _has_timer(String script_path);
    void test_every_input_loop_has_a_timer_or_a_reason();
    void test_the_exception_list_only_holds_real_input_loops();
    void test_both_combat_systems_count();
    void test_the_special_locations_count_too();
};

const Dictionary& TestRoundTimerReachesEveryGameLoop::LOOPS_WITHOUT_A_TURN() {
    static const Dictionary value = dict(
        {{"scripts/boot/original_intro_controller.gd"_s, "Vorspann, laeuft von selbst weiter"_s},
         {"scripts/boot/start_menu_controller.gd"_s, "Titelmenue, kein Spielzustand"_s},
         {"scripts/character/character_creation_controller.gd"_s, "Charaktererstellung, vor dem ersten Zug"_s},
         {"scripts/core/boot.gd"_s, "Ladebildschirm"_s},
         {"scripts/core/display_mode_toggle.gd"_s,
          "Vollbildtaste (Nr. 345), keine Spieleingabe -- verbraucht F11/Alt+Return, bevor ein Controller sie sieht"_s},
         {"scripts/death/death_scene_controller.gd"_s, "Todesbildschirm, der Zug ist vorbei"_s}});
    return value;
}

const TypedArray<String>& TestRoundTimerReachesEveryGameLoop::TIMER_MARKERS() {
    static const TypedArray<String> value = array_of<String>({"_advance_round_timer"_s, "RoundTimerService"_s, "RoundTimerState"_s});
    return value;
}

String TestRoundTimerReachesEveryGameLoop::suite_name() {
    return "round_timer_reaches_every_game_loop"_s;
}

PackedStringArray TestRoundTimerReachesEveryGameLoop::_scripts_with_keyboard_input() {
    PackedStringArray found;
    _scan("res://scripts"_s, found);
    found.sort();
    return found;
}

void TestRoundTimerReachesEveryGameLoop::_scan(String path, PackedStringArray found) {
    Ref<DirAccess> dir = DirAccess::open(path);
    if (dir == nullptr) {
        return;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        String full = "%s/%s"_s % array({path, entry});
        if (dir->current_is_dir()) {
            _scan(full, found);
        } else if (entry.ends_with(".gd"_s)) {
            String text = FileAccess::get_file_as_string(full);
            if (text.contains("func _unhandled_input"_s) || text.contains("func _input("_s)) {
                found.append(full.trim_prefix("res://"_s));
            }
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
}

bool TestRoundTimerReachesEveryGameLoop::_has_timer(String script_path) {
    String text = FileAccess::get_file_as_string("res://"_s + script_path);
    for (String marker : TIMER_MARKERS()) {
        if (text.contains(marker)) {
            return true;
        }
    }
    return false;
}

// Die Regel: jede Eingabeschleife hat den Timer -- oder steht mit
// Begruendung auf der Ausnahmeliste. Ein neuer Ort ohne Timer macht diesen
// Test rot, statt still den Zaehler zu verlieren.
void TestRoundTimerReachesEveryGameLoop::test_every_input_loop_has_a_timer_or_a_reason() {
    TypedArray<String> missing;
    for (String script_path : _scripts_with_keyboard_input()) {
        if (LOOPS_WITHOUT_A_TURN().has(script_path)) {
            continue;
        }
        if (!_has_timer(script_path)) {
            missing.append(script_path);
        }
    }
    assert_eq(Array(missing), Array(), "Eingabeschleifen ohne Rundentimer und ohne Begruendung"_s);
}

// Bewegliches Pruefmass zum Test darueber: die Ausnahmeliste darf nicht
// zur Muellhalde werden. Jeder Eintrag muss eine Datei benennen, die es
// gibt und die wirklich Tastatureingabe verarbeitet -- sonst koennte man
// jeden unbequemen Fund einfach eintragen.
void TestRoundTimerReachesEveryGameLoop::test_the_exception_list_only_holds_real_input_loops() {
    Array actual = Array(_scripts_with_keyboard_input());
    for (Variant script_path : LOOPS_WITHOUT_A_TURN().keys()) {
        assert_contains(actual, script_path, "%s steht auf der Ausnahmeliste, verarbeitet aber keine Eingabe (mehr)"_s % script_path);
    }
}

// Der Befund selbst: beide Kampfsysteme zaehlen. Das war der Punkt, der
// als "noch nicht gebaut" gefuehrt wurde.
void TestRoundTimerReachesEveryGameLoop::test_both_combat_systems_count() {
    assert_true(_has_timer("scripts/combat/combat_field_controller.gd"_s), "Weltkartenkampf"_s);
    assert_true(_has_timer("scripts/dungeon3d/dungeon_3d_controller.gd"_s), "Dungeon"_s);
}

// Und die Sonderorte, die als "nicht einzeln geprueft" gefuehrt wurden.
void TestRoundTimerReachesEveryGameLoop::test_the_special_locations_count_too() {
    for (String script_path : array_of<String>(
             {"scripts/magic_orders/magic_order_controller.gd"_s, "scripts/dragon_lair/dragon_lair_controller.gd"_s,
              "scripts/fire_castle/fire_castle_controller.gd"_s, "scripts/locations/skull_keep_controller.gd"_s,
              "scripts/locations/druid_cottage_controller.gd"_s, "scripts/cities/city_controller.gd"_s})) {
        assert_true(_has_timer(script_path), script_path);
    }
}

static const ClassBinder<TestRoundTimerReachesEveryGameLoop> binder_TestRoundTimerReachesEveryGameLoop(
    "TestRoundTimerReachesEveryGameLoop", "res://tests/test_round_timer_reaches_every_game_loop.gd", [](ClassInfo& c) {
        c.test(
            "test_every_input_loop_has_a_timer_or_a_reason",
            &TestRoundTimerReachesEveryGameLoop::test_every_input_loop_has_a_timer_or_a_reason);
        c.test(
            "test_the_exception_list_only_holds_real_input_loops",
            &TestRoundTimerReachesEveryGameLoop::test_the_exception_list_only_holds_real_input_loops);
        c.test("test_both_combat_systems_count", &TestRoundTimerReachesEveryGameLoop::test_both_combat_systems_count);
        c.test("test_the_special_locations_count_too", &TestRoundTimerReachesEveryGameLoop::test_the_special_locations_count_too);
    });

}  // namespace ddd
