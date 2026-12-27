// Uebersetzt aus tests/test_keyword_abort_is_one_rule.gd
#include "tests/suite.h"

#include "game/cities/city_gate_conversation.h"
#include "game/cities/city_keyword_abort.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/fire_castle/fire_castle_dialogue_data.h"
#include "game/fire_castle/fire_castle_dialogue_loader.h"
#include "game/herbalist/herbalist_conversation.h"
#include "game/locations/cerfax_dialogue_data.h"
#include "game/locations/cerfax_dialogue_loader.h"
#include "game/old_sailors/old_sailor_conversation.h"
#include "game/quests/npc_keyword_conversation.h"

namespace ddd {

// Der Fuenf-Prozent-Gespraechsabbruch ist EINE Originalregel mit DREI
// Umsetzungen im Port (Abweichung Nr. 123).
//
// Das Original hat die Zeile in dreizehn Treibern:
//
//     twnd Z. 400  GOSUB900:IFRND(TI)<.05THENPRINT" {HOME}":GOTO880
//
// wortgleich in `twnc`, `twnd`-`twnl` und `twno`, und als Zeile 410 in der
// Druidenhuette `twnb` (dort mit `GOTO451` -- demselben Abschied, den auch
// WIED ansteuert, nur ohne die Wortergaenzung "ERSEHEN.").
//
// Der Port setzt sie an drei Stellen getrennt um:
//
//   Staedte, Schloss, Orden -> CityKeywordAbort (Konstante 0.05)
//   Druidenhuette           -> data/locations/cerfax_dialogue.json
//   Feuerburg               -> data/fire_castle/dialogue.json
//
// Jede der drei hat ihre eigenen Tests -- aber die beiden Datendateien
// wurden von keinem geprueft: die Suiten setzen `abort_chance` selbst.
// Wer den Wert in einer JSON auf 0 setzt, bekommt einen gruenen Gesamtlauf
// und ein Gespraech, das nie mehr abbricht. Genau das prueft diese Suite.
class TestKeywordAbortIsOneRule : public McpTestSuite {
    DDD_CLASS(TestKeywordAbortIsOneRule, McpTestSuite)
public:
    inline static const String CERFAX_PATH = "res://data/locations/cerfax_dialogue.json"_s;
    static constexpr double ORIGINAL_CHANCE = 0.05;
    // Die acht Portklassen, die durch `GOSUB900`/Z. 400 fuehren.
    static const TypedArray<String>& KEYWORD_CONVERSATION_SCRIPTS();

    String suite_name() override;
    void test_all_three_implementations_carry_the_same_original_chance();
    void test_the_loaders_read_the_value_instead_of_hardcoding_it();
    void test_the_roll_happens_once_per_word_not_per_letter();
    void test_the_farewell_return_rolls_too();
    void test_every_keyword_class_knows_the_farewell_abort();
    void test_a_half_typed_word_never_says_farewell();
};

const TypedArray<String>& TestKeywordAbortIsOneRule::KEYWORD_CONVERSATION_SCRIPTS() {
    static const TypedArray<String> value = array_of<String>(
        {"res://scripts/quests/npc_keyword_conversation.gd"_s, "res://scripts/healing/healing_conversation.gd"_s,
         "res://scripts/herbalist/herbalist_conversation.gd"_s, "res://scripts/innkeepers/innkeeper_conversation.gd"_s,
         "res://scripts/kings/king_conversation.gd"_s, "res://scripts/training/training_conversation.gd"_s,
         "res://scripts/old_sailors/old_sailor_conversation.gd"_s, "res://scripts/cities/city_gate_conversation.gd"_s});
    return value;
}

String TestKeywordAbortIsOneRule::suite_name() {
    return "keyword_abort_is_one_rule"_s;
}

// Die Regel: alle drei Umsetzungen tragen denselben Originalwert -- und
// zwar dort, wo das Spiel ihn liest. Geladen wird ueber die echten Loader,
// nicht per JSON.parse: ein Loader, der den Schluessel gar nicht mehr
// liest, faellt sonst nicht auf.
void TestKeywordAbortIsOneRule::test_all_three_implementations_carry_the_same_original_chance() {
    assert_eq(CityKeywordAbort::DEFAULT_CHANCE, ORIGINAL_CHANCE, "CityKeywordAbort"_s);
    Ref<CerfaxDialogueLoader> cerfax_loader = make<CerfaxDialogueLoader>();
    Ref<CerfaxDialogueData> cerfax = cerfax_loader->load_from_file(CERFAX_PATH);
    assert_true(cerfax != nullptr, "cerfax_dialogue.json nicht ladbar"_s);
    assert_eq(cerfax->abort_chance, ORIGINAL_CHANCE, "Druidenhuette (twnb Z. 410)"_s);
    Ref<FireCastleDialogueLoader> castle_loader = make<FireCastleDialogueLoader>();
    Ref<FireCastleDialogueData> castle = castle_loader->load_from_file();
    assert_true(castle != nullptr, "fire_castle/dialogue.json nicht ladbar"_s);
    assert_eq(castle->abort_chance, ORIGINAL_CHANCE, "Feuerburg (twno Z. 400)"_s);
}

// Bewegliches Pruefmass zum Test darueber. Ein Vergleich gegen `0.05` waere
// auch dann gruen, wenn beide Loader die Zahl fest verdrahteten und den
// Schluessel gar nicht mehr laesen. Der Rueckfallwert der Loader ist
// deshalb `0.0` -- fehlt der Schluessel, bricht der Test oben.
void TestKeywordAbortIsOneRule::test_the_loaders_read_the_value_instead_of_hardcoding_it() {
    Ref<CerfaxDialogueLoader> cerfax_loader = make<CerfaxDialogueLoader>();
    Ref<CerfaxDialogueData> cerfax = cerfax_loader->load_from_file("res://data/locations/does_not_exist.json"_s);
    assert_true(
        cerfax == nullptr || cerfax->abort_chance == 0.0,
        "CerfaxDialogueLoader liefert 0.05 auch ohne Datei -- der Wert ist fest verdrahtet"_s);
    Ref<FireCastleDialogueLoader> castle_loader = make<FireCastleDialogueLoader>();
    Ref<FireCastleDialogueData> castle = castle_loader->load_from_file("res://data/fire_castle/does_not_exist.json"_s);
    assert_true(castle == nullptr || castle->abort_chance == 0.0, "FireCastleDialogueLoader liefert 0.05 auch ohne Datei"_s);
}

// Und die Regel muss auch greifen. `CityKeywordAbort` wuerfelt nur beim
// VERVOLLSTAENDIGENDEN Buchstaben (Original Z. 930 `IFZ=4`) -- waehrend der
// Eingabe kennt das Original keinen Abbruch. Bei Chance 1.0 muss der vierte
// Buchstabe abbrechen und die drei davor nicht.
void TestKeywordAbortIsOneRule::test_the_roll_happens_once_per_word_not_per_letter() {
    Ref<CityKeywordAbort> abort = make<CityKeywordAbort>();
    abort->chance = 1.0;
    assert_false(abort->should_abort(0), "erster Buchstabe"_s);
    assert_false(abort->should_abort(1), "zweiter Buchstabe"_s);
    assert_false(abort->should_abort(2), "dritter Buchstabe"_s);
    assert_true(abort->should_abort(3), "vierter Buchstabe vervollstaendigt das Wort"_s);
}

// ----- Der zweite Rueckweg aus GOSUB900 (Abweichung Nr. 214.8.5) ---------

// `GOSUB900` kehrt auf ZWEI Wegen zurueck, und Z. 400 wuerfelt hinter
// beiden:
//
//     910 GETU$:IFU$=CHR$(13)ANDZ=0THENN$="WIED":PRINTN$;:RETURN
//     930 PRINTU$"…";:N$=N$+U$:Z=Z+1:IFZ=4THENRETURN
//
// Der Port kannte bis 2026-09-04 nur Z. 930. Ein RETURN mit halb getipptem
// Wort faellt dagegen auf Z. 920 durch und wuerfelt NIE.
void TestKeywordAbortIsOneRule::test_the_farewell_return_rolls_too() {
    Ref<CityKeywordAbort> abort = make<CityKeywordAbort>();
    abort->chance = 1.0;
    assert_true(abort->should_abort_on_farewell(true), "RETURN auf leerer Zeile"_s);
    assert_false(abort->should_abort_on_farewell(false), "RETURN mit halbem Wort"_s);
}

// **Bewegliches Pruefmass gegen die Vollstaendigkeit.** Die Originalzeile
// steht in zwoelf Treibern, und im Port fuehren ACHT Klassen durch sie
// hindurch. Wer eine neunte baut und diese Methoden vergisst, faellt hier
// auf -- nicht erst im Spiel.
//
// Geprueft wird ueber die Methodenliste des Skripts, nicht ueber Instanzen:
// die Haelfte dieser Klassen braucht im Konstruktor Daten aus dem Spiel.
void TestKeywordAbortIsOneRule::test_every_keyword_class_knows_the_farewell_abort() {
    for (String path : KEYWORD_CONVERSATION_SCRIPTS()) {
        Ref<Script> script = cast<Script>(load(path));
        assert_true(script != nullptr, "Skript fehlt: %s"_s % path);
        TypedArray<String> names;
        for (Dictionary entry : script->get_script_method_list()) {
            names.append(to_string(entry.get("name"_s, ""_s)));
        }
        for (String method : array_of<String>({"can_say_farewell"_s, "abort_farewell"_s, "abort"_s, "handle_enter"_s})) {
            assert_true(names.has(method), "%s kennt %s() nicht"_s % array({path, method}));
        }
    }
}

// Und die Methoden muessen auch das Richtige tun. `IFU$=CHR$(13)ANDZ=0`:
// ein RETURN mit halb getipptem Wort faellt im Original auf Z. 920 durch
// und kommt nie bis zum Wurf in Z. 400. Geprueft an den vier Klassen, die
// sich ohne Spieldaten bauen lassen.
//
// Und `abort_farewell()` muss dieselbe Bedingung tragen wie
// `can_say_farewell()` -- sonst wuerfelt der Controller und der Abbruch
// verpufft, oder umgekehrt.
void TestKeywordAbortIsOneRule::test_a_half_typed_word_never_says_farewell() {
    Dictionary conversations = dict(
        {{"NpcKeywordConversation"_s, make<NpcKeywordConversation>()},
         {"HerbalistConversation"_s, make<HerbalistConversation>()},
         {"OldSailorConversation"_s, make<OldSailorConversation>()},
         {"CityGateConversation"_s, make<CityGateConversation>()}});
    for (Variant class_label : conversations.keys()) {
        Ref<Object> conversation = conversations[class_label].to<Object>();
        set_prop(conversation, "input_buffer"_s, "HEI"_s);
        assert_false(invoke(conversation, "can_say_farewell"_s).to<bool>(), "%s wuerfelt nach einem halb getippten Wort"_s % class_label);
        assert_true(
            invoke(conversation, "abort_farewell"_s).to<Array>().is_empty(), "%s bricht nach einem halb getippten Wort ab"_s % class_label);
    }
    // Die Gegenprobe, damit der Test nicht bloss immer leer sieht. Drei der
    // vier Klassen stehen frisch schon in der Schluesselwortabfrage
    // (`NpcKeywordConversation` wird erst durch ein Ansprechen aktiv), dort
    // muessen mit leerem Puffer BEIDE Seiten anschlagen.
    for (Variant ready : array({make<HerbalistConversation>(), make<OldSailorConversation>(), make<CityGateConversation>()})) {
        assert_true(invoke(ready, "can_say_farewell"_s).to<bool>(), "leere Zeile sagt nicht auf Wiedersehen"_s);
        Array steps = invoke(ready, "abort_farewell"_s).to<Array>();
        assert_false(steps.is_empty(), "leere Zeile liefert keine Abbruchschritte"_s);
        // Z. 910 druckt `WIED`, erst Z. 400 haengt das Leerzeichen an.
        assert_eq(prop(steps[0], "kind"_s), LocationDialogueStep::Kind::APPEND, "erster Schritt"_s);
        assert_eq(prop(steps[0], "text"_s), "WIED"_s, "Z. 910 `PRINTN$;`"_s);
        assert_eq(prop(steps[1], "text"_s), " "_s, "Z. 400 `PRINT\" {13}\"`"_s);
    }
}

static const ClassBinder<TestKeywordAbortIsOneRule> binder_TestKeywordAbortIsOneRule(
    "TestKeywordAbortIsOneRule", "res://tests/test_keyword_abort_is_one_rule.gd", [](ClassInfo& c) {
        c.test(
            "test_all_three_implementations_carry_the_same_original_chance",
            &TestKeywordAbortIsOneRule::test_all_three_implementations_carry_the_same_original_chance);
        c.test(
            "test_the_loaders_read_the_value_instead_of_hardcoding_it",
            &TestKeywordAbortIsOneRule::test_the_loaders_read_the_value_instead_of_hardcoding_it);
        c.test(
            "test_the_roll_happens_once_per_word_not_per_letter",
            &TestKeywordAbortIsOneRule::test_the_roll_happens_once_per_word_not_per_letter);
        c.test("test_the_farewell_return_rolls_too", &TestKeywordAbortIsOneRule::test_the_farewell_return_rolls_too);
        c.test(
            "test_every_keyword_class_knows_the_farewell_abort",
            &TestKeywordAbortIsOneRule::test_every_keyword_class_knows_the_farewell_abort);
        c.test("test_a_half_typed_word_never_says_farewell", &TestKeywordAbortIsOneRule::test_a_half_typed_word_never_says_farewell);
    });

}  // namespace ddd
