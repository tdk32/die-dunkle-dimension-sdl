// Uebersetzt aus scripts/dungeon3d/dungeon_monster_graphics.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zugriff auf die grossen Dungeon-Monstergrafiken (siehe
// tools/extract_dungeon_monsters.py, docs/dungeon_combat_screen_analysis.md
// Abschnitt 3). Reine Lade-/Nachschlageklasse: liefert Atlas-Ausschnitt und
// Farbe, zeichnet selbst nichts.
//
// Diese Grafiken haben mit dem 16x16-Kampfakteursatlas (CombatActorCatalog)
// NICHTS zu tun: der pseudo-3D-Dungeon zeigt genau EIN Monster, gross
// (8x8 Zeichen = 64x64 Pixel) und mit transparentem Hintergrund, damit der
// Dungeonblick dahinter sichtbar bleibt. Es gibt dort kein Taktikraster.
//
// Farbgebung: der Atlas ist WEISS gerendert, die Monsterfarbe kommt aus
// `dungeon_monster_stats.json` (`color_index`) und wird per `modulate`
// gesetzt -- 32 Monster teilen sich 26 Grafiken, teils in unterschiedlicher
// Farbe. Bei einer einfarbigen Grafik auf weissem Grund ist das exakt
// (weiss * Farbe = Farbe).
//
// Bewusst kein static-var-Caching der geparsten JSON-Daten (siehe
// combat_tileset_builder.gd fuer denselben dokumentierten Grund).
class DungeonMonsterGraphics : public RefCounted {
    DDD_CLASS(DungeonMonsterGraphics, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://assets/dungeon/monsters/dungeon_monsters.json"_s;
    inline static const String ATLAS_PATH = "res://assets/dungeon/monsters/dungeon_monsters_64x64.png"_s;
    static constexpr Int TILE_SIZE = 64;
    // C64-Palette (dschwen-Profil) als Nachschlagewert fuer `color_index`, weil
    // die Dungeon-Monsterfarbe erst zur Laufzeit angewendet wird.
    //
    // Seit 2026-08-15 (Nr. 65) keine eigene Kopie mehr, sondern eine Delegation
    // an C64Palette: die frueher hier abgeschriebene Tabelle trug
    // Colodore-Werte unter dem Etikett „dschwen-Profil, identisch zum
    // Kampf-Tilemanifest" und faerbte Monster damit anders als die Kacheln
    // daneben. `test_screen_flash` prueft die Gleichheit beider Tabellen -- mit
    // der Delegation kann sie nicht mehr auseinanderlaufen.
    static const TypedArray<Color>& C64_PALETTE();

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_graphic(Int graphic_id, String data_file_path = DATA_FILE_PATH);
    static Rect2i get_atlas_region(Int graphic_id, String data_file_path = DATA_FILE_PATH);
    static Color get_monster_color(Int color_index);
    static Ref<AtlasTexture> build_texture(Int graphic_id, String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
