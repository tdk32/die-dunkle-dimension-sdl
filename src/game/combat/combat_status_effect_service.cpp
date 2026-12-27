#include "game/combat/combat_status_effect_service.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_status_effect_data.h"

namespace ddd {

const Dictionary& CombatStatusEffectService::EFFECT_DURATIONS() {
    static const Dictionary value = dict({{EFFECT_SHIELD, 13}, {EFFECT_LIGHT_SHIELD, 13}, {EFFECT_AGILITY, 23}, {EFFECT_FREEZE_TIME, 13}});
    return value;
}

const Dictionary& CombatStatusEffectService::MUTUALLY_EXCLUSIVE_PARTNER() {
    static const Dictionary value = dict({{EFFECT_SHIELD, EFFECT_LIGHT_SHIELD}, {EFFECT_LIGHT_SHIELD, EFFECT_SHIELD}});
    return value;
}

// Aktiviert einen der vier Zaubereffekte (Analyse Abschnitt 8). Prueft die
// Schutzschild/Lichtschild-Exklusivitaet (Z. 323/339: `"GELINGT NICHT!"`
// bei bereits aktivem Gegenstueck). Unbekannte Buchstaben werden
// ignoriert (kein erfundener Effekt), analog zu
// `WorldTurnProcessor.activate_effect()`.
Ref<CombatStatusEffectData> CombatStatusEffectService::apply_buff(Ref<CharacterData> character, String effect_letter, Int source_spell_id) {
    Ref<CombatStatusEffectData> result = make<CombatStatusEffectData>();
    result->effect_type = effect_letter;
    result->source_spell_id = source_spell_id;
    if (character == nullptr || !EFFECT_DURATIONS().has(effect_letter)) {
        return result;
    }
    String partner = MUTUALLY_EXCLUSIVE_PARTNER().get(effect_letter, ""_s).to<String>();
    if (partner != ""_s && character->active_effect_turns.has(partner)) {
        result->immunity_reason = "mutually_exclusive_effect_active"_s;
        return result;
    }
    Int duration = EFFECT_DURATIONS()[effect_letter].to<Int>();
    character->active_effect_turns.set(effect_letter, duration);
    character->active_effects = character->active_effect_turns.keys();
    result->applied = true;
    result->strength = duration;
    result->remaining_turns = duration;
    return result;
}

bool CombatStatusEffectService::is_buff_active(Ref<CharacterData> character, String effect_letter) {
    return character != nullptr && character->active_effect_turns.has(effect_letter);
}

// Dekrementiert alle aktiven Zaubereffekt-Buchstaben um genau 1 (Analyse
// Abschnitt 8, Z. 276-279 `GOSUB275`) und entfernt abgelaufene Eintraege.
// Wird sowohl von `CombatState` (einmal pro Spieler-KAMPFZUG, Z. 71) als
// auch von `WorldTurnProcessor` (einmal pro AUSSENWELTZUG) aufgerufen --
// zwei unabhaengige Original-Aufrufstellen, EINE gemeinsame Implementierung.
TypedArray<String> CombatStatusEffectService::advance_buffs(Ref<CharacterData> character) {
    TypedArray<String> expired;
    if (character == nullptr) {
        return expired;
    }
    for (String effect_name : each<String>(character->active_effect_turns.keys())) {
        Int remaining = character->active_effect_turns[effect_name].to<Int>();
        remaining -= 1;
        if (remaining <= 0) {
            expired.append(effect_name);
        } else {
            character->active_effect_turns.set(effect_name, remaining);
        }
    }
    for (String effect_name : expired) {
        character->active_effect_turns.erase(effect_name);
    }
    character->active_effects = character->active_effect_turns.keys();
    return expired;
}

// Loescht alle Zaubereffekte sofort (Kampfende, `docs/combat_escape_analysis.md`
// Abschnitt 4.4: `GOTO3` setzt alle Countdown-Register bedingungslos
// zurueck -- Sieg, Niederlage UND Flucht).
void CombatStatusEffectService::clear_all_buffs(Ref<CharacterData> character) {
    if (character == nullptr) {
        return;
    }
    character->active_effect_turns.clear();
    character->active_effects = Array();
}

// Der vollstaendige Ruecksprung in die Erkundung (`twna` Z. 3 bzw.
// `twnm`/`twnp` Z. 99):
//
//   3 FORI=0TO6:POKE49279+I,1:NEXT:GOSUB275
//
// Sieben Zellen auf 1 setzen und einmal abbauen heisst: alle auf 0. Das
// betrifft die vier Zauberzaehler UND die Betaeubung ($C07F = 49279 ist die
// erste der sieben) -- ein Zauber ueberlebt den Kampf nicht, eine Betaeubung
// ebenso wenig. Angesprungen wird die Zeile bei jedem Kampfausgang ausser
// dem Tod (Z. 151/255/258 bzw. 1830/3200/3230).
//
// Siehe docs/combat_turn_head_analysis.md Abschnitt 6 -- dort auch die
// Gegenprobe, warum das ausserhalb des Kampfes nicht auffaellt: alle vier
// Zauber mit Statuszaehler sind ausserhalb des Kampfes gesperrt (`IFKP=.`).
void CombatStatusEffectService::clear_all_counters(Ref<CharacterData> character) {
    if (character == nullptr) {
        return;
    }
    clear_all_buffs(character);
    apply_player_stun(character, 0);
}

// Vergiftet einen Gegner (Analyse Abschnitt 8, `docs/combat_ranged_analysis.md`
// Abschnitt 6.1: BLASROHR `+1`; Analyse Abschnitt 6 hier: GIFT U. GALLE
// `+2`, Formel `1-(ZZ=2)`). Einzige Implementierung fuer beide Ausloeser --
// `CombatState._apply_poison_to_enemy()` delegiert hierher, keine
// parallele Gegnergiftlogik.
void CombatStatusEffectService::apply_enemy_poison(Ref<CombatActorState> enemy, Int amount) {
    if (enemy == nullptr) {
        return;
    }
    enemy->poison_factor = mini(enemy->poison_factor + amount, ENEMY_POISON_FACTOR_MAX);
}

// Gift-Tick fuer einen Gegner. Vor Aufgabenstufe 3 wurde hier nur der
// Giftfaktor-Zaehler erhoeht und nie Schaden ausgeloest; seitdem tut diese
// Methode beides. (Formulierung 2026-08-21 nachgezogen -- der alte Satz
// "bislang nicht umgesetzt" las sich wie eine offene Aufgabe.) Original
// Z. 159-161: Schaden = Zufallswert 1..Giftfaktor, gewuerfelt vor jedem
// Gegnerzug. Liefert den verursachten Schaden (0, falls kein Gift aktiv).
Int CombatStatusEffectService::tick_enemy_poison(Ref<CombatActorState> enemy, Ref<RandomNumberGenerator> rng) {
    if (enemy == nullptr || rng == nullptr || enemy->poison_factor <= 0) {
        return 0;
    }
    Int damage = rng->randi_range(1, enemy->poison_factor);
    enemy->current_vitality = maxi(enemy->current_vitality - damage, 0);
    return damage;
}

// Vergiftet den Spieler (fuer GIFT NEUTRAL. reserviert als Gegenstueck --
// der Zauber selbst ENTFERNT Gift, siehe CombatSpellEffectService, diese
// Methode liest/schreibt nur `CharacterData.poison_level`, keine eigene
// Kopie). Zentraler Lese-/Schreibzugriff, damit Kampfcode nicht direkt auf
// das Feld zugreifen muss.
Int CombatStatusEffectService::player_poison_level(Ref<CharacterData> character) {
    return character != nullptr ? character->poison_level : 0;
}

void CombatStatusEffectService::reduce_player_poison(Ref<CharacterData> character, Int amount) {
    if (character == nullptr || amount <= 0) {
        return;
    }
    character->poison_level = maxi(character->poison_level - amount, 0);
}

void CombatStatusEffectService::apply_player_stun(Ref<CharacterData> character, Int turns) {
    if (character == nullptr) {
        return;
    }
    character->stun_turns_remaining = turns;
    character->stunned = turns > 0;
}

// Dekrementiert die Spieler-Betaeubung um genau 1 (Analyse Abschnitt 9,
// Z. 279 -- Teil derselben GOSUB275-Familie wie `advance_buffs()`, hier
// als eigene Methode, da `CharacterData.stunned`/`stun_turns_remaining`
// eigene Felder sind, keine `active_effect_turns`-Eintraege). Wird
// VOR der Zug-Sperrpruefung aufgerufen (Analyse: Z. 71 GOSUB275 vor Z. 72
// Betaeubungspruefung) -- ein Betaeubungswert von 1 verursacht dadurch
// keinen zusaetzlichen Zugverlust mehr (laeuft im selben Zyklus ab, in dem
// er auf 0 faellt).
void CombatStatusEffectService::advance_stun(Ref<CharacterData> character) {
    if (character == nullptr || character->stun_turns_remaining <= 0) {
        return;
    }
    character->stun_turns_remaining -= 1;
    if (character->stun_turns_remaining <= 0) {
        character->stun_turns_remaining = 0;
        character->stunned = false;
    }
}

static const ClassBinder<CombatStatusEffectService> binder_CombatStatusEffectService(
    "CombatStatusEffectService", "res://scripts/combat/combat_status_effect_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
