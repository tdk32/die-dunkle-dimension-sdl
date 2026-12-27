// Uebersetzt aus scripts/locations/location_registry.gd
#pragma once

#include "engine/engine.h"
#include "game/core/game_state.h"

namespace ddd {

// Zentrale, datengetriebene Ortsauflösung fuer die Aussenwelt.
//
// Verantwortung: aus einer Welt-Tile-ID und der Weltkoordinate ermitteln,
// ob dort ein betretbarer Ort liegt, welche Area-ID er hat, in welche
// Szene er fuehrt und wo der lokale Spielerstart liegt. Diese Klasse
// verhindert harte Tile-Verzweigungen direkt in WorldMapView.
//
// Originalquelle: docs/location_entry_analysis.md Abschnitt 5 (Tabelle
// Ortstiles 12..19) und Abschnitt 7 (AREAS.md / KONJ-Lader). Fuer Tile 12
// (Stadt) und Tile 18 (Burg) nutzt das Original zusaetzlich zur Tile-ID
// die exakte Weltkoordinate, alle anderen Ortstiles brauchen das nicht.
//
// Area 1 (Druidenhuette) und die sieben Staedte Area 3..9 haben eine
// implementierte Zielszene.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 125): hier stand "Stadtinhalte
// jenseits von Karte, Bewegung, Kollision, Ausgang, NPC-Darstellung und den
// VORHANDENEN TRISDIC-HAENDLERN bleiben bewusst nicht implementiert". Das
// war der Stand, als Trisdic die einzige ausgebaute Stadt war. Seitdem
// sind alle zehn NPC-Rollen gebaut -- Haendler in allen sieben Staedten
// (Abweichung Nr. 112), Heiler und Wirte an acht Orten, Kraeuterfrauen an
// sechs, Trainer an fuenf, Koenig, Stadttor, Kartenspiel, Tafeln und die
// generischen Schluesselwoerter.
//
// WICHTIG -- x-3-Korrektur (siehe docs/world_coordinate_offset_investigation.md
// fuer die vollstaendige Herleitung): Die in `DDD-Quellcode.bas`
// (=ddd.twna.prg) woertlich codierten X-Literale fuer Staedte
// (Z. 410-416, z.B. "PEEK(49154)=82" fuer Trisdic) UND fuer die
// Hoehlen-Unterscheidung (Z. 396, "PEEK(49154)=34") liegen samt und
// sonders exakt 3 Felder oestlich der tatsaechlich begehbaren
// Kartenposition in `data/maps/world_map.json` (byte-genau gegen
// `ddd.mapa.prg`/`ddd.code.prg` re-verifiziert, keine Extraktions- oder
// Uebertragungsabweichung dieses Projekts). Betroffen sind X-Vergleiche
// gegen $C002-Literale; NICHT Y-Vergleiche (Burg y=116 stimmt exakt). Sehr
// wahrscheinlich ein echter, bereits im Original-Spiel vorhandener Fehler
// bei der Platzierung dieser Pruefwerte (nicht abschliessend disassembliert).
//
// KORREKTUR 2026-08-14: hier stand, die Regel betreffe "NICHT die
// getrackte Spielerposition selbst (Startposition 64,89 stimmt exakt,
// siehe FLAGS.md)". Das ist falsch und war der urspruengliche Fehler --
// 64 ist das $C002-Literal, die Kartenspalte ist 61. Die Startposition
// wurde am 2026-08-09 auf `GameStateData.NEW_GAME_START_POSITION` =
// (61,89) korrigiert (Wasserfeld im Waldsee; (64,89) ist die
// Druidenhuette, drei Felder oestlich). Die x-3-Regel gilt also fuer die
// Startposition genauso wie fuer die Ortsliterale -- siehe
// docs/new_game_start_analysis.md Abschnitt 2.
// Fuer originalgetreues SPIELVERHALTEN (der Ort muss tatsaechlich betretbar
// sein) werden hier die kartenverifizierten Koordinaten (x-3) verwendet;
// die Original-BASIC-Literale bleiben unten dokumentiert zitiert.
class LocationRegistry : public RefCounted {
    DDD_CLASS(LocationRegistry, RefCounted)
public:
    static constexpr Int TILE_DRUID_COTTAGE = 14;
    // Ortsarten der Betretensansage (`twna` Z. 401-410, byte-genau aus
    // `ddd.twna.prg` gelesen -- `$5B`=Ä, `$5C`=Ö, `$5D`=Ü). Sie stehen hier und
    // nicht in WorldMapView, weil dieselbe Fallunterscheidung wie die
    // Ortsauflösung selbst dahintersteckt: das Original leitet beides aus
    // `PEEK(2)` (Tile-ID) und der Weltkoordinate ab.
    inline static const String ENTRY_KIND_COTTAGE = "HÜTTE"_s;
    inline static const String ENTRY_KIND_CASTLE = "SCHLOSS"_s;
    inline static const String ENTRY_KIND_TEMPLE = "TEMPEL"_s;
    inline static const String ENTRY_KIND_TOWER = "TURM"_s;
    inline static const String ENTRY_KIND_CAVE = "HÖHLE"_s;
    inline static const String ENTRY_KIND_KEEP = "BURG"_s;
    inline static const String ENTRY_KIND_DRAGON_LAIR = "DRACHENHORT"_s;
    inline static const String ENTRY_KIND_SKULL_KEEP = "SCHÄDELFESTE"_s;
    inline static const String ENTRY_KIND_TOWN = "STADT"_s;
    // Tile 12 (Stadt) unterscheidet im Original ueber die exakte
    // Weltkoordinate zwischen sieben Staedten (docs/location_entry_analysis.md
    // Abschnitt 5, docs/world_coordinate_offset_investigation.md). Trisdic
    // (Merchant-Stufe 3, siehe docs/merchant_system_analysis.md) ist die
    // Alle sieben Staedte nutzen die gemeinsame CityMap-Architektur.
    //
    // Original-BASIC-Literale (DDD-Quellcode.bas Z. 410-416, unveraendert
    // zitiert, byte-genau erneut aus ddd.twna.prg detokenisiert) versus die
    // tatsaechlich begehbare Position in data/maps/world_map.json (byte-genau
    // aus ddd.mapa.prg/ddd.code.prg re-verifiziert) -- x-3 bei allen sieben,
    // y unveraendert:
    //
    // | Stadt      | Original-Literal (x,y) | world_map.json (x,y) |
    // |------------|-------------------------|------------------------|
    // | Trisdic    | 82,49                   | 79,49                  |
    // | Worthal    | 48,36                   | 45,36                  |
    // | Gaht       | 25,46                   | 22,46                  |
    // | Ackbah     | 31,113                  | 28,113                 |
    // | Madraskan  | 104,58                  | 101,58                 |
    // | Muspel     | 108,25                  | 105,25                 |
    // | Mubrak     | 12,61                   | 9,61                    |
    //
    // Hier werden die kartenverifizierten (rechten) Koordinaten verwendet,
    // siehe Klassendoku oben fuer die Begruendung.
    static constexpr Vector2i TRISDIC_WORLD_POSITION = Vector2i(79, 49);
    inline static const String CITY_SCENE_ROOT = "res://scenes/cities"_s;
    // Die Stadtschilder aus `twna` Z. 410-416, byte-genau uebernommen. Die
    // Sternzahl ist je Stadt verschieden und fuellt NICHT durchgaengig auf 16
    // Zeichen auf -- TRISDIC, WORTHAL und DAMRASKAN sind 15 Zeichen lang, die
    // uebrigen vier 16. Abgezaehlt, nicht gerundet.
    //
    // Zwei Namen folgen der G64 (Abweichung Nr. 171): sie schreibt in
    // Z. 411/415 WORTHAL und DAMRASKAN statt THORWAL und MADRASKAN, und das
    // Handbuch nennt beide Staedte ebenso. Damit stimmen sie jetzt auch mit
    // den internen Portbezeichnern `worthal`/`damraskan` ueberein -- der
    // alte Sperrlisteneintrag "Bezeichner umbenennen" ist damit erledigt.
    // Die Schildlaenge bleibt in beiden Faellen bei 15 Zeichen.
    static const Dictionary& CITY_ENTRY_SIGNS();

    class LookupResult : public RefCounted {
        DDD_CLASS(LocationRegistry::LookupResult, RefCounted)
    public:
        bool is_location_tile = false;
        bool is_implemented = false;
        Int area_id = 0;
        String scene_path;
        Vector2i local_start_position = Vector2i::ZERO;
        String display_name;
        Int required_travel_mode = -1;
        String entry_kind;
        bool entry_kind_on_own_line = false;
        String entry_sign;

        LookupResult();
        void _init(
            bool p_is_location_tile = false, bool p_is_implemented = false, Int p_area_id = GameStateData::AREA_OVERWORLD,
            String p_scene_path = ""_s, Vector2i p_local_start_position = Vector2i::ZERO, String p_display_name = ""_s,
            Int p_required_travel_mode = -1, String p_entry_kind = ""_s, bool p_entry_kind_on_own_line = false, String p_entry_sign = ""_s);
    };

    static Ref<LocationRegistry::LookupResult> lookup(Int tile_id, Vector2i world_position);
    static Ref<LocationRegistry::LookupResult> _lookup_town(Vector2i world_position);
};

}  // namespace ddd
