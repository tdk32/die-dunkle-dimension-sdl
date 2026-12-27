// Uebersetzt aus scripts/magic/non_combat_spell_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CityMapData;
class DungeonRuntimeState;
class MapMutationService;
class SpellCastQuote;
class SpellCastRequest;
class SpellCastResult;

class NonCombatSpellController : public RefCounted {
    DDD_CLASS(NonCombatSpellController, RefCounted)
public:
    // MAG. LICHT ist ausserhalb der beiden Ego-3D-Dungeons ueberhaupt nicht
    // ausloesbar (Weltkarte: twna Z. 295/300; Staedte haben gar kein
    // Zaubermenue) und innerhalb davon nur ausserhalb der Kampfschleife
    // (twnm/twnp Z. 4121 `IFH=1GOTO4060`) -- diese zweite Sperre sitzt in
    // `SpellCastingService`, weil sie erst NACH dem Zutatenverbrauch greift
    // (Nr. 384). Belege:
    // docs/non_combat_spell_world_effects_analysis.md Abschnitt 2.
    inline static const String LIGHT_BLOCK_REASON = "magic_light_wrong_context"_s;

    Ref<SpellCastQuote> last_quote;
    Ref<SpellCastResult> last_result;
    Ref<MapMutationService> map_mutation_service;
    Dictionary last_bannbrecher_effect;

    Ref<SpellCastResult> cast_spell(
        Ref<SpellCastRequest> request, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Ref<CityMapData> map_data = nullptr,
        Ref<DungeonRuntimeState> dungeon_state = nullptr);
    String _magic_light_block_reason(Ref<SpellCastRequest> request);
    void _apply_magic_light(Ref<DungeonRuntimeState> dungeon_state, Ref<SpellCastResult> result);
    void _apply_cure_poison(Ref<CharacterData> character, Ref<SpellCastResult> result);
    void _apply_wunderheilung(Ref<CharacterData> character, Int variable_amount, Ref<SpellCastResult> result);
    void _apply_bannbrecher(Ref<SpellCastRequest> request, Ref<CityMapData> map_data, Ref<SpellCastResult> result);
};

}  // namespace ddd
