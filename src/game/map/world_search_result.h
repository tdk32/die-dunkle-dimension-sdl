// Uebersetzt aus scripts/map/world_search_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reines Ergebnisobjekt von WorldSearchService.search() (siehe dortige
// Klassendoku). Keine Anzeigelogik, keine Zustandsaenderung.
class WorldSearchResult : public RefCounted {
    DDD_CLASS(WorldSearchResult, RefCounted)
public:
    bool found_something = false;
    Int gold_added = 0;
    TypedArray<String> messages;
};

}  // namespace ddd
