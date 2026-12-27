// Uebersetzt aus scripts/magic/astral_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class AstralResult;
class CharacterData;

// Reine Logikklasse fuer Astralenergiekosten (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 3). `CharacterData` bleibt
// einzige Quelle der Astralenergie (`astral_energy`/`astral_energy_max`,
// bereits vorhanden) -- keine eigene Kopie. Keine UI, keine Zauberwirkung.
//
// Emittiert selbst KEIN Signal (analog zu `ProgressionService`/
// `CombatEscapeService`, die ebenfalls nur `CharacterData` mutieren) --
// Signalversand bleibt Aufgabe des Aufrufers ueber das bestehende
// `GameStateData.character_updated`-Signal, um keine parallele
// Signalinfrastruktur einzufuehren.
class AstralService : public RefCounted {
    DDD_CLASS(AstralService, RefCounted)
public:
    inline static const String INSUFFICIENT_ASTRAL_MESSAGE_1 = "NICHT GENUG"_s;
    inline static const String INSUFFICIENT_ASTRAL_MESSAGE_2 = "ASTRALENERGIE!"_s;
    // `ddd.twna.prg` Z. 268 `IFFNR(3)>1ORAS=>AMTHENRETURN` -- Vorgabewert von
    // regenerate_outside_combat(). Die beiden 3D-Dungeontreiber wuerfeln an
    // derselben Stelle `FNR(2)` (Z. 3300), siehe WorldTurnProcessor.
    static constexpr Int OUTSIDE_COMBAT_DENOMINATOR = 3;
    // Im KAMPF wuerfelt dieselbe Regeneration mit einem anderen Nenner:
    // `twna` Z. 155 und `twnm`/`twnp` Z. 2005 lauten beide
    // `IFFNR(7)=7ANDAS<AMTHENGOSUB269` bzw. `...GOSUB3302` -- eine 1-zu-7-Chance
    // statt 1-zu-3 (Weltkarte) bzw. 1-zu-2 (Dungeon). Der GOSUB springt
    // ausdruecklich HINTER den Wahrscheinlichkeitswurf der Erkundungsfassung
    // (Z. 268/3300), der Nenner wird also ersetzt und nicht zusaetzlich
    // gewuerfelt. Siehe docs/combat_turn_head_analysis.md Abschnitt 2.
    static constexpr Int IN_COMBAT_DENOMINATOR = 7;

    static Ref<AstralResult> check_and_consume(Ref<CharacterData> character, Int cost);
    static void refund(Ref<CharacterData> character, Int amount);
    static bool regenerate_outside_combat(
        Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Int denominator = OUTSIDE_COMBAT_DENOMINATOR);
    static bool regenerate_in_combat(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng);
    static bool _regenerate(Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Int denominator);
};

}  // namespace ddd
