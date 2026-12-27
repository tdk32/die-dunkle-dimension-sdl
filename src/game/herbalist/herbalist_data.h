// Uebersetzt aus scripts/herbalist/herbalist_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Stammdaten einer Kraeuterfrau (Ingredienzienhandel, siehe
// docs/ingredient_sources_analysis.md Abschnitt 2).
//
// Alle sechs Kraeuterfrauen teilen dieselbe Dialogroutine und dieselben
// Slots A-C; ortsabhaengig ist ausschliesslich `fourth_ingredient_id`
// (Slot D). Genau diese Umbiegung entscheidet, ob Zirbelkraut und
// Totenblume ueberhaupt beschaffbar sind -- ohne Damraskan und Gaht waere
// der Bannbrecher im Endgebiet nicht auslösbar.
class HerbalistData : public RefCounted {
    DDD_CLASS(HerbalistData, RefCounted)
public:
    String id;
    String city_id;
    String display_name;
    Int fourth_ingredient_id = -1;
    // Leerzeilen vor "BITTE SEHR!" zusaetzlich zu der aus Z. 999: nur `twnj`
    // Z. 2122 beginnt mit einem eigenen `SYS5681` (Nr. 367).
    Int thanks_leading_blank_lines = 0;
    String source_reference;

    static Ref<HerbalistData> from_dictionary(Dictionary data);
};

}  // namespace ddd
