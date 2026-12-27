// Uebersetzt aus scripts/items/inventory_overview_page.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Eine einzelne Seite der originalgetreuen, schreibgeschuetzten
// Inventuranzeige (Taste "I", siehe InventoryOverviewService und
// docs/inventory_overview_pages_analysis.md). Reine Praesentationsdaten --
// keine Spiellogik, keine Auswahl.
class InventoryOverviewPage : public RefCounted {
    DDD_CLASS(InventoryOverviewPage, RefCounted)
public:
    // Stabile Kennung aus data/items/inventory_overview_pages.json
    // ("worn_summary", "one_handed_weapons", ... "misc"). Erlaubt Tests und
    // Livepruefungen, eine Seite zu benennen, statt sie ueber ihre Position
    // in der Liste zu identifizieren.
    String page_id;
    // Kategorieueberschrift (z.B. "EINHANDWAFFEN:") oder leer fuer die erste
    // Seite (getragene Ausruestung als Satz, kein Kategorietitel im Original).
    String title;
    TypedArray<String> lines;
};

}  // namespace ddd
