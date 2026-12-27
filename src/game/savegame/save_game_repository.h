// Uebersetzt aus scripts/savegame/save_game_repository.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SaveGameData;
class SaveGameMigrationService;
class SaveGameOperationResult;
class SaveGameSerializer;

class SaveGameRepository : public Resource {
    DDD_CLASS(SaveGameRepository, Resource)
public:
    inline static const String SAVE_DIR = "user://savegames"_s;
    // Zehn Speicherplaetze, 0-9.
    //
    // **Bewusste Uebernahme aus der G64-Auflage** (Nutzerentscheidung
    // 2026-08-19, siehe docs/original_edition_comparison.md Abschnitt 3.1):
    // unsere Auflage (Golden Disk / GDG-D64 / D81) kennt genau EINEN
    // Speicherstand, die Datei `DDD.SAVE`. Die G64-Fassung fragt statt dessen
    // "WAEHLE EINE NR. VON 0 BIS 9" und schreibt `DDD.SAV0`...`DDD.SAV9`
    // (`twna` Z. 612-615, `prep` Z. 132-136). Der Port folgt hier der G64.
    static constexpr Int MIN_SLOT = 0;
    static constexpr Int MAX_SLOT = 9;
    // Diagnoseschluessel, siehe die Erlaeuterung an seiner Verwendungsstelle.
    inline static const String WARNING_BACKUP_USED = "backup_used"_s;

    String base_dir;
    Ref<SaveGameSerializer> serializer;
    Ref<SaveGameMigrationService> migration_service;
    bool last_checksum_ok = false;
    String last_read_error;

    SaveGameRepository();
    static Int slot_from_keycode(Int keycode);
    void _init(String custom_base_dir = SAVE_DIR);
    Ref<SaveGameOperationResult> save(Ref<SaveGameData> save_game_data);
    Dictionary load(Int slot_id = 1);
    TypedArray<Int> list_slots();
    String get_slot_path(Int slot_id = 1);
    String get_backup_path(Int slot_id = 1);
    bool save_exists(Int slot_id = 1);
    bool backup_exists(Int slot_id = 1);
    Dictionary _load_from_path(String path, Int slot_id, bool used_backup);
    Ref<SaveGameData> _read_wrapped(String path);
    Dictionary _wrap_payload(Ref<SaveGameData> save_game_data);
    bool _ensure_dir();
    String _slot_path(Int slot_id);
    String _backup_path(Int slot_id);
    bool _is_valid_slot(Int slot_id);
    void _remove_file(String path);
};

}  // namespace ddd
