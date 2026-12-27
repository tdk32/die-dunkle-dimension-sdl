// Uebersetzt aus scripts/old_sailors/sextant_purchase_service.gd
#pragma once

#include "engine/engine.h"
#include "game/old_sailors/old_sailor_catalog.h"

namespace ddd {

class CharacterData;
class GameFlagState;

// Die beiden Kaufvorgaenge beim Alten Seebaeren (Original ddd.twne.prg
// Z. 1123 und Z. 1131), beide ueber die gemeinsame Bezahlroutine
// GOSUB9000 (Z. 9000-9004).
//
// Reine Logik, atomar: erst pruefen, dann anwenden. Reicht das Gold nicht,
// bleibt der Zustand vollstaendig unveraendert -- dieselbe Regel wie in
// GOSUB9000 selbst (Z. 9003 springt vor dem Abzug zurueck).
// Z. 1124: `IFPEEK(49347)THEN...GOTO400` -- nach dem Bierkauf entscheidet
// dieser Wert, ob der Sextant ueberhaupt angeboten wird. Die Pruefung
// steht im Original NACH dem Goldabzug, das Bier ist also auch dann
// bezahlt, wenn kein Angebot mehr folgt.
class SextantPurchaseService : public RefCounted {
    DDD_CLASS(SextantPurchaseService, RefCounted)
public:
    inline static const String BLOCKED_INVALID = "invalid"_s;
    inline static const String BLOCKED_NOT_ENOUGH_GOLD = "not_enough_gold"_s;

    class Result : public RefCounted {
        DDD_CLASS(SextantPurchaseService::Result, RefCounted)
    public:
        bool success = false;
        String blocked_reason;
        Int price = 0;
        Int gold_before = 0;
        Int gold_after = 0;
        bool already_owns_sextant = false;
    };

    static Int sextant_price(Ref<CharacterData> character, String data_file_path = OldSailorCatalog::DATA_FILE_PATH);
    static bool has_sextant(Ref<GameFlagState> flag_state, String data_file_path = OldSailorCatalog::DATA_FILE_PATH);
    static Ref<SextantPurchaseService::Result> buy_beer(
        Ref<CharacterData> character, Ref<GameFlagState> flag_state, String data_file_path = OldSailorCatalog::DATA_FILE_PATH);
    static Ref<SextantPurchaseService::Result> buy_sextant(
        Ref<CharacterData> character, Ref<GameFlagState> flag_state, String data_file_path = OldSailorCatalog::DATA_FILE_PATH);
    static Ref<SextantPurchaseService::Result> _pay(Ref<CharacterData> character, Int price);
};

}  // namespace ddd
