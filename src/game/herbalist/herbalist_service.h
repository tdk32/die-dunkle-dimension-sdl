// Uebersetzt aus scripts/herbalist/herbalist_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class HerbalistData;

// Kauf einer Ingredienzienpackung (Original Z. 2120-2124).
//
// Reine Logik, atomar: erst pruefen, dann anwenden. Bei fehlendem Gold
// bleibt der Zustand unveraendert -- dieselbe Regel wie in der generischen
// Bezahlroutine GOSUB9000 der Staedte.
class HerbalistService : public RefCounted {
    DDD_CLASS(HerbalistService, RefCounted)
public:
    inline static const String BLOCKED_UNKNOWN_SLOT = "unknown_slot"_s;
    inline static const String BLOCKED_NOT_ENOUGH_GOLD = "not_enough_gold"_s;
    inline static const String BLOCKED_INVALID = "invalid"_s;

    class Result : public RefCounted {
        DDD_CLASS(HerbalistService::Result, RefCounted)
    public:
        bool success = false;
        String blocked_reason;
        Int ingredient_id = -1;
        Int quantity_added = 0;
        Int quantity_after = 0;
        Int gold_after = 0;
    };

    static Ref<HerbalistService::Result> buy(Ref<CharacterData> character, Ref<HerbalistData> herbalist, String letter);
    static Dictionary _find_slot(Ref<HerbalistData> herbalist, String letter);
};

}  // namespace ddd
