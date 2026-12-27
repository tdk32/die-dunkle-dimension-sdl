#include "game/death/death_cause_data.h"

namespace ddd {

const Dictionary& DeathCauseData::_DEFINITIONS() {
    static const Dictionary value = dict(
        {{Cause::POISON, dict({{"id"_s, "poison"_s}, {"label"_s, "GIFT"_s}})},
         {Cause::STARVATION, dict({{"id"_s, "starvation"_s}, {"label"_s, "VERHUNGERT"_s}})},
         {Cause::MONSTER, dict({{"id"_s, "monster"_s}, {"label"_s, "%s HAT\nDICH GETÖTET."_s}})},
         {Cause::BURNED, dict({{"id"_s, "burned"_s}, {"label"_s, "VERBRANNT"_s}})},
         {Cause::DRAGON_FIRE, dict(
                                  {{"id"_s, "dragon_fire"_s},
                                   {"label"_s, "DRACHENFEUER"_s}})},  // `twnm`/`twnp` Z. 13028 -- zwei Zeilen, und die zweite OHNE Punkt.
         // Die Ankuendigung der Falle (Z. 5210) setzt dagegen einen Doppelpunkt
         // ("IN EINE FALLE / GELAUFEN:"); der Todesbildschirm nicht.

         {Cause::TRAP, dict({{"id"_s, "trap"_s}, {"label"_s, "IN EINE FALLE\nGELAUFEN"_s}})}});
    return value;
}

bool DeathCauseData::is_known(Int cause) {
    return _DEFINITIONS().has(cause);
}

String DeathCauseData::get_id(Int cause) {
    return to_string(invoke(_DEFINITIONS().get(cause, Dictionary()), "get"_s, "id"_s, ""_s));
}

Int DeathCauseData::from_id(String id) {
    for (Int cause : each<Int>(_DEFINITIONS().keys())) {
        if (_DEFINITIONS()[cause].to<Dictionary>()["id"_s].to<String>() == id) {
            return cause;
        }
    }
    return Cause::NONE;
}

// `source_name` ist nur fuer Cause.MONSTER erforderlich (Anzeigename des
// toetenden Wesens, z.B. "MOORLEICHE"). Fuer alle anderen Ursachen wird der
// Parameter ignoriert -- kein Originalbeleg fuer eine Namenseinblendung bei
// Gift/Hunger/Verbrennen.
String DeathCauseData::get_display_text(Int cause, String source_name) {
    if (!is_known(cause) || cause == Cause::NONE) {
        return "KEINE"_s;
    }
    String label = _DEFINITIONS()[cause].to<Dictionary>()["label"_s].to<String>();
    if (cause == Cause::MONSTER) {
        return label % source_name.to_upper();
    }
    return label;
}

static const ClassBinder<DeathCauseData> binder_DeathCauseData("DeathCauseData", "res://scripts/death/death_cause_data.gd", [](ClassInfo&) {

});

}  // namespace ddd
