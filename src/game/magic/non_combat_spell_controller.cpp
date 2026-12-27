#include "game/magic/non_combat_spell_controller.h"

#include "game/character/character_data.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/magic/astral_service.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/magic/wunderheilung_effect_service.h"

namespace ddd {

Ref<SpellCastResult> NonCombatSpellController::cast_spell(
    Ref<SpellCastRequest> request, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Ref<CityMapData> map_data,
    Ref<DungeonRuntimeState> dungeon_state) {
    // KEINE Wiederholungssperre: das Original prueft und setzt an keinem der
    // drei Bannbrecher-Orte ein Zustandsbyte (Analyse Abschnitt 3.3). Ein
    // zweiter Aufruf kostet erneut 30 Astral und drei Zutaten, findet dann
    // aber keine 0-Kacheln mehr und wirkt nur nicht. Die frueher hier
    // stehende Meldung "DER BANN IST BEREITS GEBROCHEN." kommt in keinem
    // Treiber vor.
    last_quote = SpellCastingService::quote(request, character);
    if (request != nullptr && request->spell_id == 5) {
        Dictionary mutation_quote =
            BannbrecherEffectService::preview_magic_order_map(map_data, request->special_location_id, request->caster_position);
        if (!truthy(mutation_quote.get("applicable"_s, false))) {
            Ref<SpellCastResult> blocked = make<SpellCastResult>();
            blocked->spell_id = request->spell_id;
            blocked->caster_id = request->caster_id;
            blocked->astral_before = character != nullptr ? character->astral_energy : request->astral_before;
            blocked->astral_after = blocked->astral_before;
            blocked->blocked_reason = to_string(mutation_quote.get("blocked_reason"_s, "bannbrecher_not_applicable"_s));
            blocked->messages = array_of<String>({"WOZU JETZT?"_s});
            last_result = blocked;
            return blocked;
        }
    }
    if (request != nullptr && request->spell_id == 1) {
        String light_block = _magic_light_block_reason(request);
        if (light_block != ""_s) {
            Ref<SpellCastResult> blocked = make<SpellCastResult>();
            blocked->spell_id = 1;
            blocked->caster_id = request->caster_id;
            blocked->astral_before = character != nullptr ? character->astral_energy : request->astral_before;
            blocked->astral_after = blocked->astral_before;
            blocked->blocked_reason = light_block;
            blocked->messages = array_of<String>({"WOZU JETZT?"_s});
            last_result = blocked;
            return blocked;
        }
    }
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(request, character, rng);
    if (!result->success) {
        last_result = result;
        return result;
    }
    switch (request->spell_id) {
        case 1: {
            _apply_magic_light(dungeon_state, result);
            break;
        }
        case 2: {
            _apply_cure_poison(character, result);
            break;
        }
        case 4: {
            // `variable_amount < 0` heisst "die Menge steht noch nicht fest".
            // Das Original fragt sie erst NACH dem Charismawurf (Z. 4202), der
            // Aufrufer heilt dann selbst nach -- siehe
            // NonCombatSpellConversation._handle_heal_amount_key().
            if (request->variable_amount >= 0) {
                _apply_wunderheilung(character, request->variable_amount, result);
            }
            break;
        }
        case 5: {
            _apply_bannbrecher(request, map_data, result);
            break;
        }
    }
    last_result = result;
    return result;
}

// "" heisst: erlaubt. Sonst der Sperrgrund; die Meldung ist in allen
// Faellen `WOZU JETZT?` (twna Z. 302 bzw. twnm/twnp Z. 4060).
String NonCombatSpellController::_magic_light_block_reason(Ref<SpellCastRequest> request) {
    if (request == nullptr) {
        return LIGHT_BLOCK_REASON;
    }
    if (!one_of(request->usage_context, {SpellCastingService::CONTEXT_DUNGEON, SpellCastingService::CONTEXT_DUNGEON_COMBAT})) {
        return LIGHT_BLOCK_REASON;
    }
    return ""_s;
}

// Original twnm/twnp Z. 4126: `… POKE53281,0:F=100`. Kein eigener Zaehler,
// keine "ist schon hell"-Sperre, und bei brennender Lampe (`F=1E38`)
// VERKUERZT der Zauber das Licht -- alles Folge davon, dass das Original
// eine einzige Variable benutzt.
void NonCombatSpellController::_apply_magic_light(Ref<DungeonRuntimeState> dungeon_state, Ref<SpellCastResult> result) {
    if (dungeon_state == nullptr) {
        return;
    }
    DungeonLightService::apply_magic_light(dungeon_state);
    result->duration = dungeon_state->light_remaining;
    result->status_results.append(
        dict({{"status"_s, "MAG. LICHT"_s}, {"active"_s, true}, {"remaining"_s, dungeon_state->light_remaining}}));
}

void NonCombatSpellController::_apply_cure_poison(Ref<CharacterData> character, Ref<SpellCastResult> result) {
    if (character == nullptr) {
        return;
    }
    Int poison_before = character->poison_level;
    while (character->poison_level > 0 && character->astral_energy >= 2) {
        character->astral_energy -= 3;
        CombatStatusEffectService::reduce_player_poison(character, 1);
        AstralService::refund(character, 1);
    }
    result->status_results.append(dict({{"status"_s, "poison"_s}, {"before"_s, poison_before}, {"after"_s, character->poison_level}}));
    result->astral_after = character->astral_energy;
    result->astral_spent = maxi(result->astral_before - result->astral_after, 0);
}

void NonCombatSpellController::_apply_wunderheilung(Ref<CharacterData> character, Int variable_amount, Ref<SpellCastResult> result) {
    Dictionary healing = WunderheilungEffectService::apply_variable_healing(character, variable_amount);
    result->healing_results.append(healing);
    result->astral_after = character != nullptr ? character->astral_energy : result->astral_after;
    result->astral_spent = maxi(result->astral_before - result->astral_after, 0);
}

void NonCombatSpellController::_apply_bannbrecher(Ref<SpellCastRequest> request, Ref<CityMapData> map_data, Ref<SpellCastResult> result) {
    last_bannbrecher_effect = BannbrecherEffectService::apply_to_magic_order_map(
        map_data, request->special_location_id, map_mutation_service, request->caster_position);
    result->movement_result = last_bannbrecher_effect;
    result->status_results.append(
        dict({{"status"_s, "BANNBRECHER"_s}, {"changed_tiles"_s, to_int(last_bannbrecher_effect.get("changed_tiles"_s, 0))}}));
}

static const ClassBinder<NonCombatSpellController> binder_NonCombatSpellController(
    "NonCombatSpellController", "res://scripts/magic/non_combat_spell_controller.gd", [](ClassInfo& c) {
        c.field("last_quote", &NonCombatSpellController::last_quote);
        c.field("last_result", &NonCombatSpellController::last_result);
    });

}  // namespace ddd
