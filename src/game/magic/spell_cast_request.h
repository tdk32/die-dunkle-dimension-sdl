// Uebersetzt aus scripts/magic/spell_cast_request.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatAction;
class CombatState;

// Reine Datenklasse fuer einen angeforderten Zauberwirkungsversuch
// (Aufgabenstufe 2, siehe docs/combat_magic_analysis.md). Enthaelt keine
// Regeln/Logik -- Pruefung und Ausfuehrung erfolgen in CombatState via
// CombatSpellTargetingService/AstralService/CombatStatusEffectService.
class SpellCastRequest : public RefCounted {
    DDD_CLASS(SpellCastRequest, RefCounted)
public:
    Int spell_id = -1;
    String caster_id;
    String caster_actor_id;
    String usage_context = "combat"_s;
    Int target_type = 0;
    String target_id;
    Vector2i caster_position = Vector2i::ZERO;
    // Nur bei bereits bekannten/vorbestimmten Zielen belegt (z.B. Gegnerzauber
    // mit implizitem Spielerziel); fuer Spielerzauber ermittelt
    // CombatSpellTargetingService die Ziele meist selbst.
    TypedArray<String> target_actor_ids;
    Vector2i target_position = Vector2i(-1, -1);
    // Nur bei Richtungszaubern relevant (eine der vier Kardinalrichtungen).
    Vector2i direction = Vector2i::ZERO;
    // Referenz auf den laufenden Kampf (CombatState) -- fuer Kontext-/
    // KP-Pruefung ("nur im Kampf wirksam", Analyse Abschnitt 2 Punkt 12).
    Ref<CombatState> combat_context;
    Int astral_before = 0;
    TypedArray<Int> known_spell_ids;
    Int combat_round = 0;
    String interaction_id;
    bool confirmed = false;
    Int variable_amount = -1;
    TypedArray<Int> ingredient_ids;
    String special_location_id;
    // Original-Kampfmerker `H` der Ego-3D-Dungeons: `H=0` aus der
    // Erkundungsschleife, `H=1` aus der Kampfschleife (twnm/twnp Z. 140 bzw.
    // 1137 setzen ihn vor demselben GOSUB). Dieselbe Zauberroutine bedient
    // beide Kontexte und unterscheidet sie nur daran -- Z. 4121
    // `IFH=1GOTO4060` sperrt MAG. LICHT im Dungeonkampf. Das ist NICHT
    // `usage_context == CONTEXT_COMBAT`: gemeint ist der Kampf im stehenden
    // Dungeonbild, nicht der taktische Kampfbildschirm.
    bool in_dungeon_combat = false;

    SpellCastRequest();
    static Ref<SpellCastRequest> from_combat_action(Ref<CombatState> combat_state, Ref<CombatAction> action);
};

}  // namespace ddd
