#include "game/world/swamp_gas_service.h"

#include "game/character/character_data.h"
#include "game/world/swamp_gas_result.h"

namespace ddd {

// Wuerfelt einen Sumpfgas-Kontakt aus und wendet ihn an. Der Aufrufer hat
// bereits geprueft, dass der Spieler auf Sumpf steht (Weltkartenterrain
// `PEEK(2)=6` bzw. Kampffeldkachel `Q=6`) -- diese Bedingung gehoert zur
// Aufrufstelle, nicht zur Regel.
Ref<SwampGasResult> SwampGasService::roll(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    Ref<SwampGasResult> result = make<SwampGasResult>();
    if (character == nullptr || rng == nullptr) {
        return result;
    }
    result->poison_level_after = character->poison_level;
    if (rng->randi_range(1, GAS_CHANCE_DENOMINATOR) != 1) {
        return result;
    }
    // Ab hier steht "SUMPFGAS!" fest -- Z. 272 druckt links vom IF, die
    // Meldung erscheint also auch bei bestandener Probe.
    result->gas_triggered = true;
    if (rng->randi_range(1, EVASION_DENOMINATOR) <= character->dexterity) {
        result->resisted = true;
        return result;
    }
    character->poison_level = mini(character->poison_level + 1, POISON_FACTOR_MAX);
    result->poisoned = true;
    result->poison_level_after = character->poison_level;
    return result;
}

static const ClassBinder<SwampGasService> binder_SwampGasService(
    "SwampGasService", "res://scripts/world/swamp_gas_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
