// Uebersetzt aus scripts/map/world_tile_types.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zentrale, typisierte Definition aller sichtbaren Weltkarten-Tile-Werte
// (0..19) aus data/maps/world_map.json. Einzige Quelle der Wahrheit fuer
// Bedeutung, Kategorie, Bewegungszugang und Sicherheitsgrad dieser Werte.
//
// Datenbasis ausschliesslich docs/world_tile_catalog.md, Abschnitt 2/3.
//
// KORREKTUR 2026-08-14 -- Kachel 4/5 waren vertauscht: Kachel 4 ist
// **Buschland**, Kachel 5 ist **Wald**, nicht umgekehrt. Der Katalog hatte
// es andersherum, gestuetzt auf eine Farbmessung, die in Wahrheit die
// Pixeldichte gemessen hat (Durchschnitt ueber die ganze 16x16-Kachel
// einschliesslich schwarzem Hintergrund: 64/256 x Hellgruen ergibt die dort
// notierten (39|53|33), 136/256 x Gruen die (47|75|36) -- die Reihenfolge
// kippt allein durch die Bedeckung, nicht durch die Farbe). Fuenf
// unabhaengige Belege, alle statisch aus den Originaldateien:
//
//  1. Handbuch 3.1 nennt die Farben ausdruecklich: Buschland "hellgruene",
//     Wald "grosse, dunkelgruene Punkte". (Das Katalogzitat hatte genau
//     diesen Satz beim Buschland ausgelassen.)
//  2. Farbtabelle `$C800` in `ddd.code.prg`: Kachel 4 -> Farbe 13
//     (Hellgruen), Kachel 5 -> Farbe 5 (Gruen).
//  3. Zeichengrafik in `ddd.chra.prg`: Kachel 4 sind kleine Kreuze
//     (64 von 256 Pixeln), Kachel 5 grosse, dichte Klumpen (136 von 256).
//  4. Die Sichtroutine `$1182` blockiert die Werte 20, 5 und 9. Handbuch
//     3.1: Wald hat ein "fast undurchdringliches Blaetterdach", Buschland
//     ist "noch licht genug, so dass man weit hindurchsehen kann".
//  5. Die Kampfgelaendevorlagen des Originals (Z. 476/478) setzen auf
//     L=5 zwanzig Baeume, auf L=4 genau einen.
//
// Praktische Folge: **keine**. Jede Verhaltensregel im Port stand schon
// vorher auf der belegten Kachel-ID (Galoppsperre 5, Landeverbot 5,
// Katapultblockade 5, Sichtblocker [20,5,9], Waldschrate auf 5); falsch
// waren ausschliesslich die beiden Etiketten. Die Kollisionsroutine `$12DA`
// sperrt weder 4 noch 5 -- die Vertauschung war nie eine Begehbarkeitsfrage.
// Bewegungsregeln werden dreistufig (Access.UNKNOWN/ALLOWED/BLOCKED) statt
// als bool modelliert, weil "nachweislich verboten" und "durch die Quellen
// nicht geklaert" fachlich zwei verschiedene Zustaende sind. Eine Katalog-
// Tabellenzelle wurde nur dann ALLOWED oder BLOCKED, wenn sie im Katalog ein
// klares "ja"/"nein" ohne Unsicherheitsvermerk (z. B. "ungeklaert",
// "wahrscheinlich", "evtl.") trug; sonst UNKNOWN. Details je Eintrag
// stehen als Kommentare in _build_registry().
//
// STAND 2026-08-14: die Registry enthaelt **kein einziges UNKNOWN mehr** --
// alle 20 Werte sind in allen vier Fortbewegungsarten entschieden und alle
// 20 auf Confidence.CONFIRMED. Der Access-Zustand bleibt trotzdem
// dreistufig: er ist die ehrliche Modellierung, nicht ein Restposten.
// test_registry_has_no_unknown_access_left() haelt den Stand fest.
//
// Grundlage der letzten Aufloesungen ist die Kollisionsroutine `$12DA`
// (`ddd.asmb.prg`, Ladeadresse $0FD0, Rohbytes gegengelesen statt dem
// dschwen-Disassemblat vertraut):
//
//     $12EC  LDA $60 : CMP #$1C : BPL blockiert      ; Zielkachel >= 28
//     $12F2  LDA $C005 : CMP #$04 : BEQ schiffszweig ; Modus 4 = Schiff
//     $12F9  LDA $60 : CMP #$09 : BEQ blockiert      ; Gebirge
//     $12FF  LDA $60 : CMP #$03 : BMI blockiert      ; Wasser 0/1/2
//     $1305  RTS                                     ; frei
//     $1306  LDA $60 : CMP #$02 : BPL blockiert      ; Schiff: nur 0 und 1
//
// Daraus folgen unmittelbar drei Dinge, die der Katalog offen gelassen
// hatte: (a) Fuss, Pferd, Einhorn und die gelandete Feuerechse teilen sich
// denselben Zweig -- eine Kachel ist nie "zu Fuss ja, beritten nein";
// (b) ein Schiff kann ausser Wasser 0/1 nichts betreten, auch keine
// Hafenstadt; (c) Kachel 9 ist die einzige gesondert gesperrte Landkachel.
//
// Die Werte >= 28 sind keine Kartenkacheln, sondern Marker, die erst nach
// dem Entpacken in den Sichtfensterpuffer gezeichnet werden: 28-31 sind
// abgestellte **Fahrzeuge** ($1740 `LDA $60 : ADC #$1B : STA $0334,X`),
// ab 32 stehen Gegner (`32 + Index`). Beide erzeugen beim Hineinlaufen
// "BLOCKIERT!" auf sonst begehbarem Terrain; fuer die Fahrzeuge haelt
// twna Z. 35-38 einen eigenen Aufsteigepfad bereit, der $12DA umgeht.
//
// Bewusst KEIN static-var-Caching der Registry: In dieser Editor-/MCP-
// Testumgebung wurde beobachtet, dass ein einmal in einer static var
// zwischengespeichertes TileInfo-Objekt bei einem spaeteren Zugriff aus
// einer anderen Methode einzelne int-Felder als null zurückgibt, obwohl
// Konstruktion und direkte Rueckgabe innerhalb derselben Funktion
// einwandfrei funktionieren (reproduziert mit einer minimalen Testklasse,
// unabhaengig von Array-Literalen, Wrapper-Funktionen oder Argumentzahl).
// Die Registry wird deshalb bei jedem Aufruf frisch aufgebaut. Das sind 20
// kleine RefCounted-Objekte pro Aufruf -- fuer eine Metadaten-Abfrage ohne
// Hot-Path-Charakter vernachlaessigbar, aber robust in jedem Kontext.
class WorldTileTypes : public RefCounted {
    DDD_CLASS(WorldTileTypes, RefCounted)
public:
    struct Id {
        static constexpr Int TERRAIN_WATER_DEEP = 0;
        static constexpr Int TERRAIN_WATER_SHALLOW = 1;
        static constexpr Int TERRAIN_WATER_SHOAL = 2;
        static constexpr Int TERRAIN_GRASSLAND = 3;
        static constexpr Int TERRAIN_BUSHLAND = 4;
        static constexpr Int TERRAIN_FOREST = 5;
        static constexpr Int TERRAIN_SWAMP = 6;
        static constexpr Int TERRAIN_DESERT = 7;
        static constexpr Int TERRAIN_HILLS = 8;
        static constexpr Int TERRAIN_MOUNTAIN = 9;
        static constexpr Int TERRAIN_LAVA = 10;
        static constexpr Int TERRAIN_BRIDGE = 11;
        static constexpr Int LOCATION_TOWN = 12;
        static constexpr Int LOCATION_CASTLE = 13;
        static constexpr Int LOCATION_DRUID_HUT = 14;
        static constexpr Int LOCATION_TOWER = 15;
        static constexpr Int LOCATION_TEMPLE = 16;
        static constexpr Int LOCATION_SKULL_KEEP = 17;
        static constexpr Int LOCATION_KEEP = 18;
        static constexpr Int LOCATION_CAVE = 19;
        static const Dictionary& dictionary();
    };
    struct Category {
        static constexpr Int WATER = 0;
        static constexpr Int TERRAIN = 1;
        static constexpr Int HAZARD = 2;
        static constexpr Int CROSSING = 3;
        static constexpr Int LOCATION = 4;
    };
    struct Confidence {
        static constexpr Int CONFIRMED = 0;
        static constexpr Int PROBABLE = 1;
        static constexpr Int UNRESOLVED = 2;
    };
    // UNKNOWN ist ausdruecklich kein Synonym fuer BLOCKED: UNKNOWN heisst "durch
    // docs/world_tile_catalog.md nicht belegt", BLOCKED heisst "durch den
    // Katalog nachweislich nicht moeglich". Wer eine binaere Entscheidung
    // braucht, muss UNKNOWN bewusst selbst behandeln (z. B. konservativ wie
    // BLOCKED) -- diese Klasse trifft diese Entscheidung nicht stellvertretend.
    struct Access {
        static constexpr Int UNKNOWN = 0;
        static constexpr Int ALLOWED = 1;
        static constexpr Int BLOCKED = 2;
    };
    // Fortbewegungsarten, fuer die je Tile-ID ein eigener Access-Zustand existiert.
    struct TravelMode {
        static constexpr Int FOOT = 0;
        static constexpr Int MOUNTED = 1;
        static constexpr Int SHIP = 2;
        static constexpr Int FLIGHT = 3;
    };
    static constexpr Int TILE_COUNT = 20;

    class TileInfo : public RefCounted {
        DDD_CLASS(WorldTileTypes::TileInfo, RefCounted)
    public:
        Int id = 0;
        String display_name;
        String internal_name;
        Int category = 0;
        Int access_on_foot = 0;
        Int access_mounted = 0;
        Int access_by_ship = 0;
        Int access_by_flight = 0;
        bool is_location_marker = false;
        Int confidence = 0;

        void _init(
            Int p_id, String p_display_name, String p_internal_name, Int p_category, Int p_access_on_foot, Int p_access_mounted,
            Int p_access_by_ship, Int p_access_by_flight, bool p_is_location_marker, Int p_confidence);
    };

    static Ref<WorldTileTypes::TileInfo> _make(
        Int p_id, String p_display_name, String p_internal_name, Int p_category, Int p_access_on_foot, Int p_access_mounted,
        Int p_access_by_ship, Int p_access_by_flight, bool p_is_location_marker, Int p_confidence);
    static Dictionary _build_registry();
    static Ref<WorldTileTypes::TileInfo> _build_fallback();
    static bool is_valid_id(Int tile_id);
    static TypedArray<Int> get_all_ids();
    static Ref<WorldTileTypes::TileInfo> get_info(Int tile_id);
    static Int _access_for(Ref<WorldTileTypes::TileInfo> info, Int travel_mode);
    static bool is_access_allowed(Int tile_id, Int travel_mode);
    static bool is_access_blocked(Int tile_id, Int travel_mode);
    static bool is_access_known(Int tile_id, Int travel_mode);
    static String access_to_string(Int access);
    static String category_to_string(Int category);
    static String confidence_to_string(Int confidence);
};

}  // namespace ddd
