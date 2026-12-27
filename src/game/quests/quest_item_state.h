// Uebersetzt aus scripts/quests/quest_item_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class QuestItemState : public RefCounted {
    DDD_CLASS(QuestItemState, RefCounted)
public:
    inline static const String DEFAULT_PATH = "res://data/quests/quest_items.json"_s;

    Signal quest_item_changed{this, "quest_item_changed"_s};  // item_id, old_amount, new_amount

    Dictionary definitions;
    Dictionary amounts;
    String last_error;

    bool load_default(String path = DEFAULT_PATH);
    bool has_quest_item(String item_id, Int amount = 1);
    bool grant_quest_item(String item_id, Int amount = 1);
    bool consume_quest_item(String item_id, Int amount = 1);
    Int get_quest_item_amount(String item_id);
    bool _is_known(String item_id);
    Variant _load_json(String path);
};

}  // namespace ddd
