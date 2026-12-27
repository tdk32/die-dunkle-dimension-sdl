#include "game/autoloads.h"

namespace ddd {

Ref<GameStateData>& GameState() {
    static Ref<GameStateData> value;
    return value;
}

Ref<OriginalAudioController>& OriginalAudio() {
    static Ref<OriginalAudioController> value;
    return value;
}

Ref<DeathFlowController>& DeathFlow() {
    static Ref<DeathFlowController> value;
    return value;
}

Ref<DisplayModeToggle>& DisplayMode() {
    static Ref<DisplayModeToggle> value;
    return value;
}

void install_autoloads() {
    Ref<Window> root = main_tree()->root;
    GameState() = make<GameStateData>();
    GameState()->name = "GameState"_s;
    OriginalAudio() = make<OriginalAudioController>();
    OriginalAudio()->name = "OriginalAudio"_s;
    DeathFlow() = make<DeathFlowController>();
    DeathFlow()->name = "DeathFlow"_s;
    DisplayMode() = make<DisplayModeToggle>();
    DisplayMode()->name = "DisplayMode"_s;
    root->add_child(GameState());
    root->add_child(OriginalAudio());
    root->add_child(DeathFlow());
    root->add_child(DisplayMode());
}

}  // namespace ddd
