#include "game/map/world_tile_types.h"

namespace ddd {

const Dictionary& WorldTileTypes::Id::dictionary() {
    static const Dictionary value = dict(
        {{"TERRAIN_WATER_DEEP"_s, TERRAIN_WATER_DEEP},
         {"TERRAIN_WATER_SHALLOW"_s, TERRAIN_WATER_SHALLOW},
         {"TERRAIN_WATER_SHOAL"_s, TERRAIN_WATER_SHOAL},
         {"TERRAIN_GRASSLAND"_s, TERRAIN_GRASSLAND},
         {"TERRAIN_BUSHLAND"_s, TERRAIN_BUSHLAND},
         {"TERRAIN_FOREST"_s, TERRAIN_FOREST},
         {"TERRAIN_SWAMP"_s, TERRAIN_SWAMP},
         {"TERRAIN_DESERT"_s, TERRAIN_DESERT},
         {"TERRAIN_HILLS"_s, TERRAIN_HILLS},
         {"TERRAIN_MOUNTAIN"_s, TERRAIN_MOUNTAIN},
         {"TERRAIN_LAVA"_s, TERRAIN_LAVA},
         {"TERRAIN_BRIDGE"_s, TERRAIN_BRIDGE},
         {"LOCATION_TOWN"_s, LOCATION_TOWN},
         {"LOCATION_CASTLE"_s, LOCATION_CASTLE},
         {"LOCATION_DRUID_HUT"_s, LOCATION_DRUID_HUT},
         {"LOCATION_TOWER"_s, LOCATION_TOWER},
         {"LOCATION_TEMPLE"_s, LOCATION_TEMPLE},
         {"LOCATION_SKULL_KEEP"_s, LOCATION_SKULL_KEEP},
         {"LOCATION_KEEP"_s, LOCATION_KEEP},
         {"LOCATION_CAVE"_s, LOCATION_CAVE}});
    return value;
}

// Reine Metadaten-Datenklasse fuer eine einzelne Tile-ID.

Ref<WorldTileTypes::TileInfo> WorldTileTypes::_make(
    Int p_id, String p_display_name, String p_internal_name, Int p_category, Int p_access_on_foot, Int p_access_mounted,
    Int p_access_by_ship, Int p_access_by_flight, bool p_is_location_marker, Int p_confidence) {
    return make<WorldTileTypes::TileInfo>(
        p_id, p_display_name, p_internal_name, p_category, p_access_on_foot, p_access_mounted, p_access_by_ship, p_access_by_flight,
        p_is_location_marker, p_confidence);
}

// Baut die Registry bei jedem Aufruf frisch (siehe Klassendoku oben zum
// Verzicht auf static-var-Caching).
//
// Regel fuer Access-Werte: ALLOWED/BLOCKED nur, wenn die Katalogtabelle
// (docs/world_tile_catalog.md, Abschnitt 2) fuer genau diese Zelle ein
// unqualifiziertes "ja" bzw. "nein" nennt. Enthaelt die Katalogzelle einen
// Unsicherheitsvermerk ("ungeklaert", "wahrscheinlich", "evtl."), wird
// UNKNOWN gesetzt.
//
// KORREKTUR 2026-08-10 (siehe docs/world_flight_analysis.md Abschnitt 8.2):
// Die FLUG-Spalte ist keine eigene Regel mehr, sondern **identisch mit der
// Fuss-Spalte**. Grund: `TravelMode.FLIGHT` beschreibt im Port den Spieler,
// der auf der Feuerechse SITZT -- und das Original behandelt ihn dabei
// exakt wie einen Fussgaenger. Die Kollisionsroutine `$12DA`
// (`ddd.asmb.asm`) verzweigt nur fuer `$C005 == 4` (Schiff) gesondert;
// jeder andere Wert, auch die 5 der Feuerechse, laeuft durch denselben
// Zweig wie Modus 1. Zweiter, unabhaengiger Beleg: der Schrittklang
// `ONPEEK(49157)GOSUB584,585,585,586,584` (twna Z. 582) gibt Modus 5
// denselben Klang wie Modus 1.
//
// Das eigentliche FLIEGEN ist im Original kein Bewegungsmodus, sondern eine
// eigene Programmschleife (twna Z. 45-54), die diese Tabelle gar nicht
// befragt -- siehe WorldMapView._advance_flight_step(). Auch die
// Handbuchstelle zum Gebirge ("...bleiben Berge fuer jeden, der nicht
// fliegen kann, ein unueberwindbares Hindernis") meint diese Schleife, nicht
// den Ritt am Boden; Gebirge steht deshalb jetzt auch fuer FLIGHT auf
// BLOCKED.
//
// Vorher stand hier fuer FLIGHT fast ueberall UNKNOWN. Praktische Folge:
// wer im Port auf die Feuerechse stieg, bekam auf JEDEM Feld ausser Gebirge
// "NICHT HIER!" und konnte sich nicht mehr bewegen.
Dictionary WorldTileTypes::_build_registry() {
    Dictionary registry;
    // Katalog: Fuss=nein, Pferd=nein, Schiff=ja (alle unqualifiziert).
    // Flug: im Katalog nicht behandelt -> UNKNOWN.
    registry.set(
        Id::TERRAIN_WATER_DEEP, _make(
                                    Id::TERRAIN_WATER_DEEP, "Tiefes Wasser"_s, "TERRAIN_WATER_DEEP"_s, Category::WATER, Access::BLOCKED,
                                    Access::BLOCKED, Access::ALLOWED, Access::BLOCKED, false, Confidence::CONFIRMED));
    registry.set(
        Id::TERRAIN_WATER_SHALLOW, _make(
                                       Id::TERRAIN_WATER_SHALLOW, "Flaches Wasser"_s, "TERRAIN_WATER_SHALLOW"_s, Category::WATER,
                                       Access::BLOCKED, Access::BLOCKED, Access::ALLOWED, Access::BLOCKED, false, Confidence::CONFIRMED));
    // Katalog nannte Fuss/Pferd bei seichtem Wasser "ungeklaert" -> zuvor
    // UNKNOWN. Per 6502-Disassemblierung der Original-Kollisionsroutine
    // (reverse-engineering-dschwen/c64/DDD1/ddd.asmb.asm, Routine l12EC,
    // Nutzerhinweis 2026-08-04, live per VICE bestaetigt -- ein blockierter
    // Versuch zeigt "BLOCKIERT!", nie "NICHT HIER!"): "CMP #$03:BMI l12E5"
    // blockiert JEDE Ziel-Tile-ID < 3 fuer Fuss UND Pferd (die Routine
    // unterscheidet Fuss/Pferd ueberhaupt nicht, nur Schiff vs. Rest) --
    // Seichtes Wasser (2) ist damit ebenso blockiert wie Tiefes/Flaches
    // Wasser (0/1), jetzt CONFIRMED statt "ungeklaert".
    registry.set(
        Id::TERRAIN_WATER_SHOAL, _make(
                                     Id::TERRAIN_WATER_SHOAL, "Seichtes Wasser"_s, "TERRAIN_WATER_SHOAL"_s, Category::WATER,
                                     Access::BLOCKED, Access::BLOCKED, Access::BLOCKED, Access::BLOCKED, false, Confidence::CONFIRMED));
    // Identitaet CONFIRMED (2026-08-14): Farbtabelle $C800 gibt Kachel 3 die
    // Farbe 5 (Gruen), das Zeichen 73 ist ein gleichmaessiges feines
    // Sprenkelmuster. Handbuch 3.1: "Grasland wird als gruen gesprenkelte
    // Flaeche dargestellt." Gegenprobe: dieselbe Grafik in Gelb ist Sand (7).
    registry.set(
        Id::TERRAIN_GRASSLAND, _make(
                                   Id::TERRAIN_GRASSLAND, "Grasland"_s, "TERRAIN_GRASSLAND"_s, Category::TERRAIN, Access::ALLOWED,
                                   Access::ALLOWED, Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // KORREKTUR 2026-08-14: Buschland ist Kachel 4, Wald Kachel 5 -- bis dahin
    // stand es hier vertauscht (siehe Klassendoku oben, Abschnitt "Kachel 4/5").
    // Handbuch 3.1: "BUSCHLAND ... wird als hellgruene, groessere Punkte
    // dargestellt und ist noch licht genug, so dass man weit hindurchsehen
    // kann." Die Farbtabelle $C800 fuehrt fuer Kachel 4 Farbe 13 (Hellgruen).
    // Beide Kacheln sind zugangsgleich; die Korrektur aendert deshalb keinen
    // Access-Wert, nur die Zuordnung von Name zu ID. Confidence jetzt
    // CONFIRMED statt PROBABLE (fuenf unabhaengige Belege, siehe Klassendoku).
    registry.set(
        Id::TERRAIN_BUSHLAND, _make(
                                  Id::TERRAIN_BUSHLAND, "Buschland"_s, "TERRAIN_BUSHLAND"_s, Category::TERRAIN, Access::ALLOWED,
                                  Access::ALLOWED, Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Handbuch 3.1: "WALD wird als grosse, dunkelgruene Punkte dargestellt ...
    // Ihre Kronen bilden ein fast undurchdringliches Blaetterdach." Farbtabelle
    // $C800: Kachel 5 traegt Farbe 5 (Gruen, dunkel); die Sichtroutine $1182
    // blockiert genau die Werte 20, 5 und 9 -- Wald und Gebirge, wie das
    // Handbuch es beschreibt.
    // Katalog: Pferd "ja (nur im Schritt, Galopp bringt keinen Vorteil)"
    // ist eine Tempo-, keine Zugangs-Einschraenkung (woertliches
    // Handbuchzitat 9.2.2) -> weiterhin ALLOWED. Genau dieser fehlende
    // Galoppvorteil haengt im Original an Kachel 5 (Z. 582 "PEEK(2)=5",
    // WorldGallopService) -- ein weiterer Beleg fuer Wald = 5.
    registry.set(
        Id::TERRAIN_FOREST, _make(
                                Id::TERRAIN_FOREST, "Wald"_s, "TERRAIN_FOREST"_s, Category::TERRAIN, Access::ALLOWED, Access::ALLOWED,
                                Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Katalog: Fuss "ja, aber gefaehrlich" (Gefahr, keine Zugangsfrage)
    // -> ALLOWED. Pferd stand als "ungeklaert" auf UNKNOWN.
    // KORREKTUR 2026-08-14: ALLOWED. Die Kollisionsroutine $12DA
    // unterscheidet Fuss und Pferd ueberhaupt nicht -- sie verzweigt einzig
    // fuer $C005 == 4 (Schiff) gesondert und blockiert sonst nur
    // Kachel < 3, Kachel == 9 und Kachel >= 28 (Rohbytes gegengelesen,
    // siehe Klassendoku "Kollisionsroutine"). Sumpf (6) faellt durch keine
    // dieser Bedingungen, in keinem Landmodus.
    // Identitaet jetzt CONFIRMED: twna Z. 8/264-266 gibt auf Kachel 6
    // "SUMPFGAS!"/"VERGIFTET!", Z. 10/493 "MOORLEICHEN" -- beides woertlich
    // die Sumpfbeschreibung des Handbuchs (Kap. 3.1).
    registry.set(
        Id::TERRAIN_SWAMP, _make(
                               Id::TERRAIN_SWAMP, "Sumpf"_s, "TERRAIN_SWAMP"_s, Category::TERRAIN, Access::ALLOWED, Access::ALLOWED,
                               Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Identitaet CONFIRMED (2026-08-14): Kachel 7 benutzt dasselbe
    // Sprenkelzeichen 73 wie Grasland (3) und unterscheidet sich einzig
    // durch die Farbe -- Farbtabelle $C800 fuehrt fuer 7 die Farbe 7 (Gelb),
    // fuer 3 die Farbe 5 (Gruen). Handbuch 3.1 beschreibt beide mit
    // demselben Wort und trennt sie genauso: "Grasland wird als gruen
    // gesprenkelte Flaeche dargestellt" / "Sand wird als gelb gesprenkelte
    // Flaeche dargestellt".
    registry.set(
        Id::TERRAIN_DESERT, _make(
                                Id::TERRAIN_DESERT, "Sand"_s, "TERRAIN_DESERT"_s, Category::TERRAIN, Access::ALLOWED, Access::ALLOWED,
                                Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Pferd-Zelle trug im Katalog einen Unsicherheitsvermerk ("ja
    // (wahrscheinlich, evtl. unwegsam)") -> stand auf UNKNOWN.
    // KORREKTUR 2026-08-14: ALLOWED, gleiche Begruendung wie beim Sumpf --
    // $12DA kennt keinen Unterschied zwischen Fuss und Pferd.
    // Identitaet CONFIRMED: Farbtabelle $C800 gibt Kachel 8 die Farbe
    // 15 = Hellgrau, und das Zeichenmuster zeigt Bogen-/Buckelformen.
    // Handbuch 3.1: "HUEGEL sind als hellgraue Buckel erkennbar." -- Farbwort
    // und Formwort treffen beide woertlich zu.
    registry.set(
        Id::TERRAIN_HILLS, _make(
                               Id::TERRAIN_HILLS, "Huegel"_s, "TERRAIN_HILLS"_s, Category::TERRAIN, Access::ALLOWED, Access::ALLOWED,
                               Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Katalog: Fuss/Pferd "nein" unqualifiziert -> BLOCKED. Der Flugwert
    // stand hier als einziger im ganzen Katalog woertlich belegt auf ALLOWED
    // ("unueberwindbares Hindernis fuer jeden, der nicht fliegen kann") --
    // seit 2026-08-10 BLOCKED, weil die Handbuchstelle das FLIEGEN meint
    // (twna Z. 45-54, eigene Schleife ohne Kollisionspruefung) und nicht den
    // Ritt am Boden. Siehe Klassendoku oben.
    // Identitaet CONFIRMED (2026-08-14): Kachel 9 ist die EINZIGE Landkachel,
    // die $12DA gesondert sperrt (`CMP #$09 : BEQ`) -- genau die Rolle, die
    // das Handbuch 3.1 dem Gebirge gibt: "so bleiben Berge fuer jeden, der
    // nicht fliegen kann, ein unueberwindbares Hindernis". Dazu Farbe 8
    // (Orange, die hellste braunnahe C64-Farbe -- Handbuch: "hellbraune
    // Bergspitzen"), ein Zackenmuster und der Sichtblocker $1182, der neben
    // 20 und 5 nur die 9 fuehrt (Handbuch: Wald und Gebirge versperren die
    // Sicht).
    registry.set(
        Id::TERRAIN_MOUNTAIN, _make(
                                  Id::TERRAIN_MOUNTAIN, "Gebirge"_s, "TERRAIN_MOUNTAIN"_s, Category::TERRAIN, Access::BLOCKED,
                                  Access::BLOCKED, Access::BLOCKED, Access::BLOCKED, false, Confidence::CONFIRMED));
    // Katalog: Fuss "nein (lebensgefaehrlich)", Pferd "nein" -> BLOCKED
    // (belegt). Schiff "nein" (kein Gewaesser) -> BLOCKED. Flug: der
    // Katalog nennt fuer Lava keine Flugregel -> UNKNOWN (Korrektur
    // gegenueber der vorherigen Fassung, die dies faelschlich auf
    // "false"/blockierend vorwegnahm, ohne dass eine Quelle das belegt).
    // KORREKTUR 2026-08-07 (live per VICE disassembliert, siehe
    // docs/ship_system_analysis.md Abschnitt 2.1): Lava ist zu Fuss
    // BETRETBAR. Die Kollisionsroutine $12DA blockiert nur Kachel < 3,
    // Kachel 9 und Kachel >= 28 -- die 10 faellt durch keine dieser
    // Bedingungen. Der Betretensfall steht in DDD-Quellcode.bas Z. 284-288:
    // ohne Feuerring (49348) "LAVA VERBRENNT DICH!", HP-30, Tod bei HP<1
    // (K=4) und Rueckschub in die Gegenrichtung; MIT Feuerring "GOTO 7",
    // also kein Schaden und man bleibt stehen.
    // Zwingend auch geometrisch: alle 8 Nachbarn der Schaedelfeste (17)
    // sind Lava (siehe docs/world_tile_catalog.md) -- waere Lava gesperrt,
    // waere das Endgebiet unerreichbar und das Spiel unloesbar.
    // Die fruehere BLOCKED-Angabe stammte aus der Handbuchformulierung
    // "lebensgefaehrlich", nicht aus dem Code.
    registry.set(
        Id::TERRAIN_LAVA, _make(
                              Id::TERRAIN_LAVA, "Lava"_s, "TERRAIN_LAVA"_s, Category::HAZARD, Access::ALLOWED, Access::ALLOWED,
                              Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Identitaet CONFIRMED (2026-08-14): die Zahl 11 steht woertlich im
    // Treiber. twna Z. 11: `IFPEEK(2)=11THENIFRND(TI)<.2GOTO490`, und Z. 490
    // druckt "BRUECKENTROLLE" / "UEBERFALLEN DICH!". Handbuch 3.2: "BRUECKEN
    // sind ... ueber die grossen Fluesse gebaut worden. Vorsicht, unter
    // manchen von ihnen lauern jetzt Trolle, die unvorsichtige Wanderer
    // ueberfallen." Damit ist die frueher notierte "Verdachtsdeutung"
    // erledigt; passend dazu grenzen alle 9 Vorkommen an Kachel 2 (Fluss).
    registry.set(
        Id::TERRAIN_BRIDGE, _make(
                                Id::TERRAIN_BRIDGE, "Bruecke"_s, "TERRAIN_BRIDGE"_s, Category::CROSSING, Access::ALLOWED, Access::ALLOWED,
                                Access::BLOCKED, Access::ALLOWED, false, Confidence::CONFIRMED));
    // Schiffszugang stand als "ungeklaert" auf UNKNOWN.
    // KORREKTUR 2026-08-14: BLOCKED. Der Schiffszweig von $12DA ist
    // `LDA $60 : CMP #$02 : BPL <blockiert>` -- ein Schiff kann ausser
    // Kachel 0 und 1 NICHTS betreten, Ortsfelder eingeschlossen. Die
    // Haefen von Worthal/Damraskan aus dem Handbuch sind also keine
    // befahrbaren Stadtfelder; man geht von Bord (Z. 417/418 setzt nur
    // $C005 auf 1) und betritt die Stadt zu Fuss.
    registry.set(
        Id::LOCATION_TOWN, _make(
                               Id::LOCATION_TOWN, "Stadt"_s, "LOCATION_TOWN"_s, Category::LOCATION, Access::ALLOWED, Access::ALLOWED,
                               Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    registry.set(
        Id::LOCATION_CASTLE, _make(
                                 Id::LOCATION_CASTLE, "Schloss"_s, "LOCATION_CASTLE"_s, Category::LOCATION, Access::ALLOWED,
                                 Access::ALLOWED, Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    // Identitaet CONFIRMED (2026-08-14): twna Z. 391 `IFPEEK(2)=14GOTO401`,
    // und Z. 401 druckt "HUETTE". Der frueher offen gehaltene Widerspruch
    // ("kein Wasser neben (64,89), obwohl das Handbuch vom Ostufer des
    // Waldsees spricht") war ein Koordinatenfehler: 64 ist das $C002-Literal,
    // die Kartenspalte ist 61 (Literal minus 3, inzwischen an allen SIEBEN
    // Stadtliteralen plus der Hoehle gegengeprueft -- 8/8, siehe
    // docs/location_entry_analysis.md Abschnitt 17.1; hier stand "vier").
    // Auf (61,89) steht Kachel 1 -- der Spieler startet IM
    // See, die Huette liegt drei Felder oestlich am Ufer, dahinter Wald (5).
    // Handbuch 3.2: "Am Ostufer des Waldsees ... wohnt ein alter Druide in
    // seiner kleinen bescheidenen Huette."
    registry.set(
        Id::LOCATION_DRUID_HUT, _make(
                                    Id::LOCATION_DRUID_HUT, "Druidenhuette"_s, "LOCATION_DRUID_HUT"_s, Category::LOCATION, Access::ALLOWED,
                                    Access::ALLOWED, Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    registry.set(
        Id::LOCATION_TOWER, _make(
                                Id::LOCATION_TOWER, "Turm"_s, "LOCATION_TOWER"_s, Category::LOCATION, Access::ALLOWED, Access::ALLOWED,
                                Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    // Identitaet CONFIRMED (2026-08-14): twna Z. 394 `IFPEEK(2)=16GOTO404`,
    // und Z. 404 druckt "TEMPEL". Der Schiffszugang stand als "ungeklaert"
    // (Kuestenlage) auf UNKNOWN und ist jetzt BLOCKED -- gleiche Begruendung
    // wie bei der Stadt: der Schiffszweig von $12DA laesst nur 0 und 1 zu.
    registry.set(
        Id::LOCATION_TEMPLE, _make(
                                 Id::LOCATION_TEMPLE, "Tempel"_s, "LOCATION_TEMPLE"_s, Category::LOCATION, Access::ALLOWED, Access::ALLOWED,
                                 Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    // Fuss "ja (falls Lavaring ueberwunden)" -> ALLOWED (die Kachel selbst
    // ist begehbar; die Bedingung betrifft die umliegenden Lava-Kacheln).
    // KORREKTUR 2026-08-14: Pferd/Einhorn stand auf BLOCKED, weil der
    // Katalog "nein (Lava ringsum)" notierte. Das war ein Verhaltensfehler:
    // er presst eine Aussage ueber die NACHBARfelder in die Eigenschaft
    // dieser Kachel. $12DA unterscheidet Fuss und Pferd nicht, und die
    // Lava-Nachbarn stehen seit 2026-08-07 selbst auf ALLOWED (auch
    // beritten) -- der Lavaring war also schon vorher kein Riegel. Die
    // Schaedelfeste ist damit in jedem Landmodus betretbar.
    registry.set(
        Id::LOCATION_SKULL_KEEP, _make(
                                     Id::LOCATION_SKULL_KEEP, "Schaedelfeste"_s, "LOCATION_SKULL_KEEP"_s, Category::LOCATION,
                                     Access::ALLOWED, Access::ALLOWED, Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    registry.set(
        Id::LOCATION_KEEP, _make(
                               Id::LOCATION_KEEP, "Burg"_s, "LOCATION_KEEP"_s, Category::LOCATION, Access::ALLOWED, Access::ALLOWED,
                               Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    registry.set(
        Id::LOCATION_CAVE, _make(
                               Id::LOCATION_CAVE, "Hoehle"_s, "LOCATION_CAVE"_s, Category::LOCATION, Access::ALLOWED, Access::ALLOWED,
                               Access::BLOCKED, Access::ALLOWED, true, Confidence::CONFIRMED));
    return registry;
}

// Technischer Sicherheitsfallback fuer unbekannte Tile-IDs: dies ist KEINE
// fachliche Aussage aus docs/world_tile_catalog.md (der Katalog kennt nur
// 0..19), sondern eine bewusst restriktive Engine-Vorgabe, die jede
// Bewegungsart blockiert, damit ein unbekannter/fehlerhafter Kartenwert
// niemals versehentlich Bewegung erlaubt.
Ref<WorldTileTypes::TileInfo> WorldTileTypes::_build_fallback() {
    return _make(
        -1, "Unbekannt"_s, "UNKNOWN"_s, Category::TERRAIN, Access::BLOCKED, Access::BLOCKED, Access::BLOCKED, Access::BLOCKED, false,
        Confidence::UNRESOLVED);
}

bool WorldTileTypes::is_valid_id(Int tile_id) {
    return _build_registry().has(tile_id);
}

// Sortierte Liste aller definierten Tile-IDs (fuer Tests und Iteration).
TypedArray<Int> WorldTileTypes::get_all_ids() {
    TypedArray<Int> ids;
    for (Variant key : _build_registry().keys()) {
        ids.append(key.to<Int>());
    }
    ids.sort();
    return ids;
}

// Liefert die Metadaten einer Tile-ID. Fuer unbekannte IDs wird der
// technische Sicherheitsfallback zurueckgegeben, niemals null.
Ref<WorldTileTypes::TileInfo> WorldTileTypes::get_info(Int tile_id) {
    Dictionary registry = _build_registry();
    if (registry.has(tile_id)) {
        return registry[tile_id].to<WorldTileTypes::TileInfo>();
    }
    return _build_fallback();
}

Int WorldTileTypes::_access_for(Ref<WorldTileTypes::TileInfo> info, Int travel_mode) {
    switch (travel_mode) {
        case TravelMode::FOOT: {
            return info->access_on_foot;
        }
        case TravelMode::MOUNTED: {
            return info->access_mounted;
        }
        case TravelMode::SHIP: {
            return info->access_by_ship;
        }
        case TravelMode::FLIGHT: {
            return info->access_by_flight;
        }
    }
    return Access::UNKNOWN;
}

bool WorldTileTypes::is_access_allowed(Int tile_id, Int travel_mode) {
    return _access_for(get_info(tile_id), travel_mode) == Access::ALLOWED;
}

bool WorldTileTypes::is_access_blocked(Int tile_id, Int travel_mode) {
    return _access_for(get_info(tile_id), travel_mode) == Access::BLOCKED;
}

// true, sobald die Quellenlage ALLOWED oder BLOCKED hergibt; false bei
// UNKNOWN. Nuetzlich, um "wir wissen es nicht" explizit von einer echten
// Entscheidung zu unterscheiden, statt UNKNOWN stillschweigend als
// BLOCKED zu behandeln.
bool WorldTileTypes::is_access_known(Int tile_id, Int travel_mode) {
    return _access_for(get_info(tile_id), travel_mode) != Access::UNKNOWN;
}

String WorldTileTypes::access_to_string(Int access) {
    switch (access) {
        case Access::ALLOWED: {
            return "allowed"_s;
        }
        case Access::BLOCKED: {
            return "blocked"_s;
        }
        case Access::UNKNOWN: {
            return "unknown"_s;
        }
    }
    return "unknown"_s;
}

String WorldTileTypes::category_to_string(Int category) {
    switch (category) {
        case Category::WATER: {
            return "water"_s;
        }
        case Category::TERRAIN: {
            return "terrain"_s;
        }
        case Category::HAZARD: {
            return "hazard"_s;
        }
        case Category::CROSSING: {
            return "crossing"_s;
        }
        case Category::LOCATION: {
            return "location"_s;
        }
    }
    return "terrain"_s;
}

String WorldTileTypes::confidence_to_string(Int confidence) {
    switch (confidence) {
        case Confidence::CONFIRMED: {
            return "confirmed"_s;
        }
        case Confidence::PROBABLE: {
            return "probable"_s;
        }
        case Confidence::UNRESOLVED: {
            return "unresolved"_s;
        }
    }
    return "unresolved"_s;
}

static const ClassBinder<WorldTileTypes> binder_WorldTileTypes("WorldTileTypes", "res://scripts/map/world_tile_types.gd", [](ClassInfo& c) {
    c.constant("Id", [] { return Variant(WorldTileTypes::Id::dictionary()); });
});

void WorldTileTypes::TileInfo::_init(
    Int p_id, String p_display_name, String p_internal_name, Int p_category, Int p_access_on_foot, Int p_access_mounted,
    Int p_access_by_ship, Int p_access_by_flight, bool p_is_location_marker, Int p_confidence) {
    id = p_id;
    display_name = p_display_name;
    internal_name = p_internal_name;
    category = p_category;
    access_on_foot = p_access_on_foot;
    access_mounted = p_access_mounted;
    access_by_ship = p_access_by_ship;
    access_by_flight = p_access_by_flight;
    is_location_marker = p_is_location_marker;
    confidence = p_confidence;
}

static const ClassBinder<WorldTileTypes::TileInfo> binder_WorldTileTypes_TileInfo("WorldTileTypes::TileInfo", "", [](ClassInfo& c) {
    c.field("id", &WorldTileTypes::TileInfo::id);
    c.field("display_name", &WorldTileTypes::TileInfo::display_name);
    c.field("category", &WorldTileTypes::TileInfo::category);
    c.field("confidence", &WorldTileTypes::TileInfo::confidence);
});

}  // namespace ddd
