// Uebersetzt aus scripts/map/map_loader.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class MapData;

// Laedt eine bereits konvertierte, projekteigene Kartendatei im
// Array-Schema (Array[Array[int]]) oder im Objekt-Schema
// ({width, height, layers.visual_tiles}) und validiert Grundstruktur und
// Abmessungen. Liest zur Laufzeit ausschliesslich JSON-Dateien aus dem
// Projekt, keine Original-Referenzdateien.
class MapLoader : public RefCounted {
    DDD_CLASS(MapLoader, RefCounted)
public:
    String last_error;

    Ref<MapData> load_from_file(String path);
    Ref<MapData> _build_from_array_schema(Array rows, String path);
    Ref<MapData> _build_from_object_schema(Dictionary root, String path);
};

}  // namespace ddd
