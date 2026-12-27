#include "game/ui/pause_banner_view.h"
#include "tests/suite.h"

namespace ddd {

// Ein Bild der Laufzeitschicht ruft jeden Knoten genau einmal.
class TestFrameHooks : public McpTestSuite {
    DDD_CLASS(TestFrameHooks, McpTestSuite)
public:
    String suite_name() override {
        return "frame_hooks"_s;
    }

    // `PauseBannerView` hat eine eigene Methode `advance`; frueher traf ihr Name einen Haken der Laufzeitschicht, und die Anzeige lief doppelt
    // so schnell.
    void test_the_pause_banner_runs_at_single_speed() {
        const Ref<PauseBannerView> banner = make<PauseBannerView>();
        banner->blink_seconds = 100.0;
        main_tree()->root->add_child(banner);
        const double before = banner->_elapsed;
        main_tree()->advance(0.25);
        assert_eq(banner->_elapsed - before, 0.25);
        banner->free();
    }
};

static const ClassBinder<TestFrameHooks> binder_TestFrameHooks("TestFrameHooks", "res://tests/engine/test_frame_hooks.gd", [](ClassInfo& c) {
    c.test("test_the_pause_banner_runs_at_single_speed", &TestFrameHooks::test_the_pause_banner_runs_at_single_speed);
});

}  // namespace ddd
