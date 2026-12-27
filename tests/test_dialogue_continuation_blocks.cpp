// Uebersetzt aus tests/test_dialogue_continuation_blocks.gd
#include "tests/suite.h"

#include "game/herbalist/herbalist_conversation.h"
#include "game/quests/keyword_catalog.h"

namespace ddd {

// Antwortbloecke, die im Original nicht auf `GOTO400` enden, sondern in
// einen FREMDEN Block weiterlaufen. `tools/city_dialogue/apply_cities.py`
// meldet sie als "springt_weiter" und ruehrt sie bewusst nicht an -- ohne
// den Anhang waere die Antwort mitten im Satz abgeschnitten.
//
// Die fuenf gemeldeten Faelle und ihr Stand:
//
// | Fall | Ziel | Stand |
// |---|---|---|
// | `ackbah TAFE` | 3026 | war schon gebaut (samt Seitenumbruch) |
// | `mubrak GIFT` | 1090 | war schon gebaut (HerbalistConversation) |
// | `mubrak KELL` | 844 | hier |
// | `muspel ZIRB` | 3041 | hier |
// | `muspel TOTE` | 3041 | hier |
//
// Dazu `muspel SCHW`: das erste Wort der Sprungzeile Z. 435, das bei der
// Massenanwendung ausgefallen war (KNOB/GINS/BLUT waren da).
class TestDialogueContinuationBlocks : public McpTestSuite {
    DDD_CLASS(TestDialogueContinuationBlocks, McpTestSuite)
public:
    String suite_name() override;
    Dictionary _rule(String location_id, String npc_id, String keyword);
    Array _messages(Dictionary rule);
    TypedArray<Int> _breaks(Dictionary rule);
    void test_mubrak_kell_carries_the_headache_answer();
    void test_muspel_zirb_and_tote_end_on_the_shared_line();
    void test_all_four_common_ingredients_answer_alike();
    void test_ackbah_tafe_still_carries_the_ghor_hint();
    void test_mubrak_gift_hint_carries_its_continuation();
    void test_the_cartographers_address_is_white_between_the_page_breaks();
};

String TestDialogueContinuationBlocks::suite_name() {
    return "dialogue_continuation_blocks"_s;
}

Dictionary TestDialogueContinuationBlocks::_rule(String location_id, String npc_id, String keyword) {
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    return catalog->get_rule(location_id, npc_id, keyword);
}

Array TestDialogueContinuationBlocks::_messages(Dictionary rule) {
    return rule.get("messages"_s, Array()).to<Array>();
}

// JSON liefert Zahlen als float -- die Seitenumbruchindizes muessen fuer den
// Vergleich erst zu int werden (dieselbe Typfalle wie in
// KeywordInteractionService._int_array()).
TypedArray<Int> TestDialogueContinuationBlocks::_breaks(Dictionary rule) {
    TypedArray<Int> out;
    for (Variant value : each<Variant>(rule.get("messages_page_break_after"_s, Array()))) {
        out.append(to_int(value));
    }
    return out;
}

// `ddd.twnj.prg` Z. 1142 `GOSUB960:PRINT"ACH, ";:GOTO844`. Fuer H=15 trifft
// in Z. 844-858 erst Z. 851 zu; Z. 859 fuehrt auf Z. 839 (Punkt und
// GOTO400). Weil Z. 1142 mit `;` endet, stehen "ACH, " und "ICH HABE" auf
// DERSELBEN Bildschirmzeile.
void TestDialogueContinuationBlocks::test_mubrak_kell_carries_the_headache_answer() {
    Dictionary rule = _rule("mubrak"_s, "mubrak_waitress_01"_s, "KELL"_s);
    assert_false(rule.is_empty(), "mubrak KELL fehlt"_s);
    Array messages = _messages(rule);
    assert_eq(to_string(messages[0]), "BLÖDE FRAGE,"_s);
    assert_eq(to_string(messages[4]), "IST."_s, "Ende des eigenen Blocks (Z. 1141)"_s);
    assert_eq(to_string(messages[5]), "ACH, ICH HABE"_s, "Z. 1142 + Z. 851 auf einer Zeile"_s);
    assert_eq(to_string(messages[6]), "KOPFSCHMERZEN."_s);
    assert_eq(rule.get("echo"_s, ""_s), "NERIN"_s, "Z. 1140 ergaenzt KELL zu KELLNERIN"_s);
    // Z. 1142 beginnt mit GOSUB960 -- der Seitenumbruch sitzt hinter "IST.".
    assert_eq(_breaks(rule), array_of<Int>({4}));
}

// Z. 3042/3043 enden auf `GOTO3041`; die Schlusszeile "KAUFEN." gehoert dem
// gemeinsamen Block Z. 3040-3041 und fehlte deshalb.
void TestDialogueContinuationBlocks::test_muspel_zirb_and_tote_end_on_the_shared_line() {
    Dictionary zirb = _rule("muspel"_s, "muspel_wizard_01"_s, "ZIRB"_s);
    assert_false(zirb.is_empty(), "muspel ZIRB fehlt"_s);
    assert_eq(_messages(zirb), array({"DAS KANNST DU"_s, "NUR IN MADRAKSAN"_s, "KAUFEN."_s}));
    assert_eq(zirb.get("echo"_s, ""_s), "ELKRAUT"_s);
    Dictionary tote = _rule("muspel"_s, "muspel_wizard_01"_s, "TOTE"_s);
    assert_false(tote.is_empty(), "muspel TOTE fehlt"_s);
    assert_eq(_messages(tote), array({"DAS KANNST DU"_s, "BEI DEN ELFEN"_s, "KAUFEN."_s}));
    assert_eq(tote.get("echo"_s, ""_s), "NBLUME"_s);
}

// Z. 435 nennt vier Woerter, die alle auf denselben Block springen.
void TestDialogueContinuationBlocks::test_all_four_common_ingredients_answer_alike() {
    Array expected = array({"DAS KANNST DU"_s, "FAST ÜBERALL"_s, "KAUFEN."_s});
    for (String keyword : array_of<String>({"SCHW"_s, "KNOB"_s, "GINS"_s, "BLUT"_s})) {
        Dictionary rule = _rule("muspel"_s, "muspel_wizard_01"_s, keyword);
        assert_false(rule.is_empty(), "muspel %s fehlt"_s % keyword);
        assert_eq(_messages(rule), expected, "%s muss auf Z. 3040-3041 zeigen"_s % keyword);
        assert_eq(rule.get("echo"_s, ""_s), "..."_s, "Z. 3040 druckt drei Punkte als Ergaenzung"_s);
    }
}

// Die beiden bereits gebauten Faelle -- als Wachhund, damit sie nicht
// unbemerkt wieder auf ihren eigenen Block zusammenschrumpfen.
void TestDialogueContinuationBlocks::test_ackbah_tafe_still_carries_the_ghor_hint() {
    Dictionary rule = _rule("ackbah"_s, "ackbah_wizard_01"_s, "TAFE"_s);
    assert_false(rule.is_empty(), "ackbah TAFE fehlt"_s);
    String joined = " "_s.join(PackedStringArray(_messages(rule)));
    assert_contains(joined, "WERTVOLLSTEN"_s, "eigener Block Z. 3030-3033"_s);
    assert_contains(joined, "WORT 'GHOR'."_s, "Anhang Z. 3026-3029"_s);
    assert_eq(_breaks(rule), array_of<Int>({6}), "Z. 3026 beginnt mit GOSUB960"_s);
}

// Z. 1070-1071 enden auf `GOTO1090`. Der Anhang steht als dritte Seite in
// HerbalistConversation.POISON_HINT_PAGES, nicht in dialogue_rules.json --
// `GIFT` gehoert dort der Kraeuterfrau, die eine eigene Klasse hat.
void TestDialogueContinuationBlocks::test_mubrak_gift_hint_carries_its_continuation() {
    Array pages = HerbalistConversation::POISON_HINT_PAGES();
    assert_eq(pages.size(), 3);
    assert_eq(pages[0], array({"PSST!"_s}));
    assert_eq(pages[2], array({"WER HAT DIR DAS"_s, "ERZÄHLT?"_s}), "Z. 1090"_s);
}

// Die Autorenadresse des Burg-Kartographen steht im Original WEISS, die
// Rede ringsum in Hellgruen:
//
//     1061 …PRINT"AN DEN AUTOR:{13}":GOSUB960:SYS5681:PRINT"{05}GERMAN DESIGN{13}
//     1065 GOSUB960:PRINT"DU BEKOMMST DANN{13}":…
//
// `{05}` gilt bis zur naechsten Farbe, und die naechste kommt aus dem
// Seitenumbruch selbst: `GOSUB960` endet auf `{99}` (Z. 960). Die weisse
// Strecke ist damit exakt der Abschnitt ZWISCHEN den beiden
// Seitenumbruechen des Blocks -- deshalb prueft dieser Test die Emphasis
// gegen `messages_page_break_after` statt gegen feste Zeilennummern.
//
// Es ist neben `twnk` Z. 2842 (`RÜCKWÄRTS`) die einzige Textfarbe in allen
// Gespraechstreibern: `PRINT"{05}` kommt sonst nur als Eingabecursor vor
// (Z. 105 und 900).
void TestDialogueContinuationBlocks::test_the_cartographers_address_is_white_between_the_page_breaks() {
    Dictionary rule = _rule("castle"_s, "castle_cartographer_01"_s, "KART"_s);
    assert_false(rule.is_empty(), "Regel castle/KART fehlt"_s);
    Array messages = _messages(rule);
    TypedArray<Int> breaks = _breaks(rule);
    assert_eq(breaks.size(), 2, "Z. 1061 und Z. 1065 rufen je GOSUB960"_s);
    Dictionary emphasis = rule.get("messages_emphasis"_s, Dictionary()).to<Dictionary>();
    assert_false(emphasis.is_empty(), "die Adresse braucht ihre Weissfaerbung"_s);
    for (Int index = 0, index_end = messages.size(); index < index_end; ++index) {
        String line = messages[index].to<String>();
        bool is_white = index > breaks[0] && index <= breaks[1];
        if (is_white && !line.is_empty()) {
            if (!emphasis.has(str(index))) {
                assert_true(false, "Zeile %d ('%s') liegt zwischen den Umbruechen und muss weiss sein"_s % array({index, line}));
                continue;
            }
            assert_eq(to_int(emphasis[str(index)]), line.length(), "Zeile %d ist GANZ weiss, nicht nur teilweise"_s % index);
        } else {
            // Das bewegliche Pruefmass: davor und danach steht die Redefarbe.
            // Ohne diese Haelfte waere der Test auch dann gruen, wenn der
            // ganze Block weiss waere.
            assert_false(emphasis.has(str(index)), "Zeile %d ('%s') steht in der Redefarbe"_s % array({index, line}));
        }
    }
}

static const ClassBinder<TestDialogueContinuationBlocks> binder_TestDialogueContinuationBlocks(
    "TestDialogueContinuationBlocks", "res://tests/test_dialogue_continuation_blocks.gd", [](ClassInfo& c) {
        c.test(
            "test_mubrak_kell_carries_the_headache_answer", &TestDialogueContinuationBlocks::test_mubrak_kell_carries_the_headache_answer);
        c.test(
            "test_muspel_zirb_and_tote_end_on_the_shared_line",
            &TestDialogueContinuationBlocks::test_muspel_zirb_and_tote_end_on_the_shared_line);
        c.test(
            "test_all_four_common_ingredients_answer_alike",
            &TestDialogueContinuationBlocks::test_all_four_common_ingredients_answer_alike);
        c.test(
            "test_ackbah_tafe_still_carries_the_ghor_hint", &TestDialogueContinuationBlocks::test_ackbah_tafe_still_carries_the_ghor_hint);
        c.test(
            "test_mubrak_gift_hint_carries_its_continuation",
            &TestDialogueContinuationBlocks::test_mubrak_gift_hint_carries_its_continuation);
        c.test(
            "test_the_cartographers_address_is_white_between_the_page_breaks",
            &TestDialogueContinuationBlocks::test_the_cartographers_address_is_white_between_the_page_breaks);
    });

}  // namespace ddd
