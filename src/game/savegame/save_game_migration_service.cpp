#include "game/savegame/save_game_migration_service.h"

#include "game/savegame/save_game_data.h"

namespace ddd {

Dictionary SaveGameMigrationService::migrate_dictionary(Dictionary data) {
    Int version = to_int(data.get("format_version"_s, 0));
    if (version == SaveGameData::FORMAT_VERSION) {
        return data.duplicate(true);
    }
    return Dictionary();
}

bool SaveGameMigrationService::can_load_dictionary(Dictionary data) {
    Int version = to_int(data.get("format_version"_s, 0));
    return version == SaveGameData::FORMAT_VERSION;
}

static const ClassBinder<SaveGameMigrationService> binder_SaveGameMigrationService(
    "SaveGameMigrationService", "res://scripts/savegame/save_game_migration_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
