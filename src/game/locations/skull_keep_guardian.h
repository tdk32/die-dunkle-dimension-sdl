// Uebersetzt aus scripts/locations/skull_keep_guardian.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein einzelner Waechter der Schaedelfeste (ddd.twnq.prg Z. 410-424, siehe
// docs/skull_keep_analysis.md Abschnitt 3).
//
// Die beiden Typen unterscheiden sich nur ueber `MA`: 0 = Phantom
// (unsichtbar), 1 = Golem (sichtbar, doppelte Trefferpunkte). `M(I)` des
// Originals ist KEIN Tabellenindex, sondern der Trefferpunktevorrat --
// `M(I)=30+30*MA` ergibt 30 bzw. 60.
class SkullKeepGuardian : public RefCounted {
    DDD_CLASS(SkullKeepGuardian, RefCounted)
public:
    struct Kind {
        static constexpr Int PHANTOM = 0;
        static constexpr Int GOLEM = 1;
    };
    // Z. 424: alle Waechter werden als Kachel 40 gezeichnet.
    static constexpr Int MAP_TILE = 40;
    // Z. 644: `MID$("PHANTOMGOLEM",7*MA+1,7)`.
    static const TypedArray<String>& DISPLAY_NAMES();

    Int kind = Kind::PHANTOM;
    // Verbleibende Trefferpunkte (Z. 420/642).
    Int hit_points = 30;
    // Versatz zum Spieler in Feldern. Der Spieler bleibt ortsfest, die
    // Waechter werden verschoben (Z. 530-564) -- deshalb ist der Versatz und
    // nicht die absolute Kartenposition der fuehrende Wert.
    Vector2i offset = Vector2i::ZERO;

    static Ref<SkullKeepGuardian> create(Int guardian_kind, Vector2i guardian_offset);
    bool is_alive();
    String display_name();
    double normalized_hit_points();
};

}  // namespace ddd
