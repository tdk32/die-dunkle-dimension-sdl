// Uebersetzt aus tests/test_trisdic_city_dialogue.gd
#include "tests/suite.h"

#include "game/cities/city_gate_conversation.h"
#include "game/healing/healing_conversation.h"
#include "game/herbalist/herbalist_conversation.h"

namespace ddd {

// Trisdic als Ganzes gegen `ddd.twnd.prg`.
//
// Der Treiber kennt **zehn** ansprechbare Rollen (Z. 260-277) und verteilt
// die Schlüsselwörter in Z. 401-430 auf sie. Fünf davon bedient der Port
// über eigene Dienstleisterklassen (Händler, Heiler, Gastwirt, Kräuterweib),
// die übrigen über `NpcKeywordConversation` + `dialogue_rules.json`.
//
// Bis 2026-08-13 waren **drei** Rollen gar nicht ansprechbar — Wächter,
// Zacharion und Helena — und die beiden schon ansprechbaren (Zauberer,
// Druide) beantworteten nur `TAFE`. Diese Suite hält den vollständigen
// Zustand fest. Belege: docs/port_vs_original_deviations.md Nr. 52.
//
// **Nicht** geprüft wird hier die Gruppe `GOLD`/`NAME`/`BERU`/`GESU` und
// die rollenabhängige Abschiedsfloskel (Z. 403/413/414/421 und 880-895):
// die stehen wortgleich in **allen acht** Stadttreibern und sind kein
// Trisdic-Thema, siehe Nr. 52.3.
class TestTrisdicCityDialogue : public McpTestSuite {
    DDD_CLASS(TestTrisdicCityDialogue, McpTestSuite)
public:
    inline static const String CITY_PATH = "res://data/cities/trisdic.json"_s;
    inline static const String RULES_PATH = "res://data/quests/dialogue_rules.json"_s;
    // Z. 260-277: Kartentile -> Rolle. Die drei mehrfach benutzten Tile-16-
    // Rollen unterscheidet das Original über Positionsbedingungen.
    static const Dictionary& ROLE_TILES();
    // Z. 401-430, nur die rollengebundenen. Die vier über eigene
    // Dienstleisterklassen laufenden (RUES/WAFF/HEIL/ENTG/REGE/ESSE/KRAE)
    // stehen bewusst nicht hier -- sie haben keine dialogue_rule.
    static const Dictionary& KEYWORDS_BY_ROLE();
    // --- Anrede beim Ansprechen (Z. 280-297) --------------------------------

    // Das Original nennt beim Ansprechen die ROLLE, nie den Namen: "DU
    // SPRICHST / EINEN ÄLTEREN / MANN AN." Den Namen erfährt der Spieler erst
    // über das Schlüsselwort `NAME` (Z. 820-836). Der Port sagte bis
    // 2026-08-13 "DU SPRICHST / ZACHARION AN." -- siehe Nr. 52.2.
    static const Dictionary& GREETINGS();

    String suite_name() override;
    Dictionary _city();
    Array _rules();
    Array _npcs_by_role(String role);
    void test_all_ten_original_roles_exist_with_their_tile();
    void test_every_role_the_original_talks_to_is_reachable();
    void test_speaker_headers_follow_the_der_die_rule();
    void test_helena_is_the_only_female_speaker_among_the_repaired_roles();
    void test_every_role_bound_keyword_has_a_rule_for_every_npc_of_that_role();
    void test_no_keyword_is_bound_to_the_wrong_role();
    void test_zacharion_sells_the_uyrp_hint_for_ten_gold();
    void test_the_wizard_gate_is_inverted();
    void test_helena_points_at_zacharion();
    String _joined(Array lines);
    Dictionary _rule_for(String npc_id, String keyword);
    void test_greeting_names_the_role_not_the_person();
    void test_no_greeting_contains_a_personal_name();
    void test_matches_the_shape_the_service_classes_already_use();
};

const Dictionary& TestTrisdicCityDialogue::ROLE_TILES() {
    static const Dictionary value = dict({
        {"guard"_s, 21},  // Z. 260  H=1

        {"armorer"_s, 16},  // Z. 274  H=2  (X<15)

        {"weaponsmith"_s, 16},  // Z. 274  H=3

        {"healer"_s, 110},  // Z. 262  H=4

        {"cook"_s, 111},  // Z. 263  H=5

        {"wizard"_s, 18},  // Z. 264  H=6

        {"druid"_s, 28},  // Z. 265  H=7

        {"old_man"_s, 16},  // Z. 277  H=9  (Y<6 AND X>25)

        {"herbalist"_s, 34},  // Z. 275  H=14

        {"woman"_s, 30}  // Z. 276  H=15
    });
    return value;
}

const Dictionary& TestTrisdicCityDialogue::KEYWORDS_BY_ROLE() {
    static const Dictionary value = dict(
        {{"guard"_s, array_of<String>({"WAEC"_s, "STAD"_s})},
         {"woman"_s, array_of<String>({"SAUE"_s, "MANN"_s})},
         {"old_man"_s, array_of<String>({"VERG"_s, "FRAU"_s, "SCHA"_s, "UYRP"_s})},
         {"wizard"_s, array_of<String>({"ZAUB"_s, "ADEP"_s, "SCHU"_s, "TAFE"_s})},
         {"druid"_s, array_of<String>({"DRUI"_s, "HELF"_s, "TAFE"_s, "KRIS"_s, "SPLI"_s, "BOES"_s, "GLEI"_s})}});
    return value;
}

String TestTrisdicCityDialogue::suite_name() {
    return "trisdic_city_dialogue"_s;
}

Dictionary TestTrisdicCityDialogue::_city() {
    Ref<FileAccess> file = FileAccess::open(CITY_PATH, FileAccess::READ);
    assert_true(file != nullptr, "trisdic.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>();
}

Array TestTrisdicCityDialogue::_rules() {
    Ref<FileAccess> file = FileAccess::open(RULES_PATH, FileAccess::READ);
    assert_true(file != nullptr, "dialogue_rules.json fehlt"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Array out;
    for (Variant rule : each<Variant>(parsed.to<Dictionary>().get("dialogue_rules"_s, Array()))) {
        if (to_string(rule.to<Dictionary>().get("location_id"_s, ""_s)) == "trisdic"_s) {
            out.append(rule);
        }
    }
    return out;
}

Array TestTrisdicCityDialogue::_npcs_by_role(String role) {
    Array out;
    for (Variant npc : each<Variant>(_city().get("npc_spawns"_s, Array()))) {
        if (to_string(npc.to<Dictionary>().get("role"_s, ""_s)) == role) {
            out.append(npc);
        }
    }
    return out;
}

// --- Rollen ------------------------------------------------------------

// Alle zehn Rollen des Treibers müssen als NPC vorhanden sein, mit dem
// Kartentile, über das das Original sie erkennt.
void TestTrisdicCityDialogue::test_all_ten_original_roles_exist_with_their_tile() {
    for (String role : each<String>(ROLE_TILES().keys())) {
        Array npcs = _npcs_by_role(role);
        assert_false(npcs.is_empty(), "Rolle fehlt in Trisdic: %s"_s % role);
        for (Variant npc : npcs) {
            assert_eq(
                to_int(npc.to<Dictionary>().get("raw_tile"_s, -1)), ROLE_TILES()[role].to<Int>(),
                "%s steht auf dem falschen Kartentile"_s % role);
        }
    }
}

// Jede Rolle, die das Original ansprechen lässt, muss ansprechbar sein.
// Genau das war der Befund: fünf Wächter, Zacharion und Helena antworteten
// mit "NICHT IMPLEMENTIERT.".
void TestTrisdicCityDialogue::test_every_role_the_original_talks_to_is_reachable() {
    for (String role : each<String>(ROLE_TILES().keys())) {
        for (Variant npc : _npcs_by_role(role)) {
            assert_true(
                truthy(npc.to<Dictionary>().get("interaction_supported"_s, false)),
                "%s ist nicht ansprechbar"_s % npc.to<Dictionary>().get("npc_id"_s, role));
        }
    }
}

// Z. 800: der Kopf lautet "DER <ROLLE>", für H>13 überschreiben drei
// CRSR-LEFT das "ER " zu "IE ". Helena (H=15) und das Kräuterweib (H=14)
// sind deshalb die einzigen beiden mit "DIE".
void TestTrisdicCityDialogue::test_speaker_headers_follow_the_der_die_rule() {
    for (String role : each<String>(ROLE_TILES().keys())) {
        for (Variant npc : _npcs_by_role(role)) {
            Dictionary entry = npc.to<Dictionary>();
            Array header = entry.get("speaker_header"_s, Array()).to<Array>();
            if (header.is_empty()) {
                continue;
            }
            String first = to_string(header[0]);
            bool female = truthy(entry.get("speaker_is_female"_s, false));
            if (female) {
                assert_true(first.begins_with("DIE "_s), "%s: %s"_s % array({entry.get("npc_id"_s), first}));
            } else {
                assert_true(first.begins_with("DER "_s), "%s: %s"_s % array({entry.get("npc_id"_s), first}));
            }
        }
    }
}

void TestTrisdicCityDialogue::test_helena_is_the_only_female_speaker_among_the_repaired_roles() {
    assert_true(
        truthy(_npcs_by_role("woman"_s)[0].to<Dictionary>().get("speaker_is_female"_s, false)), "Helena ist H=15, also 'DIE FRAU'"_s);
    for (Variant npc : [&] {
             const Array part1 = _npcs_by_role("guard"_s);
             const Array part2 = _npcs_by_role("old_man"_s);
             return part1 + part2;
         }()) {
        assert_false(truthy(npc.to<Dictionary>().get("speaker_is_female"_s, false)));
    }
}

// --- Schlüsselwörter ---------------------------------------------------

// Jedes rollengebundene Schlüsselwort aus Z. 401-430 braucht eine Regel,
// und zwar für JEDEN NPC dieser Rolle (fünf Wächter = fünf Regelpaare).
void TestTrisdicCityDialogue::test_every_role_bound_keyword_has_a_rule_for_every_npc_of_that_role() {
    Dictionary bound;
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        bound.set("%s|%s"_s % array({entry.get("npc_id"_s, ""_s), entry.get("input_text"_s, ""_s)}), true);
    }
    TypedArray<String> missing;
    for (String role : each<String>(KEYWORDS_BY_ROLE().keys())) {
        for (Variant npc : _npcs_by_role(role)) {
            for (String keyword : KEYWORDS_BY_ROLE()[role].to<TypedArray<String>>()) {
                String key = "%s|%s"_s % array({npc.to<Dictionary>().get("npc_id"_s, ""_s), keyword});
                if (!bound.has(key)) {
                    missing.append(key);
                }
            }
        }
    }
    assert_eq(missing, TypedArray<String>(), "fehlende Regeln: %s"_s % array({missing}));
}

// Kein Schlüsselwort darf an einer Rolle hängen, die es im Original nicht
// kennt -- Z. 401-430 bindet jedes an genau ein `H`.
void TestTrisdicCityDialogue::test_no_keyword_is_bound_to_the_wrong_role() {
    Dictionary role_by_npc;
    for (String role : each<String>(ROLE_TILES().keys())) {
        for (Variant npc : _npcs_by_role(role)) {
            role_by_npc.set(to_string(npc.to<Dictionary>().get("npc_id"_s, ""_s)), role);
        }
    }
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        String npc_id = to_string(entry.get("npc_id"_s, ""_s));
        String keyword = to_string(entry.get("input_text"_s, ""_s));
        String role = role_by_npc.get(npc_id, ""_s).to<String>();
        assert_true(KEYWORDS_BY_ROLE().has(role), "%s hat eine Regel, kennt aber keine"_s % npc_id);
        assert_true(
            KEYWORDS_BY_ROLE()[role].to<TypedArray<String>>().has(keyword), "%s kennt %s im Original nicht"_s % array({npc_id, keyword}));
    }
}

// --- Die zwei Sonderabläufe --------------------------------------------

// Zacharion ist der einzige Ort im Spiel, an dem der Spieler vom Schatz auf
// UYRP erfährt -- den `WorldSearchService` seit Langem an (48|138) auszahlt.
// Ohne diese Regel gibt es keinen Weg, davon zu hören.
void TestTrisdicCityDialogue::test_zacharion_sells_the_uyrp_hint_for_ten_gold() {
    Dictionary rule = _rule_for("trisdic_old_man_01"_s, "SCHA"_s);
    assert_false(rule.is_empty(), "SCHA-Regel fehlt"_s);
    assert_eq(
        to_int(rule.get("cost"_s, Dictionary()).to<Dictionary>().get("gold"_s, 0)), 10, "Z. 1203: Z=10, per GOSUB9004 direkt abgezogen"_s);
    // Z. 1200 stellt die Bezahlfrage mit eigenen Worten, deshalb GOSUB9004
    // statt GOSUB9000 -- die Standardfrage darf nicht zusaetzlich kommen.
    Array prompt = rule.get("cost_prompt_messages"_s, Array()).to<Array>();
    assert_false(prompt.is_empty(), "seine eigene Bezahlfrage fehlt"_s);
    assert_false(to_string(prompt[0]).begins_with("DAS KOSTET DICH"_s), "Z. 1203 ruft GOSUB9004, nicht GOSUB9000 -- keine Standardfrage"_s);
    Array messages = rule.get("messages"_s, Array()).to<Array>();
    assert_true(to_string(messages[messages.size() - 1]).contains("UYRP"_s), "die Auskunft muss die Insel nennen"_s);
}

// Der Zauberer dreht das übliche Muster um: "J" beendet das Thema, erst
// "N" gibt den Hinweis auf den Weissen Zirkel (Z. 3022/3024).
void TestTrisdicCityDialogue::test_the_wizard_gate_is_inverted() {
    Dictionary rule = _rule_for("trisdic_wizard_01"_s, "SCHU"_s);
    assert_false(rule.is_empty(), "SCHU-Regel fehlt"_s);
    Array gates = rule.get("confirm_gates"_s, Array()).to<Array>();
    assert_eq(gates.size(), 1);
    Array decline = gates[0].to<Dictionary>().get("decline_messages"_s, Array()).to<Array>();
    assert_true(_joined(decline).contains("ZIRKEL"_s), "die Ablehnung ist der nuetzliche Hinweis auf den Weissen Zirkel"_s);
    assert_eq(rule.get("messages"_s, Array()), array({"GUT FÜR DICH."_s}), "die Zustimmung beendet das Thema"_s);
}

// Helena schickt den Spieler zu Zacharion -- sie ist der Einstieg der
// Schatzkette und braucht deshalb beide Gates.
void TestTrisdicCityDialogue::test_helena_points_at_zacharion() {
    Dictionary rule = _rule_for("trisdic_woman_01"_s, "MANN"_s);
    assert_false(rule.is_empty(), "MANN-Regel fehlt"_s);
    Array gates = rule.get("confirm_gates"_s, Array()).to<Array>();
    assert_eq(gates.size(), 2, "Z. 1115 und Z. 1121 sind zwei getrennte J/N-Fragen"_s);
    Array first = gates[0].to<Dictionary>().get("prompt_messages"_s, Array()).to<Array>();
    assert_true(_joined(first).contains("ZACHARION"_s), "sie nennt seinen Namen"_s);
}

// Die Meldungszeilen eines Feldes zu einem Text zusammenziehen -- die
// Umbrueche sitzen an den Original-PRINT-Grenzen und mitten im Wort, ein
// gesuchter Begriff steht deshalb nicht zwingend in einer einzelnen Zeile.
String TestTrisdicCityDialogue::_joined(Array lines) {
    TypedArray<String> parts;
    for (Variant line : lines) {
        parts.append(to_string(line));
    }
    return " "_s.join(PackedStringArray(parts));
}

Dictionary TestTrisdicCityDialogue::_rule_for(String npc_id, String keyword) {
    for (Variant rule : _rules()) {
        Dictionary entry = rule.to<Dictionary>();
        if (to_string(entry.get("npc_id"_s, ""_s)) == npc_id && to_string(entry.get("input_text"_s, ""_s)) == keyword) {
            return entry;
        }
    }
    return Dictionary();
}

const Dictionary& TestTrisdicCityDialogue::GREETINGS() {
    static const Dictionary value = dict(
        {{"guard"_s, array_of<String>({"DU SPRICHST"_s, "EINE WACHE AN."_s})},
         {"wizard"_s, array_of<String>({"DU SPRICHST"_s, "EINEN ZAUBERER"_s, "AN."_s})},
         {"druid"_s, array_of<String>({"DU SPRICHST"_s, "EINEN DRUIDEN"_s, "AN."_s})},
         {"old_man"_s, array_of<String>({"DU SPRICHST"_s, "EINEN ÄLTEREN"_s, "MANN AN."_s})},
         {"woman"_s, array_of<String>({"DU SPRICHST"_s, "EINE FRAU AN."_s})}});
    return value;
}

void TestTrisdicCityDialogue::test_greeting_names_the_role_not_the_person() {
    for (String role : each<String>(GREETINGS().keys())) {
        for (Variant npc : _npcs_by_role(role)) {
            Dictionary entry = npc.to<Dictionary>();
            assert_eq(
                entry.get("greeting_lines"_s, Array()), GREETINGS()[role].to<TypedArray<String>>(),
                "%s wird falsch angesprochen"_s % entry.get("npc_id"_s, role));
        }
    }
}

// Die Gegenprobe zum Befund: kein EIGENNAME darf in einer Anrede stehen.
// Die Wachen heissen im Port "Wache" -- dass ihre Anrede das Wort enthaelt,
// ist deshalb richtig und kein Verstoss; geprueft werden die vier NPCs mit
// echtem Eigennamen (Z. 820-836 vergibt sie erst auf `NAME`).
void TestTrisdicCityDialogue::test_no_greeting_contains_a_personal_name() {
    Array personal_names = array({"ZACHARION"_s, "HELENA"_s, "ESIK"_s, "ZAISTER"_s});
    for (Variant npc : each<Variant>(_city().get("npc_spawns"_s, Array()))) {
        Dictionary entry = npc.to<Dictionary>();
        Array greeting = entry.get("greeting_lines"_s, Array()).to<Array>();
        if (greeting.is_empty()) {
            continue;
        }
        for (Variant line : greeting) {
            for (Variant name : personal_names) {
                assert_false(
                    to_string(line).contains(name.to<String>()),
                    "%s nennt %s schon in der Anrede"_s % array({entry.get("npc_id"_s, ""_s), name}));
            }
        }
    }
}

// Die schon vorhandenen Dienstleisterklassen leiten dieselbe Regel aus
// demselben Treiberblock ab -- der Heiler ist die Gegenprobe, dass die
// Aufteilung der Zeilen stimmt (Z. 283 endet auf {13}, also eigene Zeile).
void TestTrisdicCityDialogue::test_matches_the_shape_the_service_classes_already_use() {
    assert_eq(HealingConversation::GREETING_LINES(), array({"DU SPRICHST"_s, "EINEN HEILER"_s, "AN."_s}));
    assert_eq(HerbalistConversation::GREETING_LINES(), array({"DU SPRICHST"_s, "EINE ALTE FRAU"_s, "AN."_s}));
    assert_eq(
        CityGateConversation::GREETING_LINES(), array({"DU SPRICHST"_s, "EINE WACHE AN."_s}),
        "das Stadttor benutzt dieselbe Wachenanrede wie Z. 280"_s);
}

static const ClassBinder<TestTrisdicCityDialogue> binder_TestTrisdicCityDialogue(
    "TestTrisdicCityDialogue", "res://tests/test_trisdic_city_dialogue.gd", [](ClassInfo& c) {
        c.test(
            "test_all_ten_original_roles_exist_with_their_tile",
            &TestTrisdicCityDialogue::test_all_ten_original_roles_exist_with_their_tile);
        c.test(
            "test_every_role_the_original_talks_to_is_reachable",
            &TestTrisdicCityDialogue::test_every_role_the_original_talks_to_is_reachable);
        c.test("test_speaker_headers_follow_the_der_die_rule", &TestTrisdicCityDialogue::test_speaker_headers_follow_the_der_die_rule);
        c.test(
            "test_helena_is_the_only_female_speaker_among_the_repaired_roles",
            &TestTrisdicCityDialogue::test_helena_is_the_only_female_speaker_among_the_repaired_roles);
        c.test(
            "test_every_role_bound_keyword_has_a_rule_for_every_npc_of_that_role",
            &TestTrisdicCityDialogue::test_every_role_bound_keyword_has_a_rule_for_every_npc_of_that_role);
        c.test("test_no_keyword_is_bound_to_the_wrong_role", &TestTrisdicCityDialogue::test_no_keyword_is_bound_to_the_wrong_role);
        c.test(
            "test_zacharion_sells_the_uyrp_hint_for_ten_gold", &TestTrisdicCityDialogue::test_zacharion_sells_the_uyrp_hint_for_ten_gold);
        c.test("test_the_wizard_gate_is_inverted", &TestTrisdicCityDialogue::test_the_wizard_gate_is_inverted);
        c.test("test_helena_points_at_zacharion", &TestTrisdicCityDialogue::test_helena_points_at_zacharion);
        c.test("test_greeting_names_the_role_not_the_person", &TestTrisdicCityDialogue::test_greeting_names_the_role_not_the_person);
        c.test("test_no_greeting_contains_a_personal_name", &TestTrisdicCityDialogue::test_no_greeting_contains_a_personal_name);
        c.test(
            "test_matches_the_shape_the_service_classes_already_use",
            &TestTrisdicCityDialogue::test_matches_the_shape_the_service_classes_already_use);
    });

}  // namespace ddd
