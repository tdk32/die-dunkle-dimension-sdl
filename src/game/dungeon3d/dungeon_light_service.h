// Uebersetzt aus scripts/dungeon3d/dungeon_light_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonRuntimeState;

// Zentraler Lichtzustand fuer die Ego-3D-Dungeon-Sitzung (siehe
// docs/original_3d_dungeon_map_format.md Abschnitt 6): Fackel = 100
// Schritte, Lampe = praktisch unbegrenzt (hier -1 als Sentinel statt der
// Original-Fliesskommazahl 1E38).
//
// Das Original hat fuer Fackel, Lampe UND MAG. LICHT genau EINE Variable
// `F` (twnm/twnp Z. 220-222 Verbrauch, Z. 800-804 Fackel/Lampe, Z. 4126
// Zauber -- Belege in docs/non_combat_spell_world_effects_analysis.md
// Abschnitt 2.3). Diese Klasse bildet daher ebenfalls nur EINEN Zaehler
// ab: `DungeonRuntimeState.light_remaining`. Der frueher hier genutzte
// zweite Zaehler `CharacterData.magic_light_turns_remaining` ist entfernt
// -- er war genau die zweite, widersprechende Lichtquelle, die der alte
// Klassenkommentar vermeiden wollte.
//
// Zwei Original-Eigenheiten, die aus der einen Variablen folgen und hier
// bewusst nicht "repariert" werden:
//
// - MAG. LICHT hat keine "ist doch schon hell"-Sperre. Die `WOZU?`-Pruefung
//   in Z. 801 gehoert zum Fackel-Befehl, nicht zum Zauber.
// - Bei brennender Lampe VERKUERZT MAG. LICHT das Licht: `F` steht dann auf
//   1E38 und der Zauber setzt es auf 100.
//
// GEKLAERT 2026-08-16 (stand hier als "Offener Punkt: Dieses Projekt kennt
// aktuell kein eigenes Fackel-/Lampen-Inventarobjekt"). Es gibt beides:
// `original_49356_fackel_count` und `original_49355_lampe_obtained` in
// `data/quests/world_flags.json`, gekauft beim Utensilienhaendler in Muspel
// (`ddd.twni.prg` Z. 1130-1139 zwei Gold je Fackel, Z. 1140-1146 die Lampe
// fuer 200 Gold und nur einmal). `Dungeon3DController._ignite_torch()`
// waehlt danach zwischen ignite_lamp() und ignite_torch() -- genau wie
// Z. 800, das mit Lampe direkt nach Z. 810 springt und dabei sogar die
// "WOZU?"-Pruefung aus Z. 801 ueberspringt.
class DungeonLightService : public RefCounted {
    DDD_CLASS(DungeonLightService, RefCounted)
public:
    // Z. 220, wortgleich in `twnm` und `twnp`:
    // `IFF=1THENSYS5681:PRINT"{9A}DAS LICHT IST{13}":SYS5681:PRINT"VERBRAUCHT!{13}`
    // -- **zwei** Bildschirmzeilen, und die erste beginnt mit `DAS`.
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 135): hier stand
    // `"LICHT IST VERBRAUCHT!"` -- ohne `DAS` und als ein Stueck von 21
    // Zeichen, das im 16 Zeichen breiten Fenster zu `LICHT IST VERBRA` /
    // `UCHT!` zerfiel. Der richtige Wortlaut stand die ganze Zeit acht Zeilen
    // weiter unten im Kommentar zum Klang ("das Erloeschen des Lichts (Z. 220
    // 'DAS LICHT IST VERBRAUCHT!') ist dagegen stumm").
    inline static const String MSG_LIGHT_CONSUMED = "DAS LICHT IST\nVERBRAUCHT!"_s;
    inline static const String MSG_DARK = "ES IST DUNKEL!"_s;
    // Z. 810/812: "BRENNT!", dann eine steigende Rampe von 30 bis 99. Gilt fuer
    // Fackel UND Lampe -- beide Zweige (Z. 800/804) laufen auf dieselbe Zeile.
    //
    // MAG. LICHT hat trotz derselben Variablen `F` einen EIGENEN Klang
    // (`dungeon_spell_mag_licht`, Z. 4126); das Erloeschen des Lichts (Z. 220
    // "DAS LICHT IST VERBRAUCHT!") ist dagegen stumm.
    inline static const String SOUND_LIGHT_LIT = "dungeon_light_lit"_s;

    static void ignite_torch(Ref<DungeonRuntimeState> state);
    static void ignite_lamp(Ref<DungeonRuntimeState> state);
    static void apply_magic_light(Ref<DungeonRuntimeState> state);
    static bool is_lit(Ref<DungeonRuntimeState> state);
    static String consume_step(Ref<DungeonRuntimeState> state);
};

}  // namespace ddd
