// Uebersetzt aus scripts/ui/ddd_map_name_banner.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapFont;

// Originalgetreue Namensbanner-Unterbrechung im oberen Kartenrahmen (siehe
// docs/ingame_border_analysis.md Abschnitt 0.3, live per VICE-MCP
// verifiziert waehrend einer Schatzhoehlen-Sitzung, Ebene "GEWOELBE 1").
//
// Das Original unterbricht die durchgehende obere Kante der Kartenbox mit
// zwei abgerundeten Endkappen-Zeichen ($71/$24, nur in ddd.chrm.prg
// vorhanden, siehe tools/extract_ingame_border.py) und druckt dazwischen
// den aktuellen Ortsnamen (z.B. "GEWOELBE 1"). Ausserhalb von Dungeons
// (leerer Text) bleibt die durchgehende Kante von MapBorder unveraendert
// sichtbar -- dieser Knoten zeichnet dann nichts.
class DddMapNameBanner : public Node2D {
    DDD_CLASS(DddMapNameBanner, Node2D)
public:
    inline static const String BORDER_ATLAS_PATH = "res://assets/ui/border/ddd_border_tiles.png"_s;
    inline static const String BORDER_JSON_PATH = "res://assets/ui/border/ddd_border_tiles.json"_s;
    // Live-verifizierte Bildschirmspalte der linken Endkappe des OBEREN
    // Banners (siehe Klassendoku) -- Kartenbox beginnt bei Spalte 0,
    // MAP_ORIGIN.x=8 in IngameScreen entspricht Spalte 1.
    static constexpr Int ENDCAP_LEFT_SCREEN_COLUMN = 5;
    // Breite des Textfelds zwischen den beiden Endkappen (Spalten 6-17, siehe
    // Klassendoku). Original-Innenausrichtung (z.B. ein zusaetzlicher Abstand
    // vor der Ebenennummer) ist nicht bytegenau nachvollzogen -- diese
    // Implementierung zentriert den Text einfach symmetrisch im Feld (kleine,
    // dokumentierte Vereinfachung).
    static constexpr Int TEXT_FIELD_COLUMNS = 12;
    static constexpr Int CHAR_SIZE = 8;
    // Abweichung Nr. 203.2. Hier stand `Color(162/255, 144/255, 249/255)` -- der
    // aus einem JPEG-Screenshot gemittelte Wert aus
    // docs/ingame_border_analysis.md Abschnitt 4. Gemessen ist die Farbe
    // dagegen exakt: das Farb-RAM des laufenden Originals fuehrt fuer ALLE
    // Rahmenzellen UND beide Endkappen den Code $0E = 14, und der Port hat
    // dafuer eine einzige Quelle (`C64Palette`). Die Naeherung war sichtbar
    // heller und violetter als der Rahmen daneben, den `IngameScreen`
    // laengst ueber den Palettenindex zeichnet.
    //
    // Direkt ueber `C64Palette`, nicht ueber `IngameScreen.BORDER_COLOR`: der
    // Banner ist ein Kind des Bildschirms, ein Verweis zurueck waere ein Zyklus.
    // Dieselbe Zahl, dieselbe Quelle.
    static constexpr Int BORDER_COLOR_INDEX = 14;
    // Live per VICE-Farb-RAM verifiziert ($D800 ff. waehrend aktiver
    // Schatzhoehlen-Sitzung, Ebene "GEWOELBE 1"): die beiden Endkappen ($71/
    // $24) tragen Farbcode $0E (hellblau, dieselbe Farbe wie der uebrige
    // Rahmen), der Name selbst (Spalten 7-17) dagegen Farbcode $01 (weiss) --
    // dieselbe Farbe wie die uebrigen Statustexte (siehe ddd_player_status_panel.gd).
    // Korrekturauftrag (Nutzerhinweis): vorherige Fassung zeichnete den Text
    // faelschlich ebenfalls in border_color.
    static constexpr Color TEXT_COLOR = Color::WHITE;

    // Dieselbe Bannerform gibt es ein zweites Mal an der UNTEREN Kartenkante:
    // die Kompassanzeige der Dungeons (`ddd.twnm.prg`/`ddd.twnp.prg` Z. 300,
    // siehe docs/navigation_aids_sextant_and_compass.md). Sie benutzt exakt
    // dieselben beiden Endkappenzeichen -- im Original per PRINT als PETSCII
    // $B1/$24, was den Bildschirmcodes $71/$24 des oberen Banners entspricht.
    // Deshalb sind Spalte und Feldbreite hier einstellbar statt fest.
    Int endcap_left_column = ENDCAP_LEFT_SCREEN_COLUMN;
    Int text_field_columns = TEXT_FIELD_COLUMNS;
    String text;
    Color border_color;
    Ref<Texture2D> _atlas_texture;
    Dictionary _endcap_regions;
    Ref<DddBitmapFont> _font;

    DddMapNameBanner();
    void set_endcap_left_column(Int value);
    void set_text_field_columns(Int value);
    void set_text(String value);
    void set_border_color(Color value);
    void _ready() override;
    void _ensure_loaded();
    void _draw() override;
    String _center_in_field(String value, Int width);
};

}  // namespace ddd
