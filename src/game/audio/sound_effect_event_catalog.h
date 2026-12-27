// Uebersetzt aus scripts/audio/sound_effect_event_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Ladeklasse fuer data/audio/sound_effect_events.json -- die Zuordnung
// Spielereignis -> Klangstelle (Stufe A4, siehe
// docs/sound_effect_event_mapping_analysis.md).
//
// Warum diese Richtung? Der Spielcode kennt Ereignisse ("der Gegner hat
// pariert"), nicht Zeilennummern. Der Klangkatalog kennt Zeilennummern, nicht
// Ereignisse. Diese Klasse ist die einzige Stelle, die beides verbindet --
// damit im Spielcode nie ein `twna_l591` steht, das niemand ohne den
// Originaltreiber lesen kann.
//
// Ein Ereignis kann MEHRERE Klangstellen tragen (twna Z. 381 spielt denselben
// Klang neunmal), deshalb ist der Wert eine Liste. `get_effect_id()` liefert
// die erste -- fuer den Normalfall, in dem es genau eine gibt.
class SoundEffectEventCatalog : public RefCounted {
    DDD_CLASS(SoundEffectEventCatalog, RefCounted)
public:
    inline static const String DEFAULT_PATH = "res://data/audio/sound_effect_events.json"_s;

    String last_error;
    Dictionary _events;
    PackedStringArray _order;
    Dictionary _metadata;

    bool load_from_file(String path = DEFAULT_PATH);
    bool has_event(String event_id);
    Dictionary get_event(String event_id);
    PackedStringArray get_event_ids();
    Int get_event_count();
    Dictionary get_metadata();
    PackedStringArray get_effect_ids(String event_id);
    double get_strike_seconds(String event_id);
    String get_effect_id(String event_id);
    String get_effect_id_at(String event_id, Int index);
    String get_source_line(String event_id);
};

}  // namespace ddd
