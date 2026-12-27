#include "game/dungeon3d/dungeon_monster_graphics.h"

#include "game/ui/c64_palette.h"

namespace ddd {

const TypedArray<Color>& DungeonMonsterGraphics::C64_PALETTE() {
    static const TypedArray<Color> value = C64Palette::COLORS();
    return value;
}

Dictionary DungeonMonsterGraphics::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("DungeonMonsterGraphics: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("DungeonMonsterGraphics: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "graphics"_s))) {
        push_error("DungeonMonsterGraphics: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Metadaten einer Grafik-ID (1-26) oder leeres Dictionary. Liefert bewusst
// KEINEN Ersatz bei unbekannter ID -- ein stiller Rueckfall auf eine fremde
// Monstergrafik waere eine falsche Darstellung.
Dictionary DungeonMonsterGraphics::get_graphic(Int graphic_id, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant entry : each<Variant>(data.get("graphics"_s, Array()))) {
        if (to_int(invoke(entry, "get"_s, "graphic_id"_s, -1)) == graphic_id) {
            return entry.to<Dictionary>();
        }
    }
    push_error("DungeonMonsterGraphics: Unbekannte Dungeon-Grafik-ID: %d"_s % graphic_id);
    return Dictionary();
}

// Ausschnittsrechteck im Atlas fuer eine Grafik-ID. Rect2i(0,0,0,0) bei
// unbekannter ID.
Rect2i DungeonMonsterGraphics::get_atlas_region(Int graphic_id, String data_file_path) {
    Dictionary entry = get_graphic(graphic_id, data_file_path);
    if (entry.is_empty()) {
        return Rect2i(0, 0, 0, 0);
    }
    Int atlas_x = to_int(entry["atlas_position"_s]["x"_s]);
    return Rect2i(atlas_x * TILE_SIZE, 0, TILE_SIZE, TILE_SIZE);
}

// Farbe eines MONSTERS (nicht einer Grafik) -- `color_index` stammt aus
// dungeon_monster_stats.json. Ausserhalb 0-15 wird Weiss geliefert, damit
// eine fehlerhafte Datenzeile die Grafik nicht unsichtbar macht.
Color DungeonMonsterGraphics::get_monster_color(Int color_index) {
    if (color_index < 0 || color_index >= C64_PALETTE().size()) {
        return Color::WHITE;
    }
    return C64_PALETTE()[color_index];
}

// Fertiger, eingefaerbter AtlasTexture-Ausschnitt fuer die Anzeige. Die
// Faerbung selbst muss der Aufrufer per `modulate` setzen (siehe
// get_monster_color()) -- die Textur bleibt weiss, damit dieselbe Grafik
// fuer mehrere Monsterfarben wiederverwendbar bleibt.
Ref<AtlasTexture> DungeonMonsterGraphics::build_texture(Int graphic_id, String data_file_path) {
    Rect2i region = get_atlas_region(graphic_id, data_file_path);
    if (region.size == Vector2i::ZERO) {
        return nullptr;
    }
    if (!ResourceLoader::exists(ATLAS_PATH)) {
        push_error("DungeonMonsterGraphics: Atlas fehlt: %s"_s % ATLAS_PATH);
        return nullptr;
    }
    Ref<AtlasTexture> atlas = make<AtlasTexture>();
    atlas->atlas = cast<Texture2D>(load(ATLAS_PATH));
    atlas->region = Rect2(region);
    return atlas;
}

static const ClassBinder<DungeonMonsterGraphics> binder_DungeonMonsterGraphics(
    "DungeonMonsterGraphics", "res://scripts/dungeon3d/dungeon_monster_graphics.gd", [](ClassInfo&) {

    });

}  // namespace ddd
