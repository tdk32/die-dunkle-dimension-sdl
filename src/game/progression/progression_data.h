// Uebersetzt aus scripts/progression/progression_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Stufenschwellenformel (siehe docs/progression_system_analysis.md). Das
// Original verwendet fuer die Stufenschwellen eine Formel (keine Tabelle im
// disassemblierten Quelltext gefunden, nur vier Handbuch-Ankerpunkte, siehe
// Analyse Abschnitt 2) -- deshalb hier als dokumentierte Konstante/Formel
// statt JSON-Tabelle (Aufgabenstellung Stufe 2.1: "keine unnoetige
// JSON-Tabelle erzeugen").
//
// Enthaelt bewusst KEINE Stufenaufstiegs-Zuwaechse (Vitalitaets-/
// Astralmaxima, Attribute) -- diese sind mit den verfuegbaren Quellen nicht
// belegt (Analyse Abschnitt 4) und werden deshalb von keinem Produktionscode-
// pfad angewendet. Eine fruehere Fassung hielt hierfuer erfundene
// Platzhalterkonstanten vor; sie wurden ersatzlos entfernt (siehe
// docs/progression_system_analysis.md Abschnitt 4).
class ProgressionData : public RefCounted {
    DDD_CLASS(ProgressionData, RefCounted)
public:
    // manuals/manual.md Zeilen 310-324: "Du beginnst auf der ersten Stufe...
    // bis auf Stufe einundzwanzig". Maximalstufe, ab der keine weitere
    // Befoerderung stattfindet.
    static constexpr Int MAX_LEVEL = 21;
    // manuals/manual.md Zeilen 313-315, vier Ankerpunkte (100/300/600/21000
    // bei Stufe 1/2/3/20 -> 21), siehe docs/progression_system_analysis.md
    // Abschnitt 2.1.
    //
    // **Es GIBT eine Codebestaetigung** (nachgetragen 2026-08-21, Abweichung
    // Nr. 143). `twnc` Z. 1205 rechnet die Schwelle Schritt fuer Schritt aus:
    //
    //     1205 J=0:FORI=1TOSU:J=J+100*I:NEXT:IFEF<JGOTO1222
    //
    // `J = Summe(100*i, i=1..SU) = 50*SU*(SU+1)` -- Zeichen fuer Zeichen die
    // Formel in get_threshold_for_level(). Bis zum 2026-08-21 stand hier
    // "Keine Codebestaetigung, nur Handbuch-Herleitung"; der Beleg lag in
    // derselben Zeile, die den Koenigsaufstieg aufloest.
    static const Dictionary& THRESHOLD_ANCHORS();
    // manuals/manual.md Zeile 322: "allerdings nicht ueber achtzehn hinaus".
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 143): hier stand "belegter
    // Attributdeckel fuer den KUENFTIGEN Koenig-/Trainer-Aufstieg ... aktuell
    // von keinem Codepfad angewendet, da die zugehoerigen Steigerungsregeln
    // selbst ungeklaert sind". Beides ist ueberholt -- die Trainer sind
    // gebaut, und `data/training/training_rules.json` traegt sechs Regeln mit
    // Deckel, jede mit Originalzeile:
    //
    //   attack 18 (`twnc` Z. 1077), parry **17** (`twnc` Z. 1082),
    //   strength 18 (`twne` Z. 1158), dexterity 18 (`twnf` Z. 1110),
    //   charisma 18 (`twng` Z. 1110), intelligence 18 (`twni` Z. 1314)
    //
    // **Die Parade faellt aus der Reihe**: `IFJ=17GOTO1078` deckelt bei 17,
    // nicht bei 18. Diese Konstante ist deshalb kein universeller Deckel,
    // sondern der Handbuchwert -- der verbindliche Wert steht je Regel in
    // `training_rules.json`.
    static constexpr Int ATTRIBUTE_CAP = 18;

    static Int get_threshold_for_level(Int level);
    static bool is_max_level(Int level);
    static bool verify_formula_against_anchors();
};

}  // namespace ddd
