// Die Dunkle Dimension -- Programmstart.
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "engine/files.h"
#include "game/autoloads.h"
#include "platform/app.h"
#include "platform/replay.h"

using namespace ddd;

namespace {

// Uebernimmt beim ersten Start die Spielstaende der Godot-Fassung. Die Vorlagen bleiben unveraendert liegen.
void import_godot_savegames() {
    const String own = ProjectSettings::globalize_path("user://savegames"_s);
    const String base = OS::get_user_data_dir().get_base_dir();
    const String theirs = base.path_join("Godot/app_userdata/Die Dunkle Dimension/savegames"_s);
    if (!OS::get_environment("DDD_USER_DIR"_s).is_empty() || DirAccess::dir_exists_absolute(own) || !DirAccess::dir_exists_absolute(theirs))
        return;
    DirAccess::make_dir_recursive_absolute(own);
    for (const String name : DirAccess::get_files_at(theirs)) {
        std::error_code ignored;
        std::filesystem::copy_file(files::to_path(theirs.path_join(name)), files::to_path(own.path_join(name)), ignored);
    }
}

void start_game() {
    install_autoloads();
    main_tree()->change_scene_to_file(convert<String>(ProjectSettings::get_setting("application/run/main_scene"_s)));
}

int run_window() {
    App app;
    if (!app.open())
        return 1;
    import_godot_savegames();
    start_game();
    return app.run();
}

int run(int argc, char** argv) {
    std::string replay, output = ".";
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument.starts_with("--replay="))
            replay = argument.substr(9);
        else if (argument.starts_with("--out="))
            output = argument.substr(6);
        else
            OS::arguments.append(String(argument));
    }
    if (!FileAccess::file_exists("res://scenes/boot/boot.tscn"_s)) {
        show_start_error("Die Spieldaten (Ordner data, assets und scenes) fehlen.");
        return 1;
    }
    try {
        if (!replay.empty()) {
            Time::fixed_usec = 0;
            global_random().set_seed(1);
            RandomNumberGenerator::fixed_seed = 0;
            start_game();
            return run_replay(replay, output);
        }
        return run_window();
    } catch (const std::exception& error) {
        // Eine Wiedergabe laeuft ohne Zuschauer: kein Fenster, das auf einen Klick wartet
        if (replay.empty())
            show_start_error(error.what());
        else
            std::fprintf(stderr, "FEHLER: %s\n", error.what());
        return 1;
    }
}

} // namespace

int main(int argc, char** argv) {
    const int code = run(argc, argv);
    std::fflush(stdout);
    // Ohne Abbau des Szenenbaums enden: im Hintergrund koennen noch Klaenge berechnet werden, das Betriebssystem raeumt auf.
    std::_Exit(code);
}
