// Uebersetzt aus tests/test_generated_data_manifests.gd
#include "tests/suite.h"

namespace ddd {

// Prueft, dass generierte Datendateien zu ihrem Manifest passen
// (Abweichung Nr. 119).
//
// Jede maschinell erzeugte Datei traegt in ihrem Manifest den SHA-256 ihres
// Inhalts. Wird die Datei spaeter VON HAND korrigiert, ohne den Erzeuger
// nachzuziehen, faellt das nirgends auf -- bis jemand das Werkzeug erneut
// laufen laesst und die Korrektur stillschweigend verschwindet.
//
// Genau das war am 2026-08-21 der Fall: `dungeon_monster_stats.json` trug
// seit dem 2026-08-20 die Umlautnamen aus Abweichung Nr. 106, die
// Tierregel der G64-Auflage und einen aufgeloesten Grafikvermerk -- der
// gespeicherte SHA gehoerte aber noch zur Fassung DAVOR.
//
// Der Test vergleicht nur dort, wo das Manifest den SHA seiner eigenen
// Ausgabedatei nennt. Zeilenenden zaehlen mit: der SHA wird ueber die
// Bytes gebildet, die das Werkzeug geschrieben hat.
class TestGeneratedDataManifests : public McpTestSuite {
    DDD_CLASS(TestGeneratedDataManifests, McpTestSuite)
public:
    // (Manifest, Feld mit dem SHA, zugehoerige Datendatei).
    static const Array& CHECKED();

    String suite_name() override;
    PackedByteArray _read_bytes(String path);
    Dictionary _read_json(String path);
    String _sha256_of(String path);
    void test_every_manifest_matches_its_data_file();
    void test_the_checked_files_are_not_empty();
    void test_enemy_names_keep_their_umlauts();
};

String TestGeneratedDataManifests::suite_name() {
    return "generated_data_manifests"_s;
}

const Array& TestGeneratedDataManifests::CHECKED() {
    static const Array value = array_of<TypedArray<String>>(
        {array_of<String>(
             {"res://data/enemies/combat_enemy_stats_manifest.json"_s, "stats_sha256"_s, "res://data/enemies/combat_enemy_stats.json"_s}),
         array_of<String>(
             {"res://data/enemies/dungeon_monster_stats_manifest.json"_s, "stats_sha256"_s,
              "res://data/enemies/dungeon_monster_stats.json"_s})});
    return value;
}

PackedByteArray TestGeneratedDataManifests::_read_bytes(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        return PackedByteArray();
    }
    PackedByteArray data = file->get_buffer(file->get_length());
    file->close();
    return data;
}

Dictionary TestGeneratedDataManifests::_read_json(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return typeof_(parsed) == TYPE_DICTIONARY ? parsed.to<Dictionary>() : Dictionary();
}

String TestGeneratedDataManifests::_sha256_of(String path) {
    Ref<HashingContext> context = make<HashingContext>();
    context->start(HashingContext::HASH_SHA256);
    context->update(_read_bytes(path));
    return context->finish().hex_encode();
}

void TestGeneratedDataManifests::test_every_manifest_matches_its_data_file() {
    for (Variant entry : CHECKED()) {
        String manifest_path = to_string(entry[0]);
        String field = to_string(entry[1]);
        String data_path = to_string(entry[2]);
        Dictionary manifest = _read_json(manifest_path);
        assert_false(manifest.is_empty(), "Manifest nicht lesbar: %s"_s % manifest_path);
        String stored = to_string(manifest.get(field, ""_s));
        assert_false(stored.is_empty(), "%s hat kein Feld %s"_s % array({manifest_path, field}));
        assert_eq(
            _sha256_of(data_path), stored,
            "%s passt nicht zu %s -- wurde die Datei von Hand geaendert, ohne den Erzeuger nachzuziehen?"_s
                % array({data_path, manifest_path}));
    }
}

// Bewegliches Pruefmass zum Test darueber: der Vergleich muss ueberhaupt
// etwas messen koennen. Ein SHA ueber eine leere oder fehlende Datei waere
// immer derselbe -- dann pruefte der Test nur sich selbst.
void TestGeneratedDataManifests::test_the_checked_files_are_not_empty() {
    for (Variant entry : CHECKED()) {
        String data_path = to_string(entry[2]);
        assert_true(_read_bytes(data_path).size() > 1000, "%s ist verdaechtig klein"_s % data_path);
    }
}

// Abweichung Nr. 106: die `DATA`-Namenstabellen sind unquotiert, tragen die
// PETSCII-Bytes aber wie ein Stringliteral (`R[UBER`, `D[MON`). Die Namen
// gehen unveraendert in jede Kampfmeldung -- sie muessen die Umlaute
// tragen, in BEIDEN Tabellen und in BEIDEN Erzeugern.
void TestGeneratedDataManifests::test_enemy_names_keep_their_umlauts() {
    Dictionary combat = _read_json("res://data/enemies/combat_enemy_stats.json"_s);
    TypedArray<String> combat_names;
    for (Variant enemy : each<Variant>(combat.get("enemies"_s, Array()))) {
        combat_names.append(to_string(enemy.to<Dictionary>().get("name"_s, ""_s)));
    }
    assert_contains(combat_names, "DÄMON"_s);
    assert_contains(combat_names, "HÖHLENSPINNE"_s);
    assert_contains(combat_names, "HÖHLENSCHRAT"_s);
    assert_contains(combat_names, "RÄUBER"_s);
    Dictionary dungeon = _read_json("res://data/enemies/dungeon_monster_stats.json"_s);
    TypedArray<String> dungeon_names;
    for (Variant monster : each<Variant>(dungeon.get("monsters"_s, Array()))) {
        dungeon_names.append(to_string(monster.to<Dictionary>().get("name"_s, ""_s)));
    }
    assert_contains(dungeon_names, "DÄMON"_s);
    assert_contains(dungeon_names, "HÖHLENTROLL"_s);
    // Gegenprobe: die ASCII-Umschrift darf NIRGENDS mehr stehen.
    for (String name : combat_names + dungeon_names) {
        assert_false(name.contains("AEUBER"_s), name);
        assert_false(name.contains("HOEHLEN"_s), name);
        assert_false(name == "DAEMON"_s, name);
    }
}

static const ClassBinder<TestGeneratedDataManifests> binder_TestGeneratedDataManifests(
    "TestGeneratedDataManifests", "res://tests/test_generated_data_manifests.gd", [](ClassInfo& c) {
        c.test("test_every_manifest_matches_its_data_file", &TestGeneratedDataManifests::test_every_manifest_matches_its_data_file);
        c.test("test_the_checked_files_are_not_empty", &TestGeneratedDataManifests::test_the_checked_files_are_not_empty);
        c.test("test_enemy_names_keep_their_umlauts", &TestGeneratedDataManifests::test_enemy_names_keep_their_umlauts);
    });

}  // namespace ddd
