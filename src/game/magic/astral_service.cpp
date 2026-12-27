#include "game/magic/astral_service.h"

#include "game/character/character_data.h"
#include "game/magic/astral_result.h"

namespace ddd {

// Prueft und -- bei ausreichendem Guthaben -- bucht `cost` sofort ab
// (Analyse Abschnitt 3.1: Abzug erfolgt vor jedem Gelingenswurf,
// unabhaengig vom spaeteren Zaubererfolg). Bei unzureichendem Guthaben
// wird NICHTS abgebucht, aber die Aktion gilt dennoch als verbraucht
// (Original: `RETURN` fuehrt trotzdem zum Zugende).
Ref<AstralResult> AstralService::check_and_consume(Ref<CharacterData> character, Int cost) {
    Ref<AstralResult> result = make<AstralResult>();
    result->cost = cost;
    result->action_consumed = true;
    if (character == nullptr) {
        result->errors.append("character_missing"_s);
        return result;
    }
    result->astral_before = character->astral_energy;
    if (character->astral_energy < cost) {
        result->insufficient_astral = true;
        result->astral_after = character->astral_energy;
        result->messages = array_of<String>({INSUFFICIENT_ASTRAL_MESSAGE_1, INSUFFICIENT_ASTRAL_MESSAGE_2});
        return result;
    }
    character->astral_energy = maxi(character->astral_energy - cost, 0);
    result->valid = true;
    result->consumed = true;
    result->astral_after = character->astral_energy;
    return result;
}

// Netto-Ruckerstattung (Analyse Abschnitt 3.2, GOSUB269: bedingungslos
// `+1`, gedeckelt auf `astral_energy_max`) -- ausschliesslich fuer
// GIFT NEUTRAL./WUNDERHEILUNG, siehe CombatSpellEffectService.
void AstralService::refund(Ref<CharacterData> character, Int amount) {
    if (character == nullptr || amount <= 0) {
        return;
    }
    character->astral_energy = mini(character->astral_energy + amount, character->astral_energy_max);
}

// Passive Aussenwelt-Regeneration (Analyse Abschnitt 3, Z. 268-270): 33 %
// Wahrscheinlichkeit pro Aussenweltzug, nur falls nicht bereits am
// Maximum. Injizierbarer RNG (analog zu allen bestehenden Kampf-/
// Weltzug-Zufallsstellen).
//
// `denominator` deckt die 3D-Dungeons ab (Z. 3300 `FNR(2)`, also 50 %) --
// dieselbe Formel, ein anderer Nenner.
bool AstralService::regenerate_outside_combat(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Int denominator) {
    return _regenerate(character, rng, denominator);
}

// Passive Regeneration WAEHREND eines Kampfes (Z. 155/2005): genau ein Wurf
// je tatsaechlich ausgefuehrtem GEGNERzug, nicht je Spielerzug. Wird ein
// Gegnerzug durch ZEIT GEFRIER oder GEWANDTHEIT uebersprungen (Z. 153/154
// bzw. 2002/2004 stehen VOR der Zeile), faellt der Wurf ersatzlos aus.
bool AstralService::regenerate_in_combat(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    return _regenerate(character, rng, IN_COMBAT_DENOMINATOR);
}

// Die gemeinsame Formel beider Aufrufwege: ein Wurf 1..Nenner, ein einziger
// Trefferwert, gedeckelt auf das Maximum. Das Original vergleicht ausserhalb
// des Kampfes gegen `>1` und im Kampf gegen `=7`; beides ist dieselbe
// 1-zu-Nenner-Chance auf einem gleichverteilten Wurf.
bool AstralService::_regenerate(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Int denominator) {
    if (character == nullptr || rng == nullptr) {
        return false;
    }
    if (character->astral_energy >= character->astral_energy_max) {
        return false;
    }
    if (rng->randi_range(1, maxi(denominator, 1)) != 1) {
        return false;
    }
    character->astral_energy = mini(character->astral_energy + 1, character->astral_energy_max);
    return true;
}

static const ClassBinder<AstralService> binder_AstralService("AstralService", "res://scripts/magic/astral_service.gd", [](ClassInfo&) {

});

}  // namespace ddd
