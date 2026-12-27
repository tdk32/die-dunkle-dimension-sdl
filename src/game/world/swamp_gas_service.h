// Uebersetzt aus scripts/world/swamp_gas_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class SwampGasResult;

// Sumpfgas-Vergiftung -- die EINE Umsetzung fuer beide Original-Aufrufstellen
// (siehe docs/combat_swamp_gas_analysis.md):
//
//   Weltkarte  ddd.twna.prg Z. 8   "IFPEEK(2)=6THENGOSUB264"  -> Z. 264-267
//   Kampf      ddd.twna.prg Z. 71  "IFQ=6THENGOSUB271"        -> Z. 271-274
//
// Die beiden Unterprogramme unterscheiden sich ausschliesslich darin, auf
// welches Feld die Marke gepokt wird (`POKE892` gegen `POKEP`) -- die Regel
// selbst ist wortgleich und endet in beiden Faellen im gemeinsamen Schwanz
// Z. 267. Deshalb steht sie hier einmal und nicht zweimal; dasselbe Muster
// wie bei CombatStatusEffectService.advance_buffs() (Z. 275 hat ebenfalls
// zwei Aufrufer).
//
// Bewusst ohne Anzeige- und Klanganteil: die Meldungstexte sind zwar in
// beiden Fassungen gleich, die Klang-EREIGNIS-ID aber nicht
// (`world_poisoned` gegen `world_combat_player_poisoned`, siehe
// data/audio/sound_effect_events.json). Der Aufrufer entscheidet.
class SwampGasService : public RefCounted {
    DDD_CLASS(SwampGasService, RefCounted)
public:
    // Z. 271/264: "IFFNR(3)>1THENRETURN" -- FNR(3) ist gleichverteilt 1..3.
    static constexpr Int GAS_CHANCE_DENOMINATOR = 3;
    // Z. 272/265: "IFGE=>FNR(20)THENRETURN" -- gerettet, wenn die
    // Geschicklichkeit den Wurf 1..20 erreicht oder uebertrifft.
    static constexpr Int EVASION_DENOMINATOR = 20;
    // Z. 273/266: "J=PEEK(49245)+1:IFJ>9THENJ=9".
    static constexpr Int POISON_FACTOR_MAX = 9;

    static Ref<SwampGasResult> roll(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
};

}  // namespace ddd
