// Uebersetzt aus scripts/combat/combat_map_loader.gd
#pragma once

#include "engine/engine.h"
#include "game/map/world_tile_types.h"

namespace ddd {

class CombatMapData;
class WorldEncounterData;

// Baut ein CombatMapData fuer eine ausgeloeste Begegnung, gemaess dem in
// docs/combat_screen_analysis.md Abschnitt 5/7,
// docs/original_combat_terrain_selection_analysis.md und
// docs/combat_generic_terrain_pattern_analysis.md belegten Verfahren.
// Vorlagenauswahl siehe resolve_template_variant() -- Original-Prioritaet:
// Bruecke (Spielerterrain) VOR Wasserkreatur (Gegnertyp).
//
// WICHTIGSTER STRUKTURELLER BEFUND (live per VICE-MCP bestaetigt,
// 2026-08-04, echter Bruecken-Zufallskampf): DDD-Quellcode.bas Z. 63
// ("POKE2,3:SYS5782:POKE2,4:SYS5856:SYS5856:POKE2,24:FORI=1TO3:SYS5856:NEXT")
// wird von JEDEM Terrain OHNE eigenen L-Zweig (Bruecke, Wasserkreatur-
// Fallback, sowie Grasland/Gebirge/Lava ohne jede Sonderbehandlung)
// unbedingt durchlaufen, BEVOR die jeweilige Spezial-POKE-Sequenz (falls
// vorhanden) einen Teil davon ueberschreibt. Das komplette Kampffeld ist
// damit IMMER vollstaendig prozedural erzeugt -- es gibt in dieser
// Architektur keinen einzigen Pfad, der den sichtbaren Weltkarten-
// Ausschnitt uebernimmt (der fruehere "world_viewport_reuse"-Ansatz dieser
// Klasse war eine falsche Annahme, siehe Git-Historie und
// docs/combat_generic_terrain_pattern_analysis.md Abschnitt 3 fuer den
// Live-Beleg per $0340-Speicherauslesung).
//
// - Bruecken-Terrain: Standardgrundflaeche (Z. 63, siehe _DEFAULT_FILL/
//   _DEFAULT_STEPS), danach Wasserstreifen Zeilen 0-2/8-10 Spalten 3-7 und
//   Bruecken-Fahrbahn Zeilen 3-7 Spalten 2-8 (Z. 483) darueber gePOKEt.
// - Wasser-Kreatur (Piratenschiff/Seeschlange/Wassermann/..., Analyse
//   Abschnitt 2.3/2.5, "K<5", siehe _is_water_creature()): Standard-
//   grundflaeche (Z. 63), danach obere 5 Zeilen Wasser + Zeile 5
//   Untiefen-Hindernisse (Z. 482) darueber gePOKEt.
// - Buschland/Wald/Sumpf/Sand/Huegel (je eigener L-Zweig, Z. 476-481):
//   eigene, vollstaendige Grundflaechenfuellung + Hindernissequenz, ersetzt
//   die Standardgrundflaeche komplett (kein Bezug zu Z. 63).
// - Terrains OHNE jede Sonderbehandlung (Grasland, Gebirge, Lava, ...):
//   ausschliesslich die Standardgrundflaeche aus Z. 63.
//
// GEGNERZONEN (Nutzerfund 2026-08-05, Brueckentrollkampf: Gegner stand
// direkt vor dem Spieler): Original unterscheidet ZWEI verschiedene
// Gegner-Platzierungszonen, siehe BRIDGE_ENEMY_ZONE_*/DEFAULT_ENEMY_ZONE_*
// und deren Klassendoku unten fuer die Quellcode-Belege. Bruecke nutzt
// X:8-10/Y:1-9 (Z. 486-489), Standardgrundflaeche + alle 5 L-Zweig-Terrains
// nutzen X:1-9/Y:0-2 (Z. 515-519, GOSUB515). Vorheriger Code wendete die
// Bruecken-Zone faelschlich als "Standardfall" auf ALLE Terrains an UND
// liess die Bruecken-Vorlage selbst komplett unzoniert (ganze Fahrbahn
// abzueglich nur des exakten Spielerspawns) -- beides jetzt korrigiert.
//
// RNG ist injizierbar (siehe WorldEncounterRoller/WorldTurnProcessor fuer
// dasselbe Testmuster) -- fuer die Untiefen-Platzierung der Wasser-Vorlage
// sowie fuer alle Hindernissequenzen (Standardgrundflaeche und die fuenf
// L-Zweig-Vorlagen) verwendet.
class CombatMapLoader : public RefCounted {
    DDD_CLASS(CombatMapLoader, RefCounted)
public:
    static constexpr Vector2i STANDARD_PLAYER_SPAWN = Vector2i(5, 9);
    static constexpr Vector2i BRIDGE_PLAYER_SPAWN = Vector2i(1, 5);
    // Z. 484 `IFK<5THENX=5:Y=5:GOSUB520`: greift ein Wasserwesen auf der Bruecke
    // an, steht der Spieler mitten auf der Fahrbahn, und die Gegner schwimmen
    // in den Wasserstreifen darueber und darunter (Nr. 405).
    static constexpr Vector2i BRIDGE_WATER_PLAYER_SPAWN = Vector2i(5, 5);
    // Gegnerzone fuer Bruecke + Landkreatur (Nutzerhinweis 2026-08-05, per
    // Quelltextlektuere gefunden: DDD-Quellcode.bas Z. 484-489, ausschliesslich
    // innerhalb des Bruecken-L-Zweigs erreichbar -- "IFK<5THENX=5:Y=5:GOSUB520:
    // GOTO69" [Wasserkreatur, siehe BRIDGE_WATER_PLAYER_SPAWN] "ELSE"
    // GOSUB504:FORI=0TOMZ:X(I)=INT(3*RND(TI)+8):Y(I)=INT(9*RND(TI)+1):...).
    // War zuvor FAELSCHLICH als "der Standardfall" fuer ALLE Terrains
    // (default + 5 L-Zweige) dokumentiert/verwendet (siehe DEFAULT_ENEMY_ZONE_*
    // fuer die tatsaechliche Standardformel) -- die Bruecken-Vorlage selbst
    // hatte dadurch GAR KEINE Zonenbeschraenkung (ganze Fahrbahn inkl. Zellen
    // direkt neben dem Spielerspawn), live vom Nutzer als "Gegner stand direkt
    // vor mir" entdeckt.
    static const TypedArray<Int>& BRIDGE_ENEMY_ZONE_X();
    static constexpr Int BRIDGE_ENEMY_ZONE_Y_MIN = 1;
    static constexpr Int BRIDGE_ENEMY_ZONE_Y_MAX = 9;
    // Gegnerzone fuer ALLE Terrains ohne eigenen L-Zweig-Bezug zur Bruecke,
    // d.h. Standardgrundflaeche (Z. 63) UND alle 5 L-Zweig-Terrains
    // Buschland/Wald/Sumpf/Sand/Huegel (DDD-Quellcode.bas Z. 68 "GOSUB515",
    // Routine Z. 515-519: "X(I)=INT(9*RND(TI)+1):Y(I)=INT(3*RND(TI))" -- via
    // Z. 64 (Standard-Fallthrough) UND per "GOTO64" von jedem der fuenf
    // L-Zweige aus erreichbar).
    static constexpr Int DEFAULT_ENEMY_ZONE_X_MIN = 1;
    static constexpr Int DEFAULT_ENEMY_ZONE_X_MAX = 9;
    static constexpr Int DEFAULT_ENEMY_ZONE_Y_MIN = 0;
    static constexpr Int DEFAULT_ENEMY_ZONE_Y_MAX = 2;
    // Z. 482, vollstaendig -- der Port hatte bis 2026-08-20 nur die erste
    // Haelfte (Wasserflaeche + die sechs Untiefen der Zeile 5):
    //
    //     FORI=0TO54:POKE832+I,1:NEXT          Zeilen 0-4 flaches Wasser
    //     FORI=1TO6:POKE887+11*RND(TI),2:NEXT  6x Untiefe in Zeile 5
    //     FORI=1TO8:POKE876+11*RND(1),2:NEXT   8x Untiefe in Zeile 4
    //     POKE887+11*RND(TI),24                1x Dekor-A in Zeile 5
    //
    // `887` ist `$0340`+55 (Zeile 5, Spalte 0), `876` ist +44 (Zeile 4); der
    // Summand `11*RND` waehlt daraus die Spalte 0-10. Anders als bei den
    // generischen Terrains steht hier `RND`, nicht `SYS5856` -- diese Streuung
    // ist also wirklich gleichverteilt (siehe Abschnitt 7 des Analysedokuments
    // fuer den Unterschied).
    static constexpr Int WATER_ROWS_FILLED = 5;
    static constexpr Int WATER_OBSTACLE_ROW = 5;
    static constexpr Int WATER_OBSTACLE_COUNT = 6;
    static constexpr Int WATER_UPPER_OBSTACLE_ROW = 4;
    static constexpr Int WATER_UPPER_OBSTACLE_COUNT = 8;
    static constexpr Int WATER_DECOR_ROW = 5;
    // Z. 67: `IFK=2THENY=2:GOSUB503:Y=9:GOSUB524:GOTO69` -- ein Piratenschiff,
    // das den Spieler an Land stellt, bekommt im Wasserkampf ein eigenes
    // Schiff in die obere Feldhaelfte gezeichnet, und die Piraten stehen
    // darauf (Z. 524-526 verlangt ausdruecklich eine Deckzelle). Der Spieler
    // bleibt bei (5,9) an Land. Ohne diesen Zweig kaempft man gegen ein
    // Piratenschiff, das gar nicht da ist -- Portzustand bis 2026-08-20.
    static constexpr Int WATER_PIRATE_SHIP_ROW = 2;
    // `GOSUB503` = `GOSUB499` plus vier Deckzellen, die das Schiff nach UNTEN
    // verlaengern (`POKEJ+21/+25/+32/+36` mit `J=837+11*Y`): Zeilen 4 und 5,
    // Spalten 4 und 8. Achtung, nicht mit dem Mastzweig aus Z. 499 verwechseln
    // -- der zeichnet bei tief liegenden Schiffen nach oben und benutzt die
    // Spalten 4 und **7**.
    static const TypedArray<Int>& WATER_PIRATE_MAST_ROWS();
    static const TypedArray<Int>& WATER_PIRATE_MAST_COLS();
    static constexpr Int BRIDGE_DECK_ROW_MIN = 3;
    static constexpr Int BRIDGE_DECK_ROW_MAX = 7;
    static constexpr Int BRIDGE_DECK_COL_MIN = 2;
    static constexpr Int BRIDGE_DECK_COL_MAX = 8;
    static const TypedArray<Int>& BRIDGE_WATER_ROWS();
    static constexpr Int BRIDGE_WATER_COL_MIN = 3;
    static constexpr Int BRIDGE_WATER_COL_MAX = 7;
    // Kampf-eigene Dekor-Kachel-IDs ohne WorldTileTypes-Entsprechung (siehe
    // tools/extract_combat_tiles.py, COMBAT_TILE_IDS-Erweiterung; live per
    // VICE-MCP im $0340-Kampfpuffer zweier echter Zufallskaempfe (Sumpf UND
    // Bruecke) bestaetigt: docs/combat_generic_terrain_pattern_analysis.md).
    static constexpr Int TILE_DECOR_A = 24;
    static constexpr Int TILE_DECOR_B = 25;
    // Seekampf (DDD-Quellcode.bas Z. 494-526, siehe
    // docs/ship_system_analysis.md Abschnitt 5 und
    // docs/ship_sea_combat_implementation.md). Drei Varianten, unterschieden
    // am Gegnerindex `K`:
    //   K >= 10          -> Landgegner, Kampf an der Kueste (Z. 495)
    //   K < 10, K <> 2   -> Seegegner auf offener See (Z. 497)
    //   K = 2            -> Piratenschiff, ZWEI Schiffe im Feld (Z. 498)
    static constexpr Int SEA_PIRATE_ENEMY_INDEX = 2;
    static constexpr Int SEA_CREATURE_MAX_INDEX = 10;
    // Z. 499: Rumpf aus Tile 11 (dasselbe Deck wie die Bruecke), Aufbauten aus
    // Tile 85. Die mittlere Rumpfzeile ist BREITER (`2+(I=1)` ist in
    // C64-BASIC `2+(-1)=1`, weil "wahr" dort -1 ist).
    static constexpr Int SHIP_TILE_DECK = WorldTileTypes::Id::TERRAIN_BRIDGE;
    static constexpr Int SHIP_TILE_SUPERSTRUCTURE = 85;
    static constexpr Int SHIP_HULL_COL_MIN = 2;
    static constexpr Int SHIP_HULL_COL_MAX = 9;
    static constexpr Int SHIP_HULL_MIDDLE_COL_MIN = 1;
    static const TypedArray<Int>& SHIP_SUPERSTRUCTURE_COLS();
    // Z. 494/497/498/495: die Spalte ist immer 6, die Zeile haengt an der
    // Variante -- Kueste unten (8), offene See mittig (5), Piratenkampf auf
    // dem UNTEREN der beiden Schiffe (7).
    static constexpr Int SEA_PLAYER_COLUMN = 6;
    static constexpr Int SEA_COAST_SHIP_ROW = 8;
    static constexpr Int SEA_OPEN_SHIP_ROW = 5;
    static constexpr Int SEA_PIRATE_ENEMY_SHIP_ROW = 3;
    static constexpr Int SEA_PIRATE_PLAYER_SHIP_ROW = 7;
    // Z. 495: Zeilen 6-10 flaches Wasser, dazu Untiefen und Sand als
    // Kuestenstreifen. Die Zeilen 0-3 behalten das Landterrain aus Z. 58-63.
    static constexpr Int SEA_COAST_WATER_ROW_MIN = 6;
    static constexpr Int SEA_COAST_SHOAL_ROW = 5;
    static constexpr Int SEA_COAST_SHOAL_COUNT = 6;
    static const TypedArray<Int>& SEA_COAST_SAND_ROWS();
    static constexpr Int SEA_COAST_SAND_COUNT = 10;
    static constexpr Int SEA_COAST_LOWER_SHOAL_ROW = 6;
    static constexpr Int SEA_COAST_LOWER_SHOAL_COUNT = 8;
    // Z. 520/524: die Gegnerzonen der beiden Seevarianten.
    static const TypedArray<Int>& SEA_OPEN_ENEMY_ROWS_TOP();
    static const TypedArray<Int>& SEA_OPEN_ENEMY_ROWS_BOTTOM();
    static const TypedArray<Int>& SEA_PIRATE_ENEMY_ROWS();
    static constexpr Int SEA_PIRATE_ENEMY_COL_MIN = 2;
    static constexpr Int SEA_PIRATE_ENEMY_COL_MAX = 9;
    static constexpr Int TILE_DECOR_TREE = 70;
    // Standardgrundflaeche (DDD-Quellcode.bas Z. 63, siehe Klassendoku oben) --
    // Basis fuer JEDES Terrain ohne eigenen L-Zweig: Bruecke, Wasserkreatur-
    // Fallback, sowie Terrains ganz ohne Sonderbehandlung. Live per VICE-MCP an
    // einem echten Bruecken-Zufallskampf exakt bestaetigt (Randzellen-
    // Wertverteilung: Grasland-Basis + genau 2x Buschland(4) + genau 3x
    // Dekor-A(24)).
    static constexpr Int _DEFAULT_FILL = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    static const TypedArray<TypedArray<Int>>& _DEFAULT_STEPS();
    // Generische L-Zweig-Terrainvorlagen (DDD-Quellcode.bas Z. 476-481, siehe
    // docs/combat_generic_terrain_pattern_analysis.md): jede Vorlage besteht aus
    // einer POKE2,<basis>:SYS5782-Grundflaechenfuellung, gefolgt von einer
    // Sequenz aus POKE2,<wert>:FORI=1TO<n>:SYS5856:NEXT-Zufallsplatzierungen.
    // SYS5856 pokt bei JEDEM Aufruf eine EIGENE Zufallszelle ueber das gesamte
    // 11x11-Feld (Ersetzung erlaubt -- ein spaeterer Schritt kann eine fruehere
    // Kachel ueberschreiben), daher hier als Reihenfolge aus (Wert, Anzahl)
    // modelliert, nicht als Menge eindeutiger Positionen (Unterschied zur
    // Untiefen-Platzierung in _build_water_template(), siehe dortige Klassendoku).
    // Buschland (L=4, Z. 476) faellt im Original per BASIC-Zeilennummernreihen-
    // folge OHNE GOTO in Z. 477 (Dekor-Abschluss) hinein -- hier bereits
    // vollstaendig als eine Sequenz aufgeloest.
    static constexpr Int _BUSH_FILL = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    static const TypedArray<TypedArray<Int>>& _BUSH_STEPS();
    // Wald (L=5, Z. 478) springt explizit "GOTO477" in denselben Dekor-Abschluss
    // wie Buschland. Dass hier die Grundflaeche voll mit Buschland gefuellt und
    // dann mit ZWANZIG Baeumen bestueckt wird -- gegen genau EINEN Baum im
    // Buschland-Zweig -- ist einer der Belege dafuer, dass L=5 der Wald ist
    // (siehe WorldTileTypes-Klassendoku, Korrektur 2026-08-14).
    static constexpr Int _FOREST_FILL = WorldTileTypes::Id::TERRAIN_BUSHLAND;
    static const TypedArray<TypedArray<Int>>& _FOREST_STEPS();
    // Sumpf (L=6, Z. 479) ist in sich abgeschlossen (kein GOTO477) -- live per
    // VICE-MCP im $0340-Kampfpuffer eines echten Sumpf-Zufallskampfs exakt
    // bestaetigt (siehe docs/combat_generic_terrain_pattern_analysis.md).
    static constexpr Int _SWAMP_FILL = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    static const TypedArray<TypedArray<Int>>& _SWAMP_STEPS();
    // Sand/Wueste (L=7, Z. 480) ist in sich abgeschlossen.
    static constexpr Int _DESERT_FILL = WorldTileTypes::Id::TERRAIN_DESERT;
    static const TypedArray<TypedArray<Int>>& _DESERT_STEPS();
    // Huegel (L=8, Z. 481) ist in sich abgeschlossen.
    static constexpr Int _HILLS_FILL = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    static const TypedArray<TypedArray<Int>>& _HILLS_STEPS();
    // Terrain-ID -> map_variant_id-String fuer die fuenf generischen L-Zweige
    // (Bruecke wird gesondert behandelt, siehe resolve_template_variant()).
    static const Dictionary& _PROCEDURAL_TERRAIN_VARIANTS();
    // Mit Ersetzung (wie SYS5856 im Original) -- KEINE Eindeutigkeitsgarantie,
    // anders als _pick_unique_random_ints() (siehe dortige Klassendoku fuer den
    // Unterschied zur Wasser-Vorlagen-Untiefenplatzierung).
    //
    // **SYS5856 ist seit 2026-08-20 disassembliert** (`ddd.asmb` `$16E0`, vier
    // Befehle) -- vorher stand hier eine Gleichverteilung ueber die 121 Zellen
    // als ausdrueckliche Annahme:
    //
    //     $16E0  LDA $D012   ; die aktuelle RASTERZEILE, kein RND
    //            AND #$7F    ; auf 0..127 maskiert
    //            TAX
    //            LDA $02     ; der per POKE2 gesetzte Kachelwert
    //            STA $0340,X
    //
    // Daraus folgen zwei Dinge, die die alte Annahme nicht hatte:
    //
    // 1. **Der Indexraum ist 0..127, das Feld hat aber nur 121 Zellen.**
    //    `SYS5782` fuellt `$0340`-`$03B8` (`LDX #$79` = 121). Die Indizes
    //    121-127 landen in `$03B9`-`$03BF`, und diese sieben Bytes werden
    //    nirgends gelesen -- weder im Maschinencode noch im BASIC. Ein solcher
    //    Poke verpufft also folgenlos: das Hindernis fehlt einfach.
    // 2. **Die Verteilung ist schief.** PAL zaehlt 312 Rasterzeilen, `AND #$7F`
    //    faltet sie auf 128 Werte: die Indizes 0-55 werden dreifach getroffen,
    //    56-127 nur doppelt. Die vorderen fuenf Feldzeilen bekommen damit
    //    1,5x so viele Hindernisse wie der Rest.
    //
    // Beides ist hier nachgebildet, indem die Rasterzeile selbst gewuerfelt
    // wird.
    //
    // **Und mehr ist nicht nachzubilden -- seit dem 2026-09-14 gemessen.**
    // Hier stand bis dahin, die Feinstruktur fehle: im Original wandere die
    // Rasterzeile zwischen zwei Aufrufen um einen nahezu festen Betrag weiter,
    // wodurch die Treffer in Clustern laegen (live gemessen 41 verschiedene
    // Zellen bei 90 Aufrufen, wo dieses Modell rund 61 liefert).
    //
    // Der Schrittbetrag ist jetzt gemessen -- CIA-2-Timer im Kaskadenmodus,
    // `ddd.asmb` von Hand geladen, die Schleife aus `twna` Z. 476
    // (`FORI=1TO90:SYS5856:NEXT`) **unveraendert** als Messstrecke:
    //
    //     je Durchlauf   6 323 Zyklen
    //     PAL            63 Zyklen je Rasterzeile
    //     Delta          100,4 Rasterzeilen
    //
    // Entscheidend ist die Nachkommastelle: Delta liegt weit von einem
    // ganzzahligen Wert entfernt, und der KERNAL-Interrupt (alle 2,6
    // Durchlaeufe einer) verschiebt ihn zusaetzlich. Drei Durchgaenge trafen
    // **64, 65 und 69** verschiedene Zellen -- der Erwartungswert einer
    // Gleichverteilung ist 65. Keine Cluster, keine Blockstruktur.
    //
    // Die 41 von 2026-08-20 waren ein Artefakt des Messwerkzeugs: dort stand
    // `POKE2,I` IM Schleifenkoerper (jeder Aufruf sollte seine Schleifennummer
    // schreiben), und diese eine Anweisung kostet rund 50 Rasterzeilen und
    // schiebt Delta auf einen Gitterwert. Mit derselben Zeile nachgestellt
    // kamen wieder 45 Zellen in sechs Bloecken heraus.
    //
    // Siehe docs/combat_generic_terrain_pattern_analysis.md Abschnitt 7.3.
    static constexpr Int RASTER_LINES = 312;
    static constexpr Int RASTER_INDEX_MASK = 0x7F;

    String last_error;

    Ref<CombatMapData> build_for_encounter(Ref<WorldEncounterData> encounter, Int travel_mode, Ref<RandomNumberGenerator> rng);
    String resolve_template_variant(Ref<WorldEncounterData> encounter);
    Array _ground_recipe(Int terrain_id);
    bool _is_water_creature(Ref<WorldEncounterData> encounter);
    Int _own_table_movement_type(Ref<WorldEncounterData> encounter);
    Int _resolved_own_movement_type(Ref<WorldEncounterData> encounter);
    Ref<CombatMapData> _build_water_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    Ref<CombatMapData> _build_bridge_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    Ref<CombatMapData> _build_procedural_template(
        Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng, String variant_id, Int fill_value, Array steps);
    Int _sea_enemy_index(Ref<WorldEncounterData> encounter);
    Ref<CombatMapData> _build_sea_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    Ref<CombatMapData> _build_sea_coast_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    Int _sea_fill(Int terrain_id);
    Ref<CombatMapData> _build_sea_open_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    Ref<CombatMapData> _build_sea_pirate_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng);
    void _draw_ship(Ref<CombatMapData> map_data, Int row);
    TypedArray<Vector2i> _sea_open_enemy_zone(Ref<CombatMapData> map_data);
    TypedArray<Vector2i> _sea_pirate_enemy_zone(Ref<CombatMapData> map_data);
    void _clear_standard_player_cell(Ref<CombatMapData> map_data);
    void _scatter_in_rows(Ref<CombatMapData> map_data, Ref<RandomNumberGenerator> rng, Array rows, Int value, Int count);
    Dictionary _sea_metadata(String source_reference, String note);
    TypedArray<PackedInt32Array> _filled_grid(Int value);
    void _apply_random_obstacles(Ref<CombatMapData> map_data, Ref<RandomNumberGenerator> rng, Int value, Int count);
    TypedArray<Vector2i> _bridge_enemy_zone(Vector2i player_spawn);
    TypedArray<Vector2i> _default_enemy_zone(Vector2i player_spawn);
    TypedArray<Int> _pick_unique_random_ints(Ref<RandomNumberGenerator> rng, Int count, Int upper_exclusive);
};

}  // namespace ddd
