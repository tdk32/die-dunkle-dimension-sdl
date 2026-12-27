// Uebersetzt aus scripts/dungeon3d/dungeon_3d_view.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonCameraMotionController;
class DungeonLevelData;
class DungeonRuntimeState;

// Reine Darstellung: keine Eingabe, keine Fachlogik, kein GameState-Zugriff.
// dungeon_3d_controller.gd steuert diese Klasse ausschliesslich ueber die
// oeffentlichen Methoden unten. Erwartete Kindknoten (siehe
// scenes/dungeon3d/schatzhoehle.tscn): "GeometryRoot" (Node3D) und
// "DungeonCameraMotionController" (DungeonCameraMotionController mit
// Camera3D-Kind).
class Dungeon3DView : public Node3D {
    DDD_CLASS(Dungeon3DView, Node3D)
public:
    // ----- Kampfmonster -----

    // Vergroesserungsfaktor der Monstergrafik: 1 (native 64x64).
    //
    // KORRIGIERT nach Live-VICE-Vergleich 2026-08-06 (Burg Kroloc, SANDVIPER):
    // im Original belegt die Figur rund EIN DRITTEL der Sichtfensterbreite
    // (~70 von ~198 Pixeln). Der Dungeonblick dieses Ports ist 176 Pixel breit,
    // 64/176 = 0,36 trifft dieses Verhaeltnis fast exakt. Der zuvor
    // angenommene Faktor 2 haette knapp drei Viertel der Breite belegt --
    // deutlich zu gross.
    static constexpr Int MONSTER_SCALE = 1;
    // Originalposition der Monstergrafik im Sichtfenster -- KEINE Zentrierung.
    //
    // Abgeleitet aus der Zeichenroutine `SYS50976` ($C720, live disassembliert
    // 2026-08-06): sie legt den Zielzeiger auf Bildschirm-RAM $0610 und
    // Farb-RAM $DA10. Beides ist Offset 528 im 40x25-Raster ($0610-$0400 =
    // $DA10-$D800 = 528), also Zeichenzelle **Spalte 8 / Zeile 13** absolut;
    // von dort schreibt die Schleife 8x8 Zellen (X=8 Zeilen, Y=0..7, pro Zeile
    // +40). Die Kartenfläche beginnt bei Spalte 1 / Zeile 1
    // (docs/ingame_screen_layout_analysis.md Abschnitt 4, 176x176 ab Pixel
    // (8,8)) -- die Grafik sitzt darin also bei Zelle (7|12).
    //
    // Horizontal ist das zufällig identisch mit einer Zentrierung
    // ((176-64)/2 = 56); vertikal NICHT: das Original setzt die Figur 40 Pixel
    // (5 Zeichenzeilen) tiefer, sie steht am Boden statt in der Fenstermitte.
    // Genau das war der Fehler der vorherigen `(size - texture) * 0.5`-Fassung.
    // Live in VICE gegengeprüft (SKELETT, Gewölbe 1, Bildschirmspeicher an
    // $0610 belegt).
    static constexpr Int MONSTER_CELL_COLUMN = 7;
    static constexpr Int MONSTER_CELL_ROW = 12;
    static constexpr Int CHAR_CELL_SIZE = 8;
    // ----- Der Tod laesst die Ansicht stehen (Nr. 502) -----

    // Linke obere Ecke des Sichtfensters im Kartenbereich (Bildschirm 8|8).
    static constexpr Vector2 WINDOW_ORIGIN = Vector2(8.0, 8.0);

    Ref<DungeonCameraMotionController> camera_controller;
    Ref<Node3D> _geometry_root;
    Int _current_level_index = -1;
    // Originalgetreue 2D-Stempelansicht (siehe dungeon_stamp_renderer.gd,
    // docs/kroloc_castle_stamp_renderer_analysis.md) -- ersetzt die 3D-
    // Perspektivkamera-Darstellung fuer den Spieler vollstaendig (deckt sie
    // als undurchsichtige Ebene ab). Die 3D-Geometrie/Kamera bleiben intern
    // bestehen (Bewegungs-/Animationslogik unveraendert), sind aber nicht
    // mehr sichtbar.
    Ref<TextureRect> _stamp_view;
    // Grosses Kampfmonster (siehe docs/dungeon_combat_screen_analysis.md
    // Abschnitt 3): das Original legt die 8x8-Zeichen-Grafik UEBER den
    // Dungeonblick, es ersetzt ihn nicht -- Leerzeichenzellen bleiben
    // transparent. Wird erst beim ersten Kampf erzeugt, damit die Szene ohne
    // Kampf unveraendert bleibt.
    Ref<TextureRect> _monster_view;
    // "ES IST DUNKEL!" (siehe docs/original_3d_dungeon_map_format.md
    // Abschnitt 6): Bewegung bleibt moeglich, nur die Wanddarstellung
    // entfaellt -- hier durch Ausblenden der Geometriewurzel nachgebildet.
    // `_last_is_lit` merkt sich den Zustand fuer die naechste
    // update_stamp_view()-Neuzeichnung (Original zeichnet bei fehlendem
    // Licht ein komplett schwarzes Sichtfenster).
    bool _last_is_lit = true;
    // Farbindex des Tuerbogen-Mittelbands, vom Controller aus den Kartendaten
    // gesetzt (Original Z. 6202, siehe DungeonMapData.locked_arch_color_index).
    Int locked_arch_color_index = 0;
    // ----- Splitter-Szene der Schatzhoehle (twnm Z. 5524-5552, Nr. 241.5) -----

    // Die drei Bilder der Glasfloetenszene liegen wie die Monstergrafik UEBER
    // dem Dungeonblick: das Original schreibt sie mit `PRINT` in denselben
    // Bildschirmbereich, ohne die Sichtmaske anzuruehren (siehe
    // DungeonStampRenderer.render_shard_reveal_overlay() und die dortige
    // Herleitung der Geometrie). Die Ueberlagerung ist deshalb genauso gross
    // wie das Sichtfenster und ausserhalb der beschriebenen Zellen durchsichtig
    // -- eine eigene Flaeche und kein Neuzeichnen von `_stamp_view`, damit die
    // Animation den Blick nicht bei jedem Schritt komplett neu aufbaut.
    Ref<TextureRect> _shard_view;

    Dungeon3DView();
    void _ready() override;
    void render_level(Ref<DungeonLevelData> level);
    void update_camera(Ref<DungeonRuntimeState> state, bool is_turn_only, bool animate = true);
    bool is_camera_busy();
    void set_geometry_visible(bool is_geometry_visible);
    void update_stamp_view(Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state);
    void show_special_room_view();
    void show_exit_view(Int light_rows);
    void show_combat_monster(Int graphic_id, Int color_index);
    void hide_combat_monster();
    bool is_combat_monster_visible();
    void _ensure_monster_view();
    void show_shard_overlay(Ref<Texture2D> texture);
    void hide_shard_overlay();
    bool is_shard_overlay_visible();
    void _ensure_shard_view();
    TypedArray<Dictionary> visible_pictures();
    Dictionary _picture_of(Ref<TextureRect> rect, Vector2 at);
};

}  // namespace ddd
