// Uebersetzt aus scripts/dungeon3d/dungeon_runtime_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Rein serialisierbarer Laufzeitzustand einer aktiven Ego-3D-Dungeon-
// Sitzung. KEINE Node-/Resource-Referenzen (Architekturregel: das
// Savegame darf niemals Node-/Resource-Objekte referenzieren -- siehe
// docs/dungeon3d_architecture.md). Position ist eine Rasterkoordinate,
// Blickrichtung ein Enum -- kein 3D-Transform wird hier je gespeichert
// (der 3D-Kamera-Transform ist immer nur eine ABGELEITETE Darstellung,
// siehe dungeon_camera_motion_controller.gd).
class DungeonRuntimeState : public RefCounted {
    DDD_CLASS(DungeonRuntimeState, RefCounted)
public:
    struct Facing {
        static constexpr Int NORTH = 0;
        static constexpr Int EAST = 1;
        static constexpr Int SOUTH = 2;
        static constexpr Int WEST = 3;
    };
    // Das Original kennt KEINE Lichtquellenunterscheidung im Zustand: es gibt
    // nur die eine Variable `F` (twnm/twnp Z. 220-222, 800-804, 4126). `TORCH`
    // heisst hier deshalb "endliche Lichtquelle mit F Restschritten" und deckt
    // Fackel UND MAG. LICHT ab; `LAMP` ist die Ersatzdarstellung fuer die
    // Original-Sentinel `F=1E38` (Z. 800).
    struct LightSource {
        static constexpr Int NONE = 0;
        static constexpr Int TORCH = 1;
        static constexpr Int LAMP = 2;
    };
    // Original: Fackel = 100 Schritte (docs/original_3d_dungeon_map_format.md
    // Abschnitt 6, twnm/twnp Z. 804 `POKE49356,PEEK(49356)-1:F=100`).
    static constexpr Int TORCH_STEPS = 100;
    // MAG. LICHT setzt im Original DIESELBE Variable auf DENSELBEN Wert
    // (twnm/twnp Z. 4126 `… :F=100`) -- siehe
    // docs/non_combat_spell_world_effects_analysis.md Abschnitt 2.3. Eigene
    // Konstante nur, damit die zwei Fundstellen im Original getrennt
    // nachweisbar bleiben; der Wert ist zwangslaeufig gleich.
    static constexpr Int MAGIC_LIGHT_STEPS = 100;

    String dungeon_id;
    Int level_index = 0;
    Int row = 0;
    Int col = 0;
    Int facing = Facing::NORTH;
    Int light_source = LightSource::NONE;
    // -1 bedeutet unbegrenzt (Lampe) -- Ersatz fuer die Original-Fliesskomma-
    // Sentinel 1E38, um Ganzzahlbereichsprobleme zu vermeiden.
    Int light_remaining = 0;
    // Einmaliger Passierschein fuer den naechsten Schritt durch eine gefundene
    // Geheim-/Sondertuer (siehe
    // docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 6: das
    // Original-T-Flag ist KEIN dauerhafter Tuerzustand -- bewusste,
    // originalgetreue Entscheidung, siehe docs/dungeon3d_architecture.md
    // Abschnitt "Tuerzustand").
    bool door_pass_flag = false;
    // Das `JJ` der G64 (`twnm` Z. 5420, Abweichung Nr. 175): kam der
    // Passierschein von der DRACHENKLAUE oder vom SUCHEN? Nur die Klaue laesst
    // durch die Schatzkammertuer. Wird ueberall dort mitgeloescht, wo auch
    // `door_pass_flag` faellt -- die einzige Stelle, an der die zwei Variablen
    // im Original auseinanderlaufen (Z. 225 springt vor Z. 240 in den
    // Raumtext), liegt INNERHALB des Raums, wo die Pruefung aus Z. 210 nicht
    // mehr greift.
    bool door_pass_from_claw = false;
    // **Der gezeichnete Torbogen -- NICHT derselbe Zustand wie der
    // Passierschein** (Abweichung Nr. 300, am 2026-09-12 in VICE gemessen).
    //
    // Bis dahin nahm `dungeon_3d_view.gd` `door_pass_flag` auch fuer die
    // Zeichnung. Das trifft in drei von vier Faellen zu, im vierten nicht:
    // `twnm` Z. 6220 setzt nach der Reaktion der MAG. RUESTUNG ausdruecklich
    // `T=.` zurueck -- der Bogen bleibt aber stehen, und er bekommt dort sogar
    // noch ein VIERTES Zeichen (`POKE1598,163`). Der Port zeichnete in genau
    // diesem Fall gar nichts.
    //
    // Lebensdauer wie im Original: gesetzt wird beim Fund (Taste `S` vor einer
    // Tuer- oder Sonderzelle, nur bei Licht), geloescht mit dem naechsten
    // Neuaufbau des Sichtfensters -- also dort, wo auch `door_pass_flag`
    // faellt.
    // Werte: `DungeonStampRenderer.ARCH_NONE` / `ARCH_CLOSED` /
    // `ARCH_KEYHOLE` / `ARCH_OPENED` -- die Tabelle steht dort.
    Int door_arch_state = 0;
    // Das Schluesselloch in Form einer Drachenkralle (`twnm` Z. 6220
    // `POKE1598,163`): erscheint NUR in der Schatzhoehle und NUR, wenn beim
    // Fund der magischen Tuer die MAG. RUESTUNG getragen wird. Burg Kroloc
    // hat an dieser Stelle keinen Gegenpart -- `twnp` Z. 6210 loescht die
    // Zeichnung stattdessen und oeffnet die Tuer.

    bool is_active = false;

    DungeonRuntimeState();
    void clear_door_state();
    bool has_light();
    bool consume_light_step();
    static Int facing_from_string(String value);
    static String facing_to_string(Int value);
    static Int row_offset(Int value);
    static Int col_offset(Int value);
    static Vector3 forward_vector(Int value);
    static Int turn_right(Int value);
    static Int turn_left(Int value);
    static Int turn_about(Int value);
    Dictionary to_dictionary();
    static Ref<DungeonRuntimeState> from_dictionary(Dictionary data);
};

}  // namespace ddd
