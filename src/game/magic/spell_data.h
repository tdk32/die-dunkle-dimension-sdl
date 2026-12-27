// Uebersetzt aus scripts/magic/spell_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer einen Original-Zauber (siehe
// docs/combat_magic_analysis.md Abschnitt 2/12). Enthaelt keine
// Kampfberechnung, keine UI.
class SpellData : public RefCounted {
    DDD_CLASS(SpellData, RefCounted)
public:
    Int id = -1;
    String display_name;
    // "player" | "enemy" (Analyse Abschnitt 12).
    String caster_type = "player"_s;
    // "combat_only" | "both" | "non_combat_only" (Analyse Abschnitt 2 Punkt 12).
    String context = "combat_only"_s;
    // Original-Kategorie, keine erfundene Schule (Analyse Abschnitt 12, Z. 546-547):
    // "weisse_magie" | "schwarze_magie" | "gegnerzauber".
    String category;
    Int astral_cost = 0;
    // SpellTargetType.Type (siehe spell_target_type.gd).
    Int target_type = 0;
    Int minimum_range = 0;
    // -1 bedeutet "bis Kartenrand" (analog zu WeaponData.maximum_range).
    Int maximum_range = -1;
    bool requires_line_of_sight = false;
    Int action_cost = 1;
    // Freitextliche Wirkungsart (Analyse Abschnitt 6/8/12), z.B. "damage",
    // "heal_variable", "cure_poison", "poison_status", "instant_kill_filtered",
    // "vitality_reduce_filtered", "buff_armor_double", "buff_block_enemy_magic",
    // "buff_skip_enemy_turn_odd", "buff_skip_enemy_turn_full",
    // "damage_all_enemies_and_self", "stun".
    String effect_type;
    // Fest, nicht gewuerfelt (Analyse Abschnitt 6: kein FNR() im Zauberschadenspfad).
    Int damage_min = 0;
    Int damage_max = 0;
    // -1 bei WUNDERHEILUNG bedeutet "spielerbestimmt, gedeckelt auf Astral und
    // fehlende Vitalitaet" (Analyse Abschnitt 7 -- keine Zifferneingabe-UI in
    // dieser Aufgabenstufe, siehe CombatSpellEffectService: heilt automatisch
    // den maximal moeglichen Betrag als dokumentierte Vereinfachung).
    Int healing_min = 0;
    Int healing_max = 0;
    // Roher Original-Registerwert (13/15/20/23/25, Analyse Abschnitt 8) fuer
    // Statuszauber -- Anzahl Spielerzuege bis zum Ablauf. 0 fuer nicht-
    // dauerhafte Wirkungen.
    Int duration = 0;
    // "schutzschild" | "lichtschild" | "gewandtheit" | "zeitstillstand" |
    // "stun" | "" (Analyse Abschnitt 8/9).
    String status_type;
    Int status_strength = 0;
    // "caster_charisma_check" (Spielerzauber) | "target_intelligence_check"
    // (Gegnerzauber) -- siehe Analyse Abschnitt 4/9, kein Ziel-Widerstand fuer
    // Spielerzauber.
    String resist_type;
    // -1 = nicht sicher identifizierbar (Analyse Abschnitt 10), kein
    // Platzhalter-Rateweg.
    // Markerkachel der Geschossbahn (22 oder 23) und ihre Vordergrundfarbe --
    // `twna` Z. 114/115 setzen beide je `ZZ`. -1 heisst „dieser Zauber fliegt
    // nicht" (Abweichung Nr. 260).
    Int projectile_graphic_id = -1;
    Int projectile_color_index = -1;
    // Schluessel fuer Originalmeldungen (Analyse Abschnitt 2/9/12), keine
    // fertigen Texte -- Anzeige bleibt Aufgabe des Controllers/der UI.
    TypedArray<String> message_keys;
    // Nur fuer ALL_MATCHING_ENEMIES belegt (TOTENBANN/FURCHTFLUCH, Analyse
    // Abschnitt 5/12): Original-Gegnertabellenindizes (0-37), die der Zauber
    // ueberhaupt betrifft. Leer fuer alle anderen Zauber.
    TypedArray<Int> affected_enemy_type_indices;
    String source_reference;
    String confidence = "unresolved"_s;

    SpellData();
    static Ref<SpellData> from_dict(Dictionary entry);
    bool is_implemented();
};

}  // namespace ddd
