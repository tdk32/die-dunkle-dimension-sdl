// Uebersetzt aus scripts/quests/quest_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class QuestCatalog : public RefCounted {
    DDD_CLASS(QuestCatalog, RefCounted)
public:
    inline static const String DEFAULT_PATH = "res://data/quests/quests.json"_s;

    Dictionary quests;
    String last_error;

    bool load_default(String path = DEFAULT_PATH);
    Dictionary get_quest(String quest_id);
};

}  // namespace ddd
