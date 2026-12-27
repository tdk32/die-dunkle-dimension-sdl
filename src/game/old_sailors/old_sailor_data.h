// Uebersetzt aus scripts/old_sailors/old_sailor_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Stammdaten eines Alten Seebaeren (Original `H=6` in ddd.twne.prg, Z. 264).
// Reiner Datentraeger ohne Logik -- Preise und Flag stehen im Katalog, weil
// sie im Original nicht am NPC haengen, sondern in den Zeilen 1123/1131.
class OldSailorData : public RefCounted {
    DDD_CLASS(OldSailorData, RefCounted)
public:
    String id;
    String city_id;
    String npc_id;
    // Z. 825: der Name, den `NAME` nennt.
    String display_name;
    // Z. 411: das Schluesselwort, das den Sextantenzweig oeffnet.
    String keyword = "SEEM"_s;

    static Ref<OldSailorData> from_dictionary(Dictionary entry);
};

}  // namespace ddd
