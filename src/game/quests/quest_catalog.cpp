#include "game/quests/quest_catalog.h"

namespace ddd {

bool QuestCatalog::load_default(String path) {
    quests.clear();
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Datei nicht gefunden: %s"_s % path;
        return false;
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (!is<Dictionary>(parsed)) {
        last_error = "QuestCatalog: Ungueltiges JSON."_s;
        return false;
    }
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("quests"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        String quest_id = to_string(entry.to<Dictionary>().get("quest_id"_s, ""_s));
        if (quest_id.is_empty()) {
            last_error = "QuestCatalog: Quest ohne ID."_s;
            return false;
        }
        quests.set(quest_id, entry);
    }
    return true;
}

Dictionary QuestCatalog::get_quest(String quest_id) {
    return quests.get(quest_id, Dictionary()).to<Dictionary>();
}

static const ClassBinder<QuestCatalog> binder_QuestCatalog("QuestCatalog", "res://scripts/quests/quest_catalog.gd", [](ClassInfo& c) {
    c.field("quests", &QuestCatalog::quests);
});

}  // namespace ddd
