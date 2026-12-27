// Uebersetzt aus tests/test_sid_effect_prerenderer.gd
#include "tests/suite.h"

#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/sid_effect_prerenderer.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"

namespace ddd {

// Abweichung Nr. 351: Klangstellen werden in einem eigenen Thread vorab
// gerendert, damit der Anschlag im Kampf das Bild nicht anhaelt.
class TestSidEffectPrerenderer : public McpTestSuite {
    DDD_CLASS(TestSidEffectPrerenderer, McpTestSuite)
public:
    inline static const String CATALOG_PATH = "res://data/audio/original_sound_effects.json"_s;
    static constexpr Int WAIT_LIMIT_MSEC = 10000;

    String suite_name() override;
    Ref<OriginalSoundEffectCatalog> _catalog();
    TypedArray<Dictionary> _wait_for(Ref<SidEffectPrerenderer> prerenderer, Int count);
    void test_a_background_render_matches_the_direct_one();
    void test_variants_arrive_in_order_and_stop_ends_the_thread();
    void test_without_a_thread_nothing_is_queued();
};

String TestSidEffectPrerenderer::suite_name() {
    return "sid_effect_prerenderer"_s;
}

Ref<OriginalSoundEffectCatalog> TestSidEffectPrerenderer::_catalog() {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    assert_true(catalog->load_from_file(CATALOG_PATH));
    return catalog;
}

TypedArray<Dictionary> TestSidEffectPrerenderer::_wait_for(Ref<SidEffectPrerenderer> prerenderer, Int count) {
    TypedArray<Dictionary> done;
    Int started = Time::get_ticks_msec();
    while (done.size() < count && Time::get_ticks_msec() - started < WAIT_LIMIT_MSEC) {
        done.append_array(prerenderer->drain());
        OS::delay_msec(5);
    }
    return done;
}

// Der Thread liefert dasselbe wie der Hauptthread -- nur eben vorher.
void TestSidEffectPrerenderer::test_a_background_render_matches_the_direct_one() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Dictionary effect = catalog->get_effect("twnm_l5520"_s);
    Array sequence = array({effect});
    for (Variant id : each<Variant>(effect.get("sequence"_s, Array()))) {
        if (to_string(id) != "twnm_l5520"_s) {
            sequence.append(catalog->get_effect(to_string(id)));
        }
    }
    Ref<SidEffectRenderResult> direct = make<SidEffectRenderer>()->render_sequence(sequence);
    Ref<SidEffectPrerenderer> prerenderer = make<SidEffectPrerenderer>();
    prerenderer->start();
    prerenderer->request("twnm_l5520"_s, sequence, Dictionary(), SidEffectPrerenderer::Kind::CACHE);
    TypedArray<Dictionary> done = _wait_for(prerenderer, 1);
    prerenderer->stop();
    assert_eq(done.size(), 1, "der Thread hat geliefert"_s);
    if (done.is_empty()) {
        return;
    }
    Ref<SidEffectRenderResult> result = done[0]["result"_s].to<SidEffectRenderResult>();
    assert_eq(to_string(done[0]["key"_s]), "twnm_l5520"_s);
    assert_eq(to_int(done[0]["kind"_s]), SidEffectPrerenderer::Kind::CACHE);
    assert_true(result->is_audible());
    assert_true(
        absf(result->duration_seconds - direct->duration_seconds) < 0.0001,
        "%f gegen %f"_s % array({result->duration_seconds, direct->duration_seconds}));
    assert_eq(result->stream->data.size(), direct->stream->data.size());
}

// Der Vorrat einer Zufallsstelle: mehrere Auftraege, mehrere Fassungen.
void TestSidEffectPrerenderer::test_variants_arrive_in_order_and_stop_ends_the_thread() {
    Ref<OriginalSoundEffectCatalog> catalog = _catalog();
    Array sequence = array({catalog->get_effect("twna_l592"_s)});
    Ref<SidEffectPrerenderer> prerenderer = make<SidEffectPrerenderer>();
    prerenderer->start();
    assert_true(prerenderer->is_running());
    for (Int _i = 0; _i < 3; ++_i) {
        prerenderer->request("twna_l592"_s, sequence, Dictionary(), SidEffectPrerenderer::Kind::VARIANT);
    }
    TypedArray<Dictionary> done = _wait_for(prerenderer, 3);
    prerenderer->stop();
    assert_false(prerenderer->is_running(), "stop() beendet den Thread"_s);
    assert_eq(done.size(), 3, "drei Fassungen fuer den Vorrat"_s);
    for (Dictionary entry : done) {
        assert_eq(to_int(entry["kind"_s]), SidEffectPrerenderer::Kind::VARIANT);
        assert_true(cast<SidEffectRenderResult>(entry["result"_s])->is_audible());
    }
}

// Ohne laufenden Thread nimmt `request()` nichts an -- sonst wuchse die
// Warteschlange im Editor endlos.
void TestSidEffectPrerenderer::test_without_a_thread_nothing_is_queued() {
    Ref<SidEffectPrerenderer> prerenderer = make<SidEffectPrerenderer>();
    prerenderer->request("x"_s, Array(), Dictionary(), SidEffectPrerenderer::Kind::CACHE);
    assert_eq(prerenderer->pending_count(), 0);
    assert_eq(prerenderer->drain().size(), 0);
}

static const ClassBinder<TestSidEffectPrerenderer> binder_TestSidEffectPrerenderer(
    "TestSidEffectPrerenderer", "res://tests/test_sid_effect_prerenderer.gd", [](ClassInfo& c) {
        c.test(
            "test_a_background_render_matches_the_direct_one", &TestSidEffectPrerenderer::test_a_background_render_matches_the_direct_one);
        c.test(
            "test_variants_arrive_in_order_and_stop_ends_the_thread",
            &TestSidEffectPrerenderer::test_variants_arrive_in_order_and_stop_ends_the_thread);
        c.test("test_without_a_thread_nothing_is_queued", &TestSidEffectPrerenderer::test_without_a_thread_nothing_is_queued);
    });

}  // namespace ddd
