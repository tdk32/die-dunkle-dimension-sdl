// Uebersetzt aus scripts/locations/location_map_loader.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LocationMapData;

// Laedt eine bereits konvertierte Ortsinnenkarte (z.B.
// data/locations/druid_cottage_map.json) in LocationMapData. Liest zur
// Laufzeit ausschliesslich projekteigene JSON-Dateien, keine
// Original-Referenzdateien.
class LocationMapLoader : public RefCounted {
    DDD_CLASS(LocationMapLoader, RefCounted)
public:
    String last_error;

    Ref<LocationMapData> load_from_file(String path);
    Ref<LocationMapData> _build_from_object_schema(Dictionary root, String path);
};

}  // namespace ddd
