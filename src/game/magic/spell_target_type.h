// Uebersetzt aus scripts/magic/spell_target_type.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zentrale Zieltypdefinition fuer Zauber (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 5/12). Nur original belegte
// Zieltypen -- keine Stringvergleiche in Controllern/Services, ueberall
// dieses Enum verwenden.
class SpellTargetType : public RefCounted {
    DDD_CLASS(SpellTargetType, RefCounted)
public:
    struct Type {
        // Kein Ziel-Input, wirkt sofort auf den Zaubernden selbst (GIFT
        // NEUTRAL./WUNDERHEILUNG/SCHUTZSCHILD/LICHTSCHILD/GEWANDTHEIT/ZEIT
        // GEFRIER., Analyse Abschnitt 5).
        static constexpr Int SELF = 0;
        // Richtungseingabe, trifft den ersten lebenden Gegner in der Linie
        // (DONNERKEIL/GIFT U. GALLE/FEUERBALL/TODESBLITZ) -- identisch zum
        // bestehenden Fernkampf-Zielverfahren.
        static constexpr Int DIRECTION_FIRST_ENEMY = 1;
        // Richtungseingabe, trifft NACHEINANDER alle lebenden Gegner entlang
        // der Linie bis Kartenrand/Hindernis (FLAMMENSPUR).
        static constexpr Int DIRECTION_ALL_IN_LINE = 2;
        // Kein Ziel-Input, wirkt auf alle lebenden Gegner, deren Original-
        // Tabellenindex zu einer festen, spellspezifischen Typliste gehoert
        // (TOTENBANN/FURCHTFLUCH).
        static constexpr Int ALL_MATCHING_ENEMIES = 3;
        // Kein Ziel-Input, wirkt auf alle lebenden Gegner UND zusaetzlich auf
        // den Zaubernden selbst (MAG. BOMBE).
        static constexpr Int ALL_ENEMIES_AND_SELF = 4;
        // Gegnerzauber ohne Zielwahl -- das Ziel ist implizit immer der
        // Spieler (Analyse Abschnitt 9, DAEMON/FEUERECHSE/BALROG/ZAUBERER).
        static constexpr Int PLAYER_IMPLICIT = 5;
    };

    static Int from_string(String value);
    static bool requires_direction(Int target_type);
};

}  // namespace ddd
