#include "game/locations/location_registry.h"

namespace ddd {

// Ergebnis einer Ortsabfrage.
// -1 = kein Override, WorldMapView verlangt weiterhin generisch
// TravelMode.FOOT (Bestandsverhalten fuer alle Orte ausser dem
// Drachenhort). Siehe docs/dragon_lair_world_access_and_flight_analysis.md
// Abschnitt 5.
// Die Ortsart, die `twna` Z. 391-416 hinter "BETRETE " druckt -- NICHT
// der Eigenname. Das Original nennt beim Betreten nur die Gattung
// (HÜTTE/SCHLOSS/TEMPEL/TURM/HÖHLE/BURG/DRACHENHORT/SCHÄDELFESTE/STADT);
// der Eigenname erscheint ausschliesslich bei Staedten, und zwar als
// Schild in `entry_sign`. Siehe docs/location_entry_analysis.md
// Abschnitt 5.1.
// Z. 408/409 stellen der Ortsart ein `SYS5681` voran, alle uebrigen
// nicht: "BETRETE DRACHENHORT" (19 Zeichen) und "BETRETE SCHÄDELFESTE"
// (20) passen nicht in die 15 Zeichen einer Zeile mit Cursor-Dreieck,
// "BETRETE SCHLOSS" (15) passt exakt.
// Das Stadtschild aus Z. 410-416, woertlich samt Sternzahl (die ist je
// Stadt verschieden und fuellt NICHT durchgaengig auf 16 Zeichen auf).
// Leer fuer jeden Ort ausser den sieben Staedten.

// Liefert das Ortsauflösungsergebnis fuer eine Welt-Tile-ID an einer
// Weltkoordinate. Nicht als static var gecacht (siehe die bekannte
// Registry-Cache-Falle in world_tile_types.gd) -- die Tabelle wird bei
// jedem Aufruf frisch aufgebaut.
Ref<LocationRegistry::LookupResult> LocationRegistry::lookup(Int tile_id, Vector2i world_position) {
    switch (tile_id) {
        case TILE_DRUID_COTTAGE: {
            return make<LocationRegistry::LookupResult>(
                true, true, GameStateData::AREA_DRUID_COTTAGE, "res://scenes/locations/druid_cottage.tscn"_s, Vector2i(5, 9),
                "Druidenhütte"_s, -1, ENTRY_KIND_COTTAGE);
        }
        case 13: {
            // Schloss, keine Koordinatenunterscheidung noetig.
            return make<LocationRegistry::LookupResult>(
                true, true, 2, "res://scenes/cities/castle.tscn"_s, Vector2i(17, 36), "Schloss"_s, -1, ENTRY_KIND_CASTLE);
        }
        case 12: {
            return _lookup_town(world_position);
        }
        case 16: {
            // Tempel des Weissen Zirkels -- einzige Kachel 16 auf der Weltkarte
            // (docs/magic_orders_and_spell_learning_analysis.md Abschnitt 2),
            // keine Koordinaten-Disambiguierung noetig (anders als Stadt/Hoehle),
            // daher auch keine x-3-Korrektur (siehe Klassendoku).
            return make<LocationRegistry::LookupResult>(
                true, true, 10, "res://scenes/magic_orders/white_circle_temple.tscn"_s, Vector2i(17, 36), "Tempel des Weissen Zirkels"_s,
                -1, ENTRY_KIND_TEMPLE);
        }
        case 15: {
            // Turm des Schwarzen Zirkels -- einzige Kachel 15 auf der Weltkarte,
            // analog zu Kachel 16 oben.
            // Die area_id 11 ist das Original-POKE (twna Z. 405 POKE2,11); der
            // Nachlader ddd.konj.prg Z. 40 bildet sie ueber A$=CHR$(N+65) auf
            // DDD.TWNL ab, und twnl Z. 863/864 nennt sich selbst "ZAUBERER DES
            // SCHWARZEN ZIRKELS" -- damit ist "black" belegt und nicht geraten
            // (docs/world_tile_catalog.md Abschnitt "15", 2026-08-14).
            return make<LocationRegistry::LookupResult>(
                true, true, 11, "res://scenes/magic_orders/black_circle_tower.tscn"_s, Vector2i(17, 36), "Turm des Schwarzen Zirkels"_s, -1,
                ENTRY_KIND_TOWER);
        }
        case 19: {
            // Original-Literal ist PEEK(49154)=34 (DDD-Quellcode.bas Z. 396);
            // die tatsaechlich begehbare Hoehlen-Position in world_map.json
            // liegt bei x=31 (dieselbe x-3-Abweichung wie bei den Staedten,
            // siehe Klassendoku und docs/world_coordinate_offset_investigation.md).
            // Keine der beiden world_map.json-Hoehlen (31,137)/(130,99) hat
            // x=34 -- mit der Korrektur matcht (31,137) eindeutig.
            // Area 12 = Schatzhoehle (Ego-3D-Dungeon, Stufe 16, siehe
            // docs/first_3d_dungeon_selection.md/docs/dungeon3d_architecture.md).
            // Die zweite Hoehlen-Kachel (Area 13) bleibt unimplementiert (kein
            // Original-Ego-3D-Dungeon dort belegt).
            if (world_position.x == 31) {
                return make<LocationRegistry::LookupResult>(
                    true, true, GameStateData::AREA_SCHATZHOEHLE, "res://scenes/dungeon3d/schatzhoehle.tscn"_s, Vector2i(2, 3),
                    "Schatzhöhle"_s, -1, ENTRY_KIND_CAVE);
            }
            // Zweite Tile-19-Hoehle (Area 13/N "Dragon lair" laut AREAS.md) --
            // Drachenhort, Weltkoordinate (130,99) verifiziert (siehe
            // docs/dragon_lair_world_access_and_flight_analysis.md Abschnitt 4),
            // Gebirge der Wueste Oed im Osten -- Original ddd.twnc.prg
            // Zeile 1150-1151: "IN DEN BERGEN DER WUESTE 'OED' IM OSTEN
            // HAUST EIN FURCHTBARER LINDWURM."
            //
            // KORREKTUR 2026-08-07: Hier stand `required_travel_mode = FLIGHT`.
            // Das Original kennt keine solche Bedingung -- Z. 408
            // ("DRACHENHORT") prueft keinen Transportmodus, und Z. 389
            // (`J=PEEK(49157):IFJ>1GOTO417`) laesst einen Ortszugang mit einem
            // anderen Modus als "zu Fuss" gar nicht erst zu: wer fliegt,
            // steigt mit `B` ab. Der Flug ist die Bedingung, die KACHEL zu
            // ERREICHEN, nicht sie zu betreten -- der Ablauf im Original ist
            // hinfliegen, `B` (absteigen), `B` (betreten), live reproduziert
            // (siehe docs/ship_boarding_implementation.md Abschnitt 5).
            return make<LocationRegistry::LookupResult>(
                true, true, GameStateData::AREA_DRAGON_LAIR, "res://scenes/dragon_lair/dragon_lair.tscn"_s, Vector2i::ZERO, "Drachenhort"_s,
                -1, ENTRY_KIND_DRAGON_LAIR, true);
        }
        case 18: {
            if (world_position.y == 116) {
                // Burg Kroloc (Area 15/P), Weltkoordinate (85,116) -- siehe
                // docs/kroloc_castle_original_inventory.md Abschnitt 1/2.
                // Keine Zugangspruefung im Original (Abschnitt 6): jederzeit
                // betretbar, sobald die Kachel erreicht ist. local_start_position
                // folgt der Schatzhoehlen-Konvention (Vector2i(col,row) der
                // Dungeon-Startzelle) -- der eigentliche Dungeon-Startzustand
                // kommt aus data/dungeons/kroloc_castle.json, nicht von hier.
                return make<LocationRegistry::LookupResult>(
                    true, true, GameStateData::AREA_KROLOC_CASTLE, "res://scenes/dungeon3d/kroloc_castle.tscn"_s, Vector2i(8, 11), "Burg"_s,
                    -1, ENTRY_KIND_KEEP);
            }
            // Burg Fulgar (Area 14/O), Weltkoordinate (108,14) -- die zweite
            // und letzte Kachel 18 der Weltkarte (kartenverifiziert gegen
            // data/maps/world_map.json, nur (108,14) und (85,116)). Anders
            // als bei Stadt/Hoehle braucht es hier keine x-3-Korrektur, weil
            // das Original nicht ueber X, sondern ueber y=116 unterscheidet.
            // Startposition X=17/Y=36 aus ddd.twno.prg Z. 25, Displayname
            // aus dem Bannertext der Karte (siehe
            // docs/fire_castle_analysis.md).
            return make<LocationRegistry::LookupResult>(
                true, true, GameStateData::AREA_FIRE_CASTLE, "res://scenes/locations/fire_castle.tscn"_s, Vector2i(17, 36), "Burg Fulgar"_s,
                -1, ENTRY_KIND_KEEP);
        }
        case 17: {
            // Schaedelfeste (Area 16, Endgebiet) -- einzige Kachel 17 auf der
            // Weltkarte, bei (118|138). `reverse-engineering-dschwen/TILES.md`
            // Z. 11 nennt sie woertlich "skull keep (schaedelfeste)"; der
            // fruehere Displayname "Hafen" war falsch. Wie bei den Magierorden
            // keine Koordinaten-Disambiguierung und damit keine x-3-Korrektur
            // noetig (siehe Klassendoku). Startposition (17|36) aus
            // ddd.twnq.prg Z. 25, siehe docs/skull_keep_analysis.md.
            return make<LocationRegistry::LookupResult>(
                true, true, 16, "res://scenes/locations/skull_keep.tscn"_s, Vector2i(17, 36), "Schädelfeste"_s, -1, ENTRY_KIND_SKULL_KEEP,
                true);
        }
    }
    return make<LocationRegistry::LookupResult>();
}

const Dictionary& LocationRegistry::CITY_ENTRY_SIGNS() {
    static const Dictionary value = dict(
        {{Vector2i(79, 49), "*** TRISDIC ***"_s},
         {Vector2i(45, 36), "*** WORTHAL ***"_s},
         {Vector2i(22, 46), "****  GAHT  ****"_s},
         {Vector2i(28, 113), "***  ACKBAH  ***"_s},
         {Vector2i(9, 61), "***  MUBRAK  ***"_s},
         {Vector2i(101, 58), "** DAMRASKAN **"_s},
         {Vector2i(105, 25), "***  MUSPEL  ***"_s}});
    return value;
}

Ref<LocationRegistry::LookupResult> LocationRegistry::_lookup_town(Vector2i world_position) {
    if (world_position == TRISDIC_WORLD_POSITION) {
        return make<LocationRegistry::LookupResult>(
            true, true, GameStateData::AREA_TRISDIC, "%s/trisdic.tscn"_s % CITY_SCENE_ROOT, Vector2i(17, 36), "Trisdic"_s, -1,
            ENTRY_KIND_TOWN, false, CITY_ENTRY_SIGNS()[TRISDIC_WORLD_POSITION].to<String>());
    }
    Dictionary towns = dict(
        {{Vector2i(45, 36), array({4, "Worthal"_s, "worthal"_s, Vector2i(17, 36)})},
         {Vector2i(22, 46), array({5, "Gaht"_s, "gaht"_s, Vector2i(17, 36)})},
         {Vector2i(28, 113), array({6, "Ackbah"_s, "ackbah"_s, Vector2i(16, 36)})},
         {Vector2i(101, 58), array({7, "Damraskan"_s, "damraskan"_s, Vector2i(17, 36)})},
         {Vector2i(105, 25), array({8, "Muspel"_s, "muspel"_s, Vector2i(17, 36)})},
         {Vector2i(9, 61), array({9, "Mubrak"_s, "mubrak"_s, Vector2i(16, 36)})}});
    if (towns.has(world_position)) {
        Array entry = towns[world_position].to<Array>();
        return make<LocationRegistry::LookupResult>(
            true, true, entry[0].to<Int>(), "%s/%s.tscn"_s % array({CITY_SCENE_ROOT, entry[2]}), entry[3].to<Vector2i>(),
            entry[1].to<String>(), -1, ENTRY_KIND_TOWN, false, CITY_ENTRY_SIGNS().get(world_position, ""_s).to<String>());
    }
    // Z. 410 druckt "BETRETE STADT" schon VOR der Koordinatenpruefung --
    // eine Kachel 12 ohne bekannte Koordinate gibt es im Original nicht
    // (dort faellt der Ablauf durch Z. 416 hindurch in die Absteigezeile),
    // deshalb bleibt hier nur die Ortsart ohne Schild.
    return make<LocationRegistry::LookupResult>(
        true, false, GameStateData::AREA_OVERWORLD, ""_s, Vector2i::ZERO, "Stadt"_s, -1, ENTRY_KIND_TOWN);
}

static const ClassBinder<LocationRegistry> binder_LocationRegistry(
    "LocationRegistry", "res://scripts/locations/location_registry.gd", [](ClassInfo&) {

    });

LocationRegistry::LookupResult::LookupResult() {
    area_id = GameStateData::AREA_OVERWORLD;
}

void LocationRegistry::LookupResult::_init(
    bool p_is_location_tile, bool p_is_implemented, Int p_area_id, String p_scene_path, Vector2i p_local_start_position,
    String p_display_name, Int p_required_travel_mode, String p_entry_kind, bool p_entry_kind_on_own_line, String p_entry_sign) {
    is_location_tile = p_is_location_tile;
    is_implemented = p_is_implemented;
    area_id = p_area_id;
    scene_path = p_scene_path;
    local_start_position = p_local_start_position;
    display_name = p_display_name;
    required_travel_mode = p_required_travel_mode;
    entry_kind = p_entry_kind;
    entry_kind_on_own_line = p_entry_kind_on_own_line;
    entry_sign = p_entry_sign;
}

static const ClassBinder<LocationRegistry::LookupResult> binder_LocationRegistry_LookupResult(
    "LocationRegistry::LookupResult", "", [](ClassInfo& c) {
        c.field("area_id", &LocationRegistry::LookupResult::area_id);
        c.field("scene_path", &LocationRegistry::LookupResult::scene_path);
        c.field("display_name", &LocationRegistry::LookupResult::display_name);
    });

}  // namespace ddd
