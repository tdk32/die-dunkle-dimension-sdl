#include "game/locations/skull_keep_guardian.h"

namespace ddd {

const TypedArray<String>& SkullKeepGuardian::DISPLAY_NAMES() {
    static const TypedArray<String> value = array_of<String>({"PHANTOM"_s, "GOLEM"_s});
    return value;
}

Ref<SkullKeepGuardian> SkullKeepGuardian::create(Int guardian_kind, Vector2i guardian_offset) {
    Ref<SkullKeepGuardian> guardian = make<SkullKeepGuardian>();
    guardian->kind = guardian_kind;
    // Z. 420: `M(I)=30+30*MA`.
    guardian->hit_points = 30 + 30 * guardian_kind;
    guardian->offset = guardian_offset;
    return guardian;
}

bool SkullKeepGuardian::is_alive() {
    return hit_points > 0;
}

String SkullKeepGuardian::display_name() {
    return DISPLAY_NAMES()[kind];
}

// Z. 646: `J=M(Z)/(1+MA)` normiert die Trefferpunkte auf dieselbe 0-30-
// Skala, damit beide Typen dieselben Zustandsschwellen benutzen koennen.
//
// Nr. 319: CBM-BASIC teilt in Gleitkomma, ein `INT` steht dort nicht: ein
// Golem mit 37 Punkten ist 18,5 -- `LEICHT VERLETZT` (>18), nicht
// `VERWUNDET`; mit einem Punkt ist er 0,5 und `FAST SCHON TOT`, nicht
// `GETÖTET!` (Z. 646 `IFJ=0` trifft nur bei `M(Z)=0`).
double SkullKeepGuardian::normalized_hit_points() {
    return double(hit_points) / double(1 + kind);
}

static const ClassBinder<SkullKeepGuardian> binder_SkullKeepGuardian(
    "SkullKeepGuardian", "res://scripts/locations/skull_keep_guardian.gd", [](ClassInfo& c) {
        c.field("kind", &SkullKeepGuardian::kind);
        c.field("offset", &SkullKeepGuardian::offset);
        c.method("display_name", &SkullKeepGuardian::display_name);
    });

}  // namespace ddd
