// Uebersetzt aus tests/test_manifest_hashes.gd
#include "tests/suite.h"

namespace ddd {

// Die SHA-256-Angaben der Manifeste unter `data/` (Abweichung Nr. 159).
//
// Ein Manifest, dessen Hash nicht mehr zu seiner Ausgabedatei passt, ist
// schlimmer als gar keines: es sieht wie ein Beleg aus. Das ist in diesem
// Projekt zweimal passiert -- Nr. 119 (Manifest-SHA einen Tag lang falsch)
// und Nr. 159 (`spell_manifest.json` seit dem Umlautfix von Nr. 136).
//
// Beide Male fiel es nur zufaellig auf. Diese Suite laesst es nicht mehr
// vom Zufall abhaengen: sie rechnet die Hashes bei jedem Lauf nach.
//
// Dieselbe Pruefung gibt es als Werkzeug 10 fuer die Kommandozeile:
// `python tools/verify_manifest_hashes.py --selftest`.
class TestManifestHashes : public McpTestSuite {
    DDD_CLASS(TestManifestHashes, McpTestSuite)
public:
    inline static const String DATA_ROOT = "res://data"_s;
    // Nur diese Schluessel nennen einen Hash EINER DATEI, die im Repository
    // liegt. Die Quell-PRGs unter `source/full/` gehoeren nicht dazu -- sie
    // sind nicht Teil des Arbeitsbaums und deshalb hier nicht pruefbar.
    static const TypedArray<String>& HASH_KEYS();

    String suite_name() override;
    void _json_files(String path, PackedStringArray found);
    Array _claims();
    void _collect(Variant node, String manifest_path, Array claims);
    void test_every_manifest_hash_matches_its_file();
    void test_the_search_actually_finds_the_known_manifests();
    void test_the_general_scan_covers_every_entry_of_the_older_hand_list();
    void test_a_wrong_hash_would_actually_be_noticed();
};

const TypedArray<String>& TestManifestHashes::HASH_KEYS() {
    static const TypedArray<String> value = array_of<String>({"output_sha256"_s, "checksum_sha256"_s, "stats_sha256"_s});
    return value;
}

String TestManifestHashes::suite_name() {
    return "manifest_hashes"_s;
}

void TestManifestHashes::_json_files(String path, PackedStringArray found) {
    Ref<DirAccess> dir = DirAccess::open(path);
    if (dir == nullptr) {
        return;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (entry != ""_s) {
        String full = "%s/%s"_s % array({path, entry});
        if (dir->current_is_dir()) {
            _json_files(full, found);
        } else if (entry.ends_with(".json"_s)) {
            found.append(full);
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
}

// Sammelt {manifest, schluessel, datei, erwarteter_hash} fuer jede
// pruefbare Angabe.
Array TestManifestHashes::_claims() {
    Array claims;
    PackedStringArray files;
    _json_files(DATA_ROOT, files);
    files.sort();
    for (String manifest_path : files) {
        String text = FileAccess::get_file_as_string(manifest_path);
        if (text.is_empty()) {
            continue;
        }
        Variant parsed = JSON::parse_string(text);
        if (!is<Dictionary>(parsed)) {
            continue;
        }
        _collect(parsed, manifest_path, claims);
    }
    return claims;
}

void TestManifestHashes::_collect(Variant node, String manifest_path, Array claims) {
    if (is<Dictionary>(node)) {
        for (Variant key : each<Variant>(node)) {
            Variant value = node.to<Dictionary>()[key];
            if (HASH_KEYS().has(to_string(key)) && is<Dictionary>(value)) {
                // `"output_sha256": {"datei.json": "..."}`
                for (Variant file_name : each<Variant>(value)) {
                    if (!is<String>(value.to<Dictionary>()[file_name])) {
                        continue;
                    }
                    claims.append(dict(
                        {{"manifest"_s, manifest_path},
                         {"key"_s, to_string(key)},
                         {"file"_s, manifest_path.get_base_dir() + "/"_s + to_string(file_name)},
                         {"expected"_s, to_string(value.to<Dictionary>()[file_name])}}));
                }
            } else if (HASH_KEYS().has(to_string(key)) && is<String>(value)) {
                // `"stats_sha256": "..."` mit dem Dateinamen in
                // `generated_files`. Diese Form fehlte bis zum 2026-08-22 --
                // und traf ausgerechnet die zwei Manifeste, die seit Nr. 119
                // eine eigene Suite haben (`generated_data_manifests`). Die
                // Suite hier meldete „alle Angaben stimmen", ohne sie
                // angesehen zu haben.
                Variant generated = node.to<Dictionary>().get("generated_files"_s, Array());
                bool has_name = is<Array>(generated) && generated.to<Array>().size() > 0;
                if (has_name && is<String>(generated.to<Array>()[0])) {
                    claims.append(dict(
                        {{"manifest"_s, manifest_path},
                         {"key"_s, to_string(key)},
                         {"file"_s, manifest_path.get_base_dir() + "/"_s + to_string(generated.to<Array>()[0])},
                         {"expected"_s, to_string(value)}}));
                }
            } else {
                _collect(value, manifest_path, claims);
            }
        }
    } else if (is<Array>(node)) {
        for (Variant value : each<Variant>(node)) {
            _collect(value, manifest_path, claims);
        }
    }
}

// Die Regel: jede Angabe muss stimmen. Wer eine Datendatei aendert, ohne
// ihr Manifest mitzuziehen, macht diesen Test rot -- genau das ist bei
// Nr. 136 unbemerkt geblieben.
void TestManifestHashes::test_every_manifest_hash_matches_its_file() {
    TypedArray<String> wrong;
    for (Variant claim : _claims()) {
        String file_path = claim["file"_s].to<String>();
        if (!FileAccess::file_exists(file_path)) {
            wrong.append("%s nennt %s -- Datei fehlt"_s % array({claim["manifest"_s], file_path}));
            continue;
        }
        String actual = FileAccess::get_sha256(file_path);
        if (actual != claim["expected"_s]) {
            wrong.append(
                "%s: %s\n    Manifest: %s\n    Datei   : %s"_s % array({claim["manifest"_s], file_path, claim["expected"_s], actual}));
        }
    }
    assert_eq(Array(wrong), Array(), "Manifestangaben, die nicht mehr stimmen"_s);
}

// Bewegliches Pruefmass Nr. 1 -- die Probe. Ein Test, dessen Ergebnis
// „nichts gefunden" lauten kann, braucht einen Fund, den er finden MUSS.
// Ohne diesen Test bliebe der obige auch dann gruen, wenn `_claims()` aus
// irgendeinem Grund leer liefe -- und genau so ist Werkzeug 7 beim ersten
// Anlauf mit „0 Woerter" durchgefallen.
void TestManifestHashes::test_the_search_actually_finds_the_known_manifests() {
    Array claims = _claims();
    assert_true(claims.size() >= 9, "es gibt mindestens neun pruefbare Angaben, gefunden %d"_s % claims.size());
    Dictionary manifests;
    for (Variant claim : claims) {
        manifests.set(claim["manifest"_s], true);
    }
    // Die ersten drei tragen ihren Hash als Abbildung, die letzten zwei als
    // Zeichenkette mit dem Dateinamen in `generated_files`. **Beide Formen
    // muessen vorkommen** -- die zweite hat der Suche bis zum 2026-08-22
    // gefehlt, und sie fiel nicht auf, weil der Test nur nach der ersten
    // fragte. Genau hier war das Pruefmass zu klein.
    for (String expected_manifest : array_of<String>(
             {"res://data/spells/spell_manifest.json"_s, "res://data/items/equipment_manifest.json"_s,
              "res://data/merchants/merchant_manifest.json"_s, "res://data/enemies/combat_enemy_stats_manifest.json"_s,
              "res://data/enemies/dungeon_monster_stats_manifest.json"_s})) {
        assert_true(manifests.has(expected_manifest), "%s muss gefunden werden"_s % expected_manifest);
    }
}

// Und die Verzahnung mit der aelteren Suite: `generated_data_manifests`
// (Abweichung Nr. 119) prueft dieselbe Regel an einer **handgefuehrten**
// Liste von zwei Eintraegen. Zwei Umsetzungen derselben Regel duerfen
// nicht auseinanderlaufen -- deshalb verlangt dieser Test, dass der
// allgemeine Suchlauf jeden ihrer Eintraege mit abdeckt.
void TestManifestHashes::test_the_general_scan_covers_every_entry_of_the_older_hand_list() {
    Dictionary covered;
    for (Variant claim : _claims()) {
        covered.set(claim["file"_s], true);
    }
    for (String hand_listed :
         array_of<String>({"res://data/enemies/combat_enemy_stats.json"_s, "res://data/enemies/dungeon_monster_stats.json"_s})) {
        assert_true(covered.has(hand_listed), "%s steht in test_generated_data_manifests, fehlt hier aber"_s % hand_listed);
    }
}

// Bewegliches Pruefmass Nr. 2 -- der Vergleich muss ueberhaupt scheitern
// koennen. Ein `assert_eq` auf zwei Hashes ist wertlos, wenn beide aus
// derselben Rechnung stammen. Hier wird ein bekannt falscher Hash gegen
// eine echte Datei gehalten.
void TestManifestHashes::test_a_wrong_hash_would_actually_be_noticed() {
    String probe_path = "res://data/spells/combat_spells.json"_s;
    assert_true(FileAccess::file_exists(probe_path), probe_path);
    String actual = FileAccess::get_sha256(probe_path);
    assert_ne(actual, ""_s, "FileAccess.get_sha256 muss einen Wert liefern"_s);
    // Der Wert, den `spell_manifest.json` bis zum 2026-08-22 behauptete.
    assert_ne(
        actual, "2eed68fa80858609a22766c3b21b39e999f84bc407e43259e7118ef852682fa0"_s,
        "der veraltete Wert darf nicht wieder passen -- sonst prueft der Test nichts"_s);
}

static const ClassBinder<TestManifestHashes> binder_TestManifestHashes(
    "TestManifestHashes", "res://tests/test_manifest_hashes.gd", [](ClassInfo& c) {
        c.test("test_every_manifest_hash_matches_its_file", &TestManifestHashes::test_every_manifest_hash_matches_its_file);
        c.test(
            "test_the_search_actually_finds_the_known_manifests", &TestManifestHashes::test_the_search_actually_finds_the_known_manifests);
        c.test(
            "test_the_general_scan_covers_every_entry_of_the_older_hand_list",
            &TestManifestHashes::test_the_general_scan_covers_every_entry_of_the_older_hand_list);
        c.test("test_a_wrong_hash_would_actually_be_noticed", &TestManifestHashes::test_a_wrong_hash_would_actually_be_noticed);
    });

}  // namespace ddd
