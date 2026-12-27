// Uebersetzt aus scripts/locations/cerfax_dialogue_loader.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CerfaxDialogueData;

// Laedt data/locations/cerfax_dialogue.json in CerfaxDialogueData.
class CerfaxDialogueLoader : public RefCounted {
    DDD_CLASS(CerfaxDialogueLoader, RefCounted)
public:
    String last_error;

    Ref<CerfaxDialogueData> load_from_file(String path);
    TypedArray<PackedStringArray> _parse_pages(Variant raw);
    PackedStringArray _parse_lines(Variant raw);
};

}  // namespace ddd
