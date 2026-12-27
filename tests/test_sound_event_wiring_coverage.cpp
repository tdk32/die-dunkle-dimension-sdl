// Uebersetzt aus tests/test_sound_event_wiring_coverage.gd
#include "tests/suite.h"

#include "game/audio/sound_effect_event_catalog.h"

namespace ddd {

// Prueft, WIEVIEL vom Klangkatalog im Port tatsaechlich verdrahtet ist
// (Abweichung Nr. 120).
//
// `test_sound_effect_event_mapping.gd` prueft die andere Haelfte: dass die
// ZUORDNUNG Klangstelle -> Ereignis vollstaendig und belegt ist. Diese
// Suite prueft die Portseite -- welche Ereignisnamen im Spielcode
// ueberhaupt ausgeloest werden.
//
// Anlass: `docs/sound_effect_event_mapping_analysis.md` Abschnitt 7 stand
// bis zum 2026-08-21 auf dem Stand des Bautags und behauptete vier
// Rueckstaende, die es alle nicht mehr gibt -- "228 Ausloeserstellen ohne
// Namen" (es sind 0), "der Port hat ausserhalb des Weltkarten-Kampfes
// keine Klangaufrufe", "kein Audio-Autoload" und "der Bildschirmblitz ist
// im Dungeonkampf noch nicht angeschlossen". Ein Dokumentationsstand
// altert lautlos; ein Test tut das nicht.
//
// Der Scanner liest den Quelltext unter `res://scripts/` selbst, statt
// eine Liste zu fuehren: eine gepflegte Liste waere genau dasselbe
// alternde Dokument noch einmal.
class TestSoundEventWiringCoverage : public McpTestSuite {
    DDD_CLASS(TestSoundEventWiringCoverage, McpTestSuite)
public:
    // `play_event("x")`, `play_shared_event("x")`, `play_event_variant("x", ...)`.
    inline static const String CALL_PATTERN = "play_(?:shared_)?event(?:_variant)?\\(\\s*\"([a-z0-9_]+)\""_s;
    // Die Dienstklassen halten ihre Kennung als Konstante: `DungeonLightService`
    // ruft `play_shared_event(SOUND_LIGHT_LIT)`. Ein reiner Aufruf-Scan wuerde
    // die uebersehen und den Port aermer aussehen lassen, als er ist.
    inline static const String CONST_PATTERN = "const\\s+SOUND_[A-Z0-9_]*\\s*:=\\s*\"([a-z0-9_]+)\""_s;

    String suite_name() override;
    Ref<RefCounted> _catalog();
    PackedStringArray _wired_event_ids();
    void _scan_directory(String path, Ref<RegEx> call_regex, Ref<RegEx> const_regex, Dictionary found);
    void test_every_wired_event_id_exists_in_the_catalog();
    void test_the_scanner_finds_the_wiring_at_all();
    void test_the_wiring_reaches_far_beyond_the_world_map();
    void test_the_audio_controller_is_an_autoload();
};

String TestSoundEventWiringCoverage::suite_name() {
    return "sound_event_wiring_coverage"_s;
}

Ref<RefCounted> TestSoundEventWiringCoverage::_catalog() {
    Ref<RefCounted> catalog = make<SoundEffectEventCatalog>();
    invoke(catalog, "load_from_file"_s);
    return catalog;
}

// Sammelt alle Ereigniskennungen, die im Spielcode stehen.
PackedStringArray TestSoundEventWiringCoverage::_wired_event_ids() {
    Ref<RegEx> call_regex = make<RegEx>();
    call_regex->compile(CALL_PATTERN);
    Ref<RegEx> const_regex = make<RegEx>();
    const_regex->compile(CONST_PATTERN);
    Dictionary found;
    _scan_directory("res://scripts"_s, call_regex, const_regex, found);
    PackedStringArray ids = PackedStringArray(found.keys());
    ids.sort();
    return ids;
}

void TestSoundEventWiringCoverage::_scan_directory(String path, Ref<RegEx> call_regex, Ref<RegEx> const_regex, Dictionary found) {
    Ref<DirAccess> dir = DirAccess::open(path);
    if (dir == nullptr) {
        return;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        String full = "%s/%s"_s % array({path, entry});
        if (dir->current_is_dir()) {
            _scan_directory(full, call_regex, const_regex, found);
        } else if (entry.ends_with(".gd"_s)) {
            Ref<FileAccess> file = FileAccess::open(full, FileAccess::READ);
            if (file != nullptr) {
                String text = file->get_as_text();
                file->close();
                for (Ref<RegExMatch> hit : call_regex->search_all(text)) {
                    found.set(hit->get_string(1), true);
                }
                for (Ref<RegExMatch> hit : const_regex->search_all(text)) {
                    found.set(hit->get_string(1), true);
                }
            }
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
}

// Die Regel: eine Kennung im Spielcode muss im Katalog stehen. Steht sie
// dort nicht, warnt `OriginalAudioController` nur und spielt still weiter --
// ein Tippfehler bliebe also unbemerkt stumm.
void TestSoundEventWiringCoverage::test_every_wired_event_id_exists_in_the_catalog() {
    Ref<RefCounted> catalog = _catalog();
    PackedStringArray unknown;
    for (String event_id : _wired_event_ids()) {
        if (!truthy(invoke(catalog, "has_event"_s, event_id))) {
            unknown.append(event_id);
        }
    }
    assert_eq(Array(unknown), Array(), "Diese Kennungen stehen im Spielcode, aber nicht in data/audio/sound_effect_events.json"_s);
}

// Bewegliches Pruefmass zum Test darueber: der Scanner muss ueberhaupt
// etwas finden. Faende er nichts, waere die Pruefung oben immer gruen --
// und zwar am lautesten in dem Moment, in dem jemand die Verdrahtung
// kaputtmacht.
void TestSoundEventWiringCoverage::test_the_scanner_finds_the_wiring_at_all() {
    PackedStringArray ids = _wired_event_ids();
    assert_gt(ids.size(), 40, "nur %d Kennungen gefunden -- greift der Scanner noch?"_s % ids.size());
    assert_contains(Array(ids), "world_step"_s);
    assert_contains(Array(ids), "location_step"_s);
}

// Der eigentliche Befund Nr. 120. Die Analyse behauptete, ausserhalb des
// Weltkarten-Kampfes gebe es keine Klangaufrufe. Der Gegenfall, der rot
// wird, wenn das wieder zutraefe: die verdrahteten Kennungen muessen aus
// deutlich mehr als einem Treiber stammen, und `twna` darf nicht die
// Mehrheit stellen.
void TestSoundEventWiringCoverage::test_the_wiring_reaches_far_beyond_the_world_map() {
    Ref<RefCounted> catalog = _catalog();
    Dictionary per_driver;
    for (String event_id : _wired_event_ids()) {
        Dictionary event = invoke(catalog, "get_event"_s, event_id).to<Dictionary>();
        String driver = to_string(event.get("driver"_s, ""_s));
        if (driver.is_empty()) {
            continue;
        }
        per_driver.set(driver, to_int(per_driver.get(driver, 0)) + 1);
    }
    assert_gt(per_driver.size(), 5, "nur %d Treiber verdrahtet: %s"_s % array({per_driver.size(), str(per_driver)}));
    // Dungeon, Drachenlager, Kroloc-Burg, Schaedelfeste und Feuerburg
    // klingen alle -- jeder einzelne davon widerlegt die alte Aussage.
    for (String driver : array_of<String>({"twnm"_s, "twnn"_s, "twnp"_s, "twnq"_s, "twno"_s})) {
        assert_has_key(per_driver, driver, "kein einziges Ereignis aus %s verdrahtet"_s % driver);
    }
    Int world_share = to_int(per_driver.get("twna"_s, 0));
    [&] {
        const bool part1 = world_share * 2 < _wired_event_ids().size();
        const String part2 =
            "die Weltkarte stellt %d von %d Kennungen -- das war der alte Stand"_s % array({world_share, _wired_event_ids().size()});
        return assert_true(part1, part2);
    }();
}

// Dritte ueberholte Aussage aus Abschnitt 7: "Kein Audio-Autoload.
// CombatFieldController haelt seinen eigenen OriginalAudioController als
// Kindknoten." Genau der Satz nannte auch die Bedingung fuer die
// Aenderung ("sobald ein dritter Aufrufer dazukommt"); es sind laengst
// neun Treiber.
void TestSoundEventWiringCoverage::test_the_audio_controller_is_an_autoload() {
    assert_true(ProjectSettings::has_setting("autoload/OriginalAudio"_s), "OriginalAudio ist nicht als Autoload eingetragen"_s);
}

static const ClassBinder<TestSoundEventWiringCoverage> binder_TestSoundEventWiringCoverage(
    "TestSoundEventWiringCoverage", "res://tests/test_sound_event_wiring_coverage.gd", [](ClassInfo& c) {
        c.test(
            "test_every_wired_event_id_exists_in_the_catalog",
            &TestSoundEventWiringCoverage::test_every_wired_event_id_exists_in_the_catalog);
        c.test("test_the_scanner_finds_the_wiring_at_all", &TestSoundEventWiringCoverage::test_the_scanner_finds_the_wiring_at_all);
        c.test(
            "test_the_wiring_reaches_far_beyond_the_world_map",
            &TestSoundEventWiringCoverage::test_the_wiring_reaches_far_beyond_the_world_map);
        c.test("test_the_audio_controller_is_an_autoload", &TestSoundEventWiringCoverage::test_the_audio_controller_is_an_autoload);
    });

}  // namespace ddd
