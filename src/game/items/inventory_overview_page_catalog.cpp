#include "game/items/inventory_overview_page_catalog.h"

namespace ddd {

Dictionary& InventoryOverviewPageCatalog::_cache() {
    static Dictionary value = Dictionary();
    return value;
}

// Liefert die Seitendefinitionen in Originalreihenfolge. Ergebnis wird je
// Pfad zwischengespeichert -- die Datei ist unveraenderlich zur Laufzeit.
Array InventoryOverviewPageCatalog::get_pages(String path) {
    if (_cache().has(path)) {
        return _cache()[path].to<Array>();
    }
    Array pages;
    Variant root = _load_json(path);
    if (is<Dictionary>(root)) {
        for (Variant entry : each<Variant>(root.to<Dictionary>().get("pages"_s, Array()))) {
            if (is<Dictionary>(entry)) {
                pages.append(entry);
            }
        }
    }
    _cache().set(path, pages);
    return pages;
}

// Ueberschrift einer Seite in der angeforderten Fassung. Eine Seite darf
// einen abweichenden Dungeontitel fuehren (`title_dungeon`) -- genau eine
// tut das (INGREDIENZEN/INGREDENZIEN).
String InventoryOverviewPageCatalog::page_title(Dictionary page, String variant) {
    if (variant == VARIANT_DUNGEON && page.has("title_dungeon"_s)) {
        return to_string(page.get("title_dungeon"_s, ""_s));
    }
    return to_string(page.get("title"_s, ""_s));
}

String InventoryOverviewPageCatalog::page_kind(Dictionary page) {
    return to_string(page.get("kind"_s, ""_s));
}

Array InventoryOverviewPageCatalog::misc_entries(Dictionary page) {
    Array entries;
    for (Variant entry : each<Variant>(page.get("entries"_s, Array()))) {
        if (is<Dictionary>(entry)) {
            entries.append(entry);
        }
    }
    return entries;
}

// Nur fuer Tests/Werkzeuge: leert den Zwischenspeicher, damit ein
// abweichender Pfad nicht den Standardpfad ueberschreibt.
void InventoryOverviewPageCatalog::clear_cache() {
    _cache().clear();
}

Variant InventoryOverviewPageCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("InventoryOverviewPageCatalog: Datei nicht gefunden: %s"_s % path);
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("InventoryOverviewPageCatalog: Datei nicht lesbar: %s"_s % path);
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed;
}

static const ClassBinder<InventoryOverviewPageCatalog> binder_InventoryOverviewPageCatalog(
    "InventoryOverviewPageCatalog", "res://scripts/items/inventory_overview_page_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
