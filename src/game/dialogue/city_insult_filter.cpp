#include "game/dialogue/city_insult_filter.h"

namespace ddd {

const TypedArray<String>& CityInsultFilter::EXACT_WORDS() {
    static const TypedArray<String> value = array_of<String>({"FICK"_s, "PISS"_s, "ARSC"_s, "PORN"_s});
    return value;
}

const TypedArray<String>& CityInsultFilter::LINES() {
    static const TypedArray<String> value = array_of<String>({"DU BIST EIN"_s, "ALTES FERKEL!"_s});
    return value;
}

// `keyword` ist das fertig getippte Vierbuchstabenwort in Grossschrift.
bool CityInsultFilter::is_insult(String keyword) {
    String word = keyword.to_upper();
    if (EXACT_WORDS().has(word)) {
        return true;
    }
    return word.length() >= 4 && word.substr(1, 3) == TAIL_MATCH;
}

static const ClassBinder<CityInsultFilter> binder_CityInsultFilter(
    "CityInsultFilter", "res://scripts/dialogue/city_insult_filter.gd", [](ClassInfo&) {

    });

}  // namespace ddd
