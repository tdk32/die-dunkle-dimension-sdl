// Uebersetzt aus scripts/combat/enemy_group_composition.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis der Original-Gruppenzusammensetzung (Z. 504-514, siehe
// docs/mixed_enemy_groups_analysis.md Abschnitt 3). Reine Datenklasse, analog
// zu CombatEscapeResult -- keine Zustandsaenderung, keine Logik ausser den
// Nachschlagehilfen unten.
class EnemyGroupComposition : public RefCounted {
    DDD_CLASS(EnemyGroupComposition, RefCounted)
public:
    // Betriebsart, in der die Gruppe entstanden ist (siehe die MODE_*-Konstanten
    // von EnemyGroupCompositionService).
    String mode;
    // Kampfwerttabellenindex (0-37) je Gruppenmitglied, in Original-Slotreihenfolge
    // `M(0)..M(MZ)`. Slot 0 ist im Regelfall immer der Leittyp (Z. 508) -- die
    // Goldberechtigung liest ausschliesslich ihn (Z. 70).
    TypedArray<Int> member_indices;
    // Anzahl der Plaetze, die im Regelfall den Leittyp bekommen haben (`J+1`,
    // Z. 508). Im Wasser- und im Bruecken-Sonderfall gibt es keine Aufteilung;
    // dort steht hier die volle Gruppengroesse.
    Int primary_member_count = 0;
    // Wie oft die Ablehnungsstichprobe (Z. 510-513) ihr Wiederholungsbudget
    // ausgeschoepft hat und auf den Leittyp zurueckgefallen ist. Im Original
    // laeuft diese Schleife unbegrenzt; der Rueckfall ist eine Portsicherung
    // (siehe Analyse Abschnitt 4, "Terminierung"). > 0 ist ein Hinweis auf eine
    // unplausible Tabellen-/Stufenkombination, kein regulaerer Spielzustand.
    Int fallback_member_count = 0;
    // Nachvollziehbarkeit der Zufallsentscheidungen, rein diagnostisch
    // (vgl. WorldEncounterData.source_rolls).
    Array source_rolls;
    // Nicht leer, wenn die Zusammensetzung nicht regulaer ermittelt werden konnte
    // (fehlender RNG, unbekannter Leittyp). Die Gruppe ist dann trotzdem gefuellt
    // -- mit dem Leittyp auf allen Plaetzen -- damit kein Kampf ohne Gegner
    // entsteht.
    TypedArray<String> errors;

    Int size();
    bool is_mixed();
    Int count_of(Int member_index);
};

}  // namespace ddd
