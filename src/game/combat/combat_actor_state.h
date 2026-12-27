// Uebersetzt aus scripts/combat/combat_actor_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer eine im statischen Kampffeld dargestellte Figur
// (Spieler oder Gegner). Enthaelt ausschliesslich die fuer die statische
// Darstellung noetigen Werte (Aufgabenstufe 3) -- explizit KEINE
// Kampfwerte (Lebenspunkte, Angriff, Verteidigung, Schaden, Status, KI,
// Beute), diese gehoeren in eine spaetere Kampfstufe.
class CombatActorState : public RefCounted {
    DDD_CLASS(CombatActorState, RefCounted)
public:
    struct ActorKind {
        static constexpr Int PLAYER = 0;
        static constexpr Int ENEMY = 1;
    };

    String actor_instance_id;
    Int actor_kind = ActorKind::ENEMY;
    // -1 fuer den Spieler bzw. fuer Gegner ohne Original-Tabellenindex
    // (siehe WorldEncounterData.enemy_original_id).
    Int original_enemy_id = -1;
    // Original-Grafik-ID aus assets/combat/actors/combat_actors.json, oder -1
    // falls keine sicher identifizierte Grafik existiert (siehe
    // CombatActorCatalog.get_actor_for_project_encounter()).
    Int graphic_id = -1;
    Vector2i position = Vector2i::ZERO;
    // Nicht belegt (docs/combat_screen_analysis.md Abschnitt 9: "keine
    // Blickrichtungen") -- bleibt immer -1.
    Int facing = -1;
    Int movement_type = 0;
    bool blocks_cell = true;
    bool is_visible = true;
    Dictionary metadata;
    // Nur fuer Gegner befuellt (aus data/enemies/combat_enemy_stats.json, siehe
    // CombatState._build_enemy_actors()). Fuer den Spieler bleibt dies 0/0 --
    // die Spieler-Vitalitaet lebt ausschliesslich in CharacterData.vitality
    // (docs/combat_turn_system_analysis.md Abschnitt 11 Stufe 3, Punkt 3:
    // "Keine getrennte Kopie der Spieler-Vitalitaet im CombatState fuehren").
    Int current_vitality = 0;
    Int vitality_max = 0;
    // true, sobald fuer diesen Gegner Erfahrung gutgeschrieben wurde (siehe
    // CombatState._kill_enemy(), docs/progression_system_analysis.md Abschnitt 5:
    // "derselbe Gegner liefert nur einmal Erfahrung"). Nur fuer Gegner relevant.
    bool experience_awarded = false;
    // Fernkampf-Ladezustand (Aufgabenstufe 2, docs/combat_ranged_analysis.md
    // Abschnitt 4.1): 0=entladen, 1=laedt, 2=einsatzbereit. Startet bei jedem
    // Kampfbeginn bei 2 (Z. 69 "LD=2"), nur fuer den Spieler-Akteur relevant
    // (kein Gegner nutzt im Original physischen Fernkampf, Analyse Abschnitt 8).
    // Gehoert bewusst NICHT zu CharacterData -- ausserhalb des Kampfes
    // bedeutungslos, wird bei jedem Kampfbeginn zurueckgesetzt.
    Int ranged_load_state = 2;
    // Giftfaktor durch BLASROHR-Treffer (Aufgabenstufe 2/3,
    // docs/combat_ranged_analysis.md Abschnitt 6.1: Z. 145 "G(I)=G(I)+1...",
    // Cap 9). Nur fuer Gegner relevant (der Spieler wird ueber
    // CharacterData-Giftmechanik erfasst, nicht hierueber).
    Int poison_factor = 0;
    // Zaubersystem (Aufgabenstufe 2, siehe docs/combat_magic_analysis.md
    // Abschnitt 9/13): welche Zauber-IDs dieser Gegner nutzen kann, abgeleitet
    // aus der bereits vorhandenen `special_ability_id`
    // (`combat_enemy_stats.json`), NICHT doppelt gepflegt. Fuer die 34 rein
    // nahkampffaehigen Gegner bleibt dies leer.
    TypedArray<Int> spell_ids;
    // "none" | "stun_caster" -- nur diese beiden Werte sind belegt (Analyse
    // Abschnitt 9: alle vier Original-Gegner mit magischer Spezialfaehigkeit
    // nutzen exakt dieselbe Betaeubungszauber-Routine, keine unterschiedlichen
    // Zaubertypen). Kein `magic_resist`/`spell_cooldowns`-Feld ergaenzt --
    // im gelesenen Originalcode existiert weder eine gegnerseitige
    // Widerstandspruefung noch ein Cooldown (Analyse Abschnitt 9 Punkt 5:
    // "keiner", die 15%-Probe laeuft jeden Zug erneut) -- kein unbelegtes
    // Feld erfinden.
    String magic_ai_type = "none"_s;

    CombatActorState();
    bool is_alive();
};

}  // namespace ddd
