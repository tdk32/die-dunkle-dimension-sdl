// Uebersetzt aus scripts/savegame/save_game_migration_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SaveGameMigrationService : public Resource {
    DDD_CLASS(SaveGameMigrationService, Resource)
public:
    Dictionary migrate_dictionary(Dictionary data);
    bool can_load_dictionary(Dictionary data);
};

}  // namespace ddd
