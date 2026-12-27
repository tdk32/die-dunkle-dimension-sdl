#include "game/audio/original_audio_catalog.h"

namespace ddd {

bool OriginalAudioCatalog::load_from_file(String path) {
    _events.clear();
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Audiomanifest nicht gefunden: %s"_s % path;
        return false;
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Audiomanifest konnte nicht geoeffnet werden: %s"_s % path;
        return false;
    }
    Ref<JSON> json = make<JSON>();
    if (json->parse(file->get_as_text()) != OK) {
        file->close();
        last_error = "Audiomanifest ist kein gueltiges JSON: %s"_s % path;
        return false;
    }
    file->close();
    Dictionary root = json->get_data().to<Dictionary>();
    Array entries = root.get("events"_s, Array()).to<Array>();
    for (Variant entry : entries) {
        if (is<Dictionary>(entry) && entry.to<Dictionary>().has("audio_id"_s)) {
            _events.set(entry.to<Dictionary>()["audio_id"_s], entry);
        }
    }
    return true;
}

bool OriginalAudioCatalog::has_event(String audio_id) {
    return _events.has(audio_id);
}

Dictionary OriginalAudioCatalog::get_event(String audio_id) {
    return _events.get(audio_id, Dictionary()).to<Dictionary>();
}

Array OriginalAudioCatalog::get_all_event_ids() {
    return _events.keys();
}

static const ClassBinder<OriginalAudioCatalog> binder_OriginalAudioCatalog(
    "OriginalAudioCatalog", "res://scripts/audio/original_audio_catalog.gd", [](ClassInfo& c) {
        c.method(
            "load_from_file", &OriginalAudioCatalog::load_from_file, [] { return array({OriginalAudioCatalog::DEFAULT_MANIFEST_PATH}); });
        c.method("has_event", &OriginalAudioCatalog::has_event);
        c.method("get_event", &OriginalAudioCatalog::get_event);
    });

}  // namespace ddd
