// Uebersetzt aus scripts/fire_castle/fire_castle_dialogue_loader.gd
#pragma once

#include "engine/engine.h"
#include "game/fire_castle/fire_castle_dialogue_data.h"

namespace ddd {

class FireCastleDialogueData;

// Laedt data/fire_castle/dialogue.json in FireCastleDialogueData. Liest zur
// Laufzeit ausschliesslich projekteigene JSON-Dateien, keine
// Original-Referenzdateien.
class FireCastleDialogueLoader : public RefCounted {
    DDD_CLASS(FireCastleDialogueLoader, RefCounted)
public:
    inline static const String DEFAULT_PATH = "res://data/fire_castle/dialogue.json"_s;

    String last_error;

    Ref<FireCastleDialogueData> load_from_file(String path = DEFAULT_PATH);
    Ref<FireCastleDialogueData> _build(Dictionary root, String path);
    Ref<FireCastleDialogueData::Topic> _build_topic(Dictionary entry);
    Ref<FireCastleDialogueData::Scene> _build_scene(String scene_id, Dictionary entry);
    TypedArray<PackedStringArray> _to_pages(Variant value);
    Dictionary _to_int_map(Variant value);
    PackedStringArray _to_string_array(Variant value);
};

}  // namespace ddd
