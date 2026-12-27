#include "game/quests/quest_item_state.h"

namespace ddd {

bool QuestItemState::load_default(String path) {
    definitions.clear();
    amounts.clear();
    last_error = ""_s;
    Variant root = _load_json(path);
    if (!is<Dictionary>(root)) {
        return false;
    }
    for (Variant entry : each<Variant>(root.to<Dictionary>().get("quest_items"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        String item_id = to_string(entry.to<Dictionary>().get("item_id"_s, ""_s));
        if (item_id.is_empty()) {
            last_error = "QuestItemState: Gegenstand ohne ID."_s;
            return false;
        }
        definitions.set(item_id, entry);
        amounts.set(item_id, to_int(entry.to<Dictionary>().get("default_amount"_s, 0)));
    }
    return true;
}

bool QuestItemState::has_quest_item(String item_id, Int amount) {
    return get_quest_item_amount(item_id) >= amount;
}

bool QuestItemState::grant_quest_item(String item_id, Int amount) {
    if (!_is_known(item_id) || amount <= 0) {
        return false;
    }
    Int old_amount = get_quest_item_amount(item_id);
    Int maximum = to_int(invoke(definitions[item_id], "get"_s, "maximum_quantity"_s, 1));
    Int new_amount = mini(old_amount + amount, maximum);
    if (new_amount == old_amount) {
        return true;
    }
    amounts.set(item_id, new_amount);
    quest_item_changed.emit(item_id, old_amount, new_amount);
    return true;
}

bool QuestItemState::consume_quest_item(String item_id, Int amount) {
    if (!_is_known(item_id) || amount <= 0) {
        return false;
    }
    Int old_amount = get_quest_item_amount(item_id);
    if (old_amount < amount) {
        last_error = "missing_item:%s"_s % item_id;
        return false;
    }
    Int new_amount = old_amount - amount;
    amounts.set(item_id, new_amount);
    quest_item_changed.emit(item_id, old_amount, new_amount);
    return true;
}

Int QuestItemState::get_quest_item_amount(String item_id) {
    if (!definitions.has(item_id)) {
        return 0;
    }
    return to_int(amounts.get(item_id, 0));
}

bool QuestItemState::_is_known(String item_id) {
    if (!definitions.has(item_id)) {
        last_error = "unknown_quest_item:%s"_s % item_id;
        return false;
    }
    return true;
}

Variant QuestItemState::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        last_error = "Datei nicht gefunden: %s"_s % path;
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Datei konnte nicht geoeffnet werden: %s"_s % path;
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

static const ClassBinder<QuestItemState> binder_QuestItemState(
    "QuestItemState", "res://scripts/quests/quest_item_state.gd", [](ClassInfo& c) {
        c.field("definitions", &QuestItemState::definitions);
        c.field("amounts", &QuestItemState::amounts);
        c.method("has_quest_item", &QuestItemState::has_quest_item, [] { return array({1}); });
        c.method("grant_quest_item", &QuestItemState::grant_quest_item, [] { return array({1}); });
        c.method("consume_quest_item", &QuestItemState::consume_quest_item, [] { return array({1}); });
    });

}  // namespace ddd
