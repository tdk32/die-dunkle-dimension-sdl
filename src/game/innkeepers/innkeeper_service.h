// Uebersetzt aus scripts/innkeepers/innkeeper_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;
class InnkeeperQuote;
class InnkeeperRequest;
class InnkeeperResult;
class InnkeeperRuleData;

class InnkeeperService : public RefCounted {
    DDD_CLASS(InnkeeperService, RefCounted)
public:
    inline static const String NO_GOLD_REASON = "no_gold"_s;
    inline static const String NO_ORIGINAL_INNKEEPER_SERVICE_REASON = "no_original_innkeeper_service"_s;
    static constexpr Int FOOD_CAP = 250;

    static Ref<InnkeeperQuote> quote_innkeeper_service(Ref<InnkeeperRequest> request, Ref<CharacterData> character);
    static String can_apply(Ref<InnkeeperRequest> request, Ref<CharacterData> character);
    static Ref<InnkeeperResult> apply_innkeeper_service(
        Ref<InnkeeperRequest> request, Ref<CharacterData> character, Ref<GameStateData> game_state = nullptr);
    static String _validate_request(Ref<InnkeeperRequest> request, Ref<CharacterData> character);
    static Int _calculate_cost(Ref<InnkeeperRuleData> rule, Ref<CharacterData> character);
    static Int _calculate_food_after(Ref<InnkeeperRuleData> rule, Ref<CharacterData> character);
};

}  // namespace ddd
