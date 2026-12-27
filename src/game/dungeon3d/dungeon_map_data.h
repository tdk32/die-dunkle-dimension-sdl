// Uebersetzt aus scripts/dungeon3d/dungeon_map_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonLevelData;
class DungeonRuntimeState;

// Reine Datenklasse fuer einen kompletten Ego-3D-Dungeon (alle Ebenen).
// Wird ausschliesslich von DungeonCatalog befuellt (siehe dort) --
// enthaelt selbst keine Ladelogik.
class DungeonMapData : public RefCounted {
    DDD_CLASS(DungeonMapData, RefCounted)
public:
    // Farbindex des Mittelbands der Tuergrafik (Z. 6202). Das Farbbyte steht
    // mitten in der `PRINT`-Zeile und ist der einzige Unterschied zwischen den
    // beiden Fassungen dieser Zeile:
    //
    //   twnm 6202 …"{C9}{C9}{9E}{C9}…{97}{C9}{C9}"…   {9E} = gelb  (Index 7)
    //   twnp 6202 …"{C9}{C9}{95}{C9}…{97}{C9}{C9}"…   {95} = braun (Index 9)
    //
    // Passend zum Fundtext: `twnm` findet eine MAGISCHE TUER, `twnp` eine
    // SCHWERE HOLZTUER. Aufgeloest wird der Index ueber C64Palette (dschwen,
    // das verbindliche Profil des Projekts, siehe Nr. 65).
    static constexpr Int DEFAULT_LOCKED_ARCH_COLOR_INDEX = 7;

    String id;
    String display_name;
    String source_reference;
    Int width = 0;
    // Praefix fuer das originalgetreue Namensbanner im oberen Kartenrahmen
    // (siehe IngameScreen.set_map_name_banner(), docs/ingame_border_analysis.md
    // Abschnitt 0.3). Live per VICE-MCP fuer die Schatzhoehle verifiziert
    // ("GEWOELBE 1" .. "GEWOELBE 9", siehe data/dungeons/schatzhoehle.json).
    // **Fuer Burg Kroloc am 2026-09-12 aus der Quelle belegt** (bis dahin
    // stand hier "UNVERIFIZIERT uebernommen, Annahme: derselbe Praefix"):
    // `twnp` Z. 11003 ist mit `twnm` Z. 11003 **zeichengleich** --
    // `PRINT"GEWOELBE  1 {9A}$"`, gerufen aus Z. 10 (`GOSUB11000`). Auch die
    // Ebenenansage teilt die Form: `twnp` Z. 930
    // `J=INT((P-5922)/400):PRINT"NACH GEWOELBE"J` gegen `twnm` Z. 930
    // `J=INT((P-6178)/144)` -- dieselbe Zeile mit der jeweiligen
    // Ebenengroesse, und beide bestaetigen nebenbei die Kartenbasis 6323.
    //
    // Ein Livebeleg fehlt weiterhin: ein von Hand nachgeladener Treiber baut
    // den Rahmen in anderer Reihenfolge auf als der echte Ortswechsel, und
    // unmittelbar nach dem `RUN` stand in Bildschirmzeile 0 nur der Rahmen.
    // Fuer die Frage nach dem PRAEFIX ist der Quelltext aber eindeutig.
    String level_name_prefix = "GEWÖLBE"_s;
    Int start_level_index = 0;
    Int start_row = 0;
    Int start_col = 0;
    Int start_facing = 0;
    // -1 = "kein echtes Levelziel", sondern der Ausgang zur Weltkarte (siehe
    // docs/original_3d_dungeon_map_format.md Abschnitt 5 und
    // docs/original_3d_dungeon_inventory.md Abschnitt 2.2).
    Int exit_level_index = -1;
    // Fuehrt der Weg zum Ausgang nach OBEN? (Abweichung Nr. 204)
    //
    // Z. 920 rechnet in beiden Treibern gleich, aber mit entgegengesetztem
    // Vorzeichen: `twnm` addiert die Ebenenschrittweite fuer "HINAB", `twnp`
    // zieht sie ab. Zusammen mit `J=INT((P-basis)/stride)` aus Z. 930 heisst
    // das: in der Schatzhoehle klettert man HINAUF ins Freie, in Burg Kroloc
    // HINAB. Eine Hoehle liegt unter der Erde, eine Burg darueber.
    //
    // Der Port normalisiert die Kacheln (`LADDER_UP` = Richtung Ausgang, siehe
    // tools/extract_kroloc_castle_maps.py) -- richtig fuer die Topologie, aber
    // der TEXT darf daran nicht haengen. Deshalb dieses Feld. Vorgabe `true`
    // haelt die Schatzhoehle unveraendert.
    bool exit_is_upward = true;
    // Original-Regelparameter, die zwischen den beiden Ego-3D-Dungeons
    // abweichen (siehe docs/kroloc_castle_original_inventory.md Abschnitt 9).
    // Default-Werte entsprechen der bereits verifizierten Schatzhoehle (M),
    // damit bestehende Aufrufer/Testdaten ohne diese Felder unveraendert
    // funktionieren.
    // FNR(6)=1 bei M, FNR(7)=1 bei P (Zeile 230).
    Int trap_chance_denominator = 0;
    // Freischaltung des Fallentyps ueber die Ebene (Zeile 5200) -- die EINZIGE
    // Zeile der Fallentabelle, die sich zwischen den beiden Dungeons
    // unterscheidet: `IFH>K` bei M (Teiler 1), `IFH/2.5>K` bei P.
    double trap_type_level_divisor = 0.0;
    // FNR(4)=1 bei M, FNR(5)=1 bei P (Zeile 240).
    Int encounter_chance_denominator = 0;
    // INT(idx/4)<Ebene bei M, INT(idx/11)<Ebene bei P (Zeile 240).
    Int encounter_level_divisor = 0;
    // M kennt den BENUTZE-Befehl (Taste B) im normalen Explorationsmodus
    // (Zeile 5300), P nicht (kein U$="B"-Zweig in Zeile 100-199, siehe
    // docs/kroloc_castle_original_inventory.md Abschnitt 9).
    bool supports_use_command_in_exploration = true;
    Int locked_arch_color_index = DEFAULT_LOCKED_ARCH_COLOR_INDEX;
    // Die Ortsbeschreibung, die BEIM BETRETEN im Meldungsfenster steht
    // (`twnm`/`twnp` Z. 20 `GOSUB15000`, Unterprogramm Z. 15000/15001). Sie
    // laeuft vor dem Zeichnen der 3D-Ansicht und vor dem Eintrittszug; das
    // Farbbyte ist in beiden Treibern `{9E}` (gelb). Die Zeilen stehen hier
    // bereits an den Original-PRINT-Grenzen vorgebrochen -- der Umbruch des
    // Meldungsfensters ist zeichenbasiert und wuerde sie sonst anders teilen
    // (siehe IngameScreen.MESSAGE_LOG_LINE_WIDTH).
    TypedArray<String> entry_description_lines;
    TypedArray<Ref<DungeonLevelData>> levels;

    DungeonMapData();
    Ref<DungeonLevelData> get_level(Int level_index);
    bool has_level(Int level_index);
    Int level_count();
    Ref<DungeonRuntimeState> make_start_runtime_state();
    Int cell_index(Ref<DungeonRuntimeState> state);
};

}  // namespace ddd
