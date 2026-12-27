#include "game/savegame/save_game_repository.h"

#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_migration_service.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_serializer.h"

namespace ddd {

SaveGameRepository::SaveGameRepository() {
    base_dir = SAVE_DIR;
    serializer = make<SaveGameSerializer>();
    migration_service = make<SaveGameMigrationService>();
}

// Ziffer 0-9 auf der Haupt- oder der Zehnertastatur -> Speicherplatz,
// sonst -1. Beide Ziffernabfragen des Originals (Speichern auf der
// Weltkarte, `twna` Z. 613; Laden im Startmenue, `prep` Z. 134) pruefen
// wortgleich `IFU$<"0"ORU$>"9"` -- deshalb liegt die Umsetzung hier, bei
// MIN_SLOT/MAX_SLOT, und nicht zweimal in den Views.
Int SaveGameRepository::slot_from_keycode(Int keycode) {
    if (keycode >= KEY_0 && keycode <= KEY_9) {
        return keycode - KEY_0;
    }
    if (keycode >= KEY_KP_0 && keycode <= KEY_KP_9) {
        return keycode - KEY_KP_0;
    }
    return -1;
}

void SaveGameRepository::_init(String custom_base_dir) {
    base_dir = custom_base_dir;
}

Ref<SaveGameOperationResult> SaveGameRepository::save(Ref<SaveGameData> save_game_data) {
    if (save_game_data == nullptr) {
        return SaveGameOperationResult::fail("save"_s, 1, "save_data_missing"_s);
    }
    Int slot = save_game_data->slot_id;
    if (!_is_valid_slot(slot)) {
        return SaveGameOperationResult::fail("save"_s, slot, "invalid_slot"_s);
    }
    Ref<SaveGameOperationResult> validation = save_game_data->validate();
    if (!validation->success) {
        validation->operation = "save"_s;
        return validation;
    }
    if (!_ensure_dir()) {
        return SaveGameOperationResult::fail("save"_s, slot, "directory_not_writable"_s, _slot_path(slot));
    }
    String path = _slot_path(slot);
    String temp_path = "%s.tmp"_s % path;
    String backup_path = _backup_path(slot);
    Dictionary wrapper = _wrap_payload(save_game_data);
    String text = JSON::stringify(wrapper, "\t"_s, true);
    Ref<FileAccess> file = FileAccess::open(temp_path, FileAccess::WRITE);
    if (file == nullptr) {
        return SaveGameOperationResult::fail("save"_s, slot, "temp_write_failed"_s, temp_path);
    }
    file->store_string(text);
    file->flush();
    file->close();
    Ref<SaveGameData> verify = _read_wrapped(temp_path);
    if (verify == nullptr) {
        _remove_file(temp_path);
        return SaveGameOperationResult::fail("save"_s, slot, "temp_verify_failed"_s, temp_path);
    }
    if (FileAccess::file_exists(path)) {
        _remove_file(backup_path);
        if (DirAccess::rename_absolute(ProjectSettings::globalize_path(path), ProjectSettings::globalize_path(backup_path)) != OK) {
            _remove_file(temp_path);
            return SaveGameOperationResult::fail("save"_s, slot, "backup_rename_failed"_s, path);
        }
    }
    if (DirAccess::rename_absolute(ProjectSettings::globalize_path(temp_path), ProjectSettings::globalize_path(path)) != OK) {
        _remove_file(temp_path);
        return SaveGameOperationResult::fail("save"_s, slot, "atomic_rename_failed"_s, path);
    }
    Ref<SaveGameOperationResult> result = SaveGameOperationResult::ok("save"_s, slot, path);
    result->format_version = save_game_data->format_version;
    // ENTFERNT 2026-08-16 (Nr. 70.6): hier stand
    // `result.add_message("SPIEL GESPEICHERT.")`. Der Text kommt im Original
    // nicht vor -- Z. 462 meldet `OK, SPEICHERE...`, und die Weltkarte druckt
    // das seit Nr. 70 selbst. Gelesen wurde die Meldung ohnehin nur von der
    // inzwischen entfernten SaveLoadConversation.
    return result;
}

Dictionary SaveGameRepository::load(Int slot_id) {
    Dictionary primary = _load_from_path(_slot_path(slot_id), slot_id, false);
    if (truthy(prop(primary["result"_s], "success"_s))) {
        return primary;
    }
    if (prop(primary["result"_s], "blocked_reason"_s) == "save_version_too_new"_s) {
        return primary;
    }
    Dictionary backup = _load_from_path(_backup_path(slot_id), slot_id, true);
    if (truthy(prop(backup["result"_s], "success"_s))) {
        // **Porterfindung, kein Originaltext** (Abweichung Nr. 136). Das
        // Original hat weder eine Sicherungskopie noch einen Warnkanal:
        // `twna` Z. 462 schreibt `DDD.SAVE` und prueft nichts.
        //
        // Sie steht als Diagnose und wird von KEINEM Anzeigepfad gelesen --
        // `SaveGameOperationResult.warnings` hat ausser dieser Zeile keinen
        // Schreiber und keinen Leser. Deshalb ist sie ein Schluessel, kein
        // Satz: als deutscher Grosstext von 22 Zeichen sah sie aus wie eine
        // Meldung fuers 16 Zeichen breite Fenster und waere dort zu
        // `BACKUP WIRD VERW` / `ENDET.` zerfallen.
        invoke(backup["result"_s], "add_warning"_s, WARNING_BACKUP_USED);
        return backup;
    }
    if (prop(primary["result"_s], "blocked_reason"_s) == "slot_missing"_s
        && prop(backup["result"_s], "blocked_reason"_s) != "slot_missing"_s) {
        return backup;
    }
    return dict({{"result"_s, primary["result"_s]}, {"save_game_data"_s, Variant()}});
}

TypedArray<Int> SaveGameRepository::list_slots() {
    TypedArray<Int> slots;
    for (Int slot = MIN_SLOT, slot_end = MAX_SLOT + 1; slot < slot_end; ++slot) {
        if (FileAccess::file_exists(_slot_path(slot))) {
            slots.append(slot);
        }
    }
    return slots;
}

String SaveGameRepository::get_slot_path(Int slot_id) {
    return _slot_path(slot_id);
}

String SaveGameRepository::get_backup_path(Int slot_id) {
    return _backup_path(slot_id);
}

bool SaveGameRepository::save_exists(Int slot_id) {
    return FileAccess::file_exists(_slot_path(slot_id));
}

bool SaveGameRepository::backup_exists(Int slot_id) {
    return FileAccess::file_exists(_backup_path(slot_id));
}

Dictionary SaveGameRepository::_load_from_path(String path, Int slot_id, bool used_backup) {
    if (!FileAccess::file_exists(path)) {
        return dict(
            {{"result"_s, SaveGameOperationResult::fail("load"_s, slot_id, "slot_missing"_s, path)}, {"save_game_data"_s, Variant()}});
    }
    Ref<SaveGameData> wrapped = _read_wrapped(path);
    if (wrapped == nullptr) {
        String reason = !last_read_error.is_empty() ? last_read_error : "save_corrupt"_s;
        return dict({{"result"_s, SaveGameOperationResult::fail("load"_s, slot_id, reason, path)}, {"save_game_data"_s, Variant()}});
    }
    Ref<SaveGameOperationResult> result = SaveGameOperationResult::ok("load"_s, slot_id, path);
    result->used_backup = used_backup;
    result->format_version = wrapped->format_version;
    result->add_message("SPIEL GELADEN."_s);
    return dict({{"result"_s, result}, {"save_game_data"_s, wrapped}});
}

Ref<SaveGameData> SaveGameRepository::_read_wrapped(String path) {
    last_read_error = ""_s;
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_checksum_ok = false;
        last_read_error = "save_corrupt"_s;
        return nullptr;
    }
    String text = file->get_as_text();
    file->close();
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        last_checksum_ok = false;
        last_read_error = "save_corrupt"_s;
        return nullptr;
    }
    Variant root = json->get_data();
    if (!is<Dictionary>(root)) {
        last_checksum_ok = false;
        last_read_error = "save_corrupt"_s;
        return nullptr;
    }
    Dictionary wrapper = root.to<Dictionary>();
    Variant payload = wrapper.get("payload"_s, Variant());
    if (!is<Dictionary>(payload)) {
        last_checksum_ok = false;
        last_read_error = "save_corrupt"_s;
        return nullptr;
    }
    String checksum = to_string(wrapper.get("checksum_sha256"_s, ""_s));
    String payload_text = JSON::stringify(payload, ""_s, true);
    last_checksum_ok = checksum == payload_text.sha256_text();
    if (!last_checksum_ok) {
        last_read_error = "checksum_mismatch"_s;
        return nullptr;
    }
    Dictionary payload_dictionary = payload.to<Dictionary>();
    Int version = to_int(payload_dictionary.get("format_version"_s, 0));
    if (version > SaveGameData::FORMAT_VERSION) {
        last_read_error = "save_version_too_new"_s;
        return nullptr;
    }
    Dictionary migrated = migration_service->migrate_dictionary(payload_dictionary);
    if (migrated.is_empty()) {
        last_read_error = "unsupported_format_version"_s;
        return nullptr;
    }
    Ref<SaveGameData> save_data = serializer->from_dictionary(migrated);
    if (save_data == nullptr) {
        last_read_error = "save_corrupt"_s;
        return nullptr;
    }
    Ref<SaveGameOperationResult> validation = save_data->validate();
    if (!validation->success) {
        last_read_error = validation->blocked_reason;
        return nullptr;
    }
    return save_data;
}

Dictionary SaveGameRepository::_wrap_payload(Ref<SaveGameData> save_game_data) {
    Dictionary payload = serializer->to_dictionary(save_game_data);
    String payload_text = JSON::stringify(payload, ""_s, true);
    Variant parsed_payload = JSON::parse_string(payload_text);
    String checksum_text = JSON::stringify(parsed_payload, ""_s, true);
    return dict({{"checksum_sha256"_s, checksum_text.sha256_text()}, {"payload"_s, payload}});
}

bool SaveGameRepository::_ensure_dir() {
    if (DirAccess::dir_exists_absolute(ProjectSettings::globalize_path(base_dir))) {
        return true;
    }
    return DirAccess::make_dir_recursive_absolute(ProjectSettings::globalize_path(base_dir)) == OK;
}

String SaveGameRepository::_slot_path(Int slot_id) {
    return "%s/slot_%d.json"_s % array({base_dir, slot_id});
}

String SaveGameRepository::_backup_path(Int slot_id) {
    return "%s/slot_%d.json.bak"_s % array({base_dir, slot_id});
}

bool SaveGameRepository::_is_valid_slot(Int slot_id) {
    return slot_id >= MIN_SLOT && slot_id <= MAX_SLOT;
}

void SaveGameRepository::_remove_file(String path) {
    if (FileAccess::file_exists(path)) {
        DirAccess::remove_absolute(ProjectSettings::globalize_path(path));
    }
}

static const ClassBinder<SaveGameRepository> binder_SaveGameRepository(
    "SaveGameRepository", "res://scripts/savegame/save_game_repository.gd", [](ClassInfo& c) {
        c.method("save", &SaveGameRepository::save);
        c.method("load", &SaveGameRepository::load, [] { return array({1}); });
        c.method("save_exists", &SaveGameRepository::save_exists, [] { return array({1}); });
        c.method("backup_exists", &SaveGameRepository::backup_exists, [] { return array({1}); });
    });

}  // namespace ddd
