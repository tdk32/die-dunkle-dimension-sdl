// Uebersetzt aus scripts/dragon_lair/dragon_lair_scene_view.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngameScreen;

// Visuelle Kampfszene fuer den Drachenhort -- ersetzt die reine
// IngameScreen-Textmeldung durch die tatsaechliche Originalgrafik.
// Hintergrund/Marker sind pixelgenau aus VICE-Live-Screenshots
// zugeschnitten, die Feueratem-Flammen-Sprites direkt aus den rohen
// Original-Bitmapdaten (`ddd.mapn.prg`) gerendert (siehe
// docs/vice_dragon_lair_visual_validation.md,
// docs/dragon_lair_map_and_graphics_reverse_engineering.md Abschnitt 3
// und tools/build_dragon_lair_scene_assets.py) -- kein neu gezeichnetes
// Bild, kein Partikelsystem, kein Shader.
//
// Layout folgt derselben Kartenbox wie jeder andere Ort
// (IngameScreen.MAP_ORIGIN=(8,8), MAP_SIZE=(176,176)): dieser Node wird
// als Kind von IngameScreen.get_game_viewport_container() eingehaengt,
// dessen Ursprung selbst bei (0,0) liegt (siehe world_map_view.gd/
// druid_cottage_controller.gd fuer dasselbe Muster), daher die manuelle
// Positionierung aller Kindknoten um VIEWPORT_ORIGIN.
class DragonLairSceneView : public Node2D {
    DDD_CLASS(DragonLairSceneView, Node2D)
public:
    static constexpr Vector2 VIEWPORT_ORIGIN = Vector2(8.0, 8.0);
    static constexpr Vector2 VIEWPORT_SIZE = Vector2(176.0, 176.0);
    static constexpr Vector2 MARKER_SIZE = Vector2(16.0, 16.0);
    // Kopf-Markerpositionen (Halsansatz), viewport-lokal. Per Pixel-Diff
    // zwischen dragon_lair_scene_idle.png und dragon_lair_scene_revisit.png
    // ermittelt (siehe tools/build_dragon_lair_scene_assets.py) -- die
    // Original-Trefferzeichen-Fundstelle (Zeile 17-18/Spalte 9-10, siehe
    // VICE-Dokument Abschnitt 3.7) entspricht exakt der mittleren Position.
    static const TypedArray<Vector2>& HEAD_MARKER_LOCAL_POSITION();
    inline static const String ASSET_DIR = "res://assets/locations/dragon_lair/"_s;
    static const String& TEXTURE_IDLE();
    static const String& TEXTURE_REVISIT();
    static const String& MARKER_SWING();
    static const String& MARKER_HIT();
    static const String& MARKER_PARRY();
    static const TypedArray<String>& MARKER_SEVERED();
    static const String& PLAYER_TOKEN_TEXTURE();
    static constexpr Vector2 PLAYER_TOKEN_SIZE = Vector2(16.0, 16.0);
    // Feueratem-Flammen, eine je Kopf, an der Halsbasis. Original-Fund
    // (Nutzerkorrektur 2026-08-02, siehe `ddd.mapn.prg` per
    // docs/dragon_lair_map_and_graphics_reverse_engineering.md Abschnitt 3):
    // `ddd.mapn.prg` ist selbst das Flammen-Sprite -- 3 fast identische
    // 24x21-Tropfenform-Frames (`SYS6336`=Basis, `SYS6348`=Frame1,
    // `SYS6360`=Frame2), pixelgenau direkt aus den Original-Bitmapdaten
    // gerendert (tools/build_dragon_lair_scene_assets.py), Farbe Gelb erst
    // beim Rendern zugewiesen (Original ist 1 Bit/Pixel, Farbe kommt aus
    // Color-RAM/Sprite-Farbregister). Die Flamme ist NICHT die ganze Zeit
    // gleich lang -- Sprite-Y-Expand ($D017) ist nur waehrend des mittleren
    // Farbwechsel-Abschnitts (Rot/Hellrot/Rot) aktiv, davor/danach zeigt
    // dieselbe Sprite-Position nur die einfache Hoehe (siehe
    // play_flame_breath_effect()-Klassendoku). Zusaetzlich zyklt das Original
    // innerhalb JEDER Phase durch alle 3 Frames (Frame1->Frame0->Frame2->
    // Frame0, siehe GOSUB2300/2310 Z. 2300/2310) -- das erzeugt das
    // "Wobbeln" der Flamme, unabhaengig von der Y-Expand-Laenge.
    static const TypedArray<Vector2>& FLAME_ANCHOR_POSITION();
    static constexpr Vector2 FLAME_FRAME_SIZE = Vector2(24.0, 21.0);
    static constexpr Vector2 FLAME_FRAME_SIZE_EXPANDED = Vector2(24.0, 42.0);
    static const TypedArray<String>& FLAME_FRAME_TEXTURES();
    // Original Zeile 2028-2032: fuenf gleich gebaute GOSUB2300 (1x kurz, 3x
    // lang mit Rot/Hellrot/Rot, 1x kurz). Am laufenden `twnn` dreimal abgetastet
    // (Abweichung Nr. 402): zusammen 1,64 s, je Phase 0,32 s. Bis dahin standen
    // hier 0,5 s nach Augenmass. Jede Phase zyklt durch 4 Wobble-Teilschritte
    // (Frame1/Frame0/Frame2/Frame0).
    static constexpr double FLAME_PHASE_SECONDS = 0.32;
    static constexpr double FLAME_SECONDS = 5.0 * FLAME_PHASE_SECONDS;
    static const TypedArray<Int>& FLAME_WOBBLE_FRAME_SEQUENCE();
    // Koordinatenformel Spielfigur (siehe tools/build_dragon_lair_scene_assets.py
    // PLAYER_ICON_BOX-Kommentar fuer die Herleitung): DragonLairEncounterState.column/
    // row sind dieselben 16px-Zellkoordinaten wie HEAD_MARKER_LOCAL_POSITION
    // (Kopfmarker column*16 stimmt exakt mit den bekannten Kopfspalten 2/4/6 ->
    // 32/64/96 ueberein). Default-Ruheposition (column=5, row=RETREAT_ROW=10)
    // ergibt (80,160) -- exakt die Position, an der die eingebrannte Ruhefigur
    // im Originalscreenshot sass (jetzt freigekratzt, siehe Buildskript).
    static constexpr Int PLAYER_CELL_PIXELS = 16;
    // Original-Farbfolge des Feueratems (Z. 2028-2032).
    static const Color& FLAME_COLOR_RED();
    static const Color& FLAME_COLOR_LIGHTRED();
    static const Color& FLAME_COLOR_CALM();
    // Die Standzeiten der Angriffszeichen, am laufenden `twnn` abgetastet
    // (Abweichung Nr. 402). Das weisse Zeichen (Z. 312) steht waehrend des
    // Hiebklangs, danach:
    //   Parade  (Z. 326, violett)             0,17 s
    //   Treffer (Z. 330, hellrot)             0,23 s
    //   Abschlag (Z. 350/352, rot)            0,44 s, dann der Stumpf
    static constexpr double PARRY_MARKER_SECONDS = 0.17;
    static constexpr double HIT_MARKER_SECONDS = 0.23;
    static constexpr double SEVERED_MARKER_SECONDS = 0.44;
    // Z. 350 druckt dasselbe Zeichen wie Z. 330, nur rot (`{1C}`) statt hellrot.
    static constexpr Color SEVERED_MARKER_MODULATE = Color(104.0 / 154.0, 55.0 / 103.0, 43.0 / 89.0);
    inline static const String RESCUE_FRAMES_PATH = "res://data/dungeons/dragon_lair_rescue_frames.json"_s;

    Dictionary _rescue_frames;
    Ref<TextureRect> _background_rect;
    TypedArray<Ref<TextureRect>> _marker_rects;
    Ref<TextureRect> _attack_marker;
    Int _marker_run = 0;
    TypedArray<bool> _severed;
    Ref<TextureRect> _player_token;
    TypedArray<Ref<TextureRect>> _flame_rects;

    DragonLairSceneView();
    void _ready() override;
    void _build_nodes();
    void update_player_position(Int column, Int row);
    void refresh_from_heads(Array heads);
    Task<void> play_attack_markers(Int column, Int row, Array phases, Array heads);
    Task<void> play_flame_breath_effect(Ref<IngameScreen> ingame_screen, Array heads);
    Task<bool> _play_wobble_phase(TypedArray<bool> alive, Vector2 size);
    void _show_flames(TypedArray<bool> alive, Vector2 size);
    void _set_flame_frame(TypedArray<bool> alive, Int frame_index, Vector2 size);
    void _set_flame_size(TypedArray<bool> alive, Vector2 size);
    void _hide_all_flames();
    Task<bool> _wait(double seconds);
    void show_rescue_frame(String block, Int index);
    void remove_player();
    void lay_player_down();
    TypedArray<Dictionary> visible_pictures();
    void show_defeated_scene();
};

}  // namespace ddd
