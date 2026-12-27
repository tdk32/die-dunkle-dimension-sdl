// Uebersetzt aus scripts/items/inventory_overview_menu.gd
#pragma once

#include "engine/engine.h"
#include "game/items/inventory_overview_service.h"

namespace ddd {

class CharacterData;
class GameFlagState;
class IngameScreen;
class InventoryOverviewPage;
class QuestItemState;

// Originalgetreue, schreibgeschuetzte Inventuranzeige (Taste "I", siehe
// docs/inventory_system_analysis.md Abschnitt 1/2/4, DDD-Quellcode.bas
// GOSUB540 Z.540-566). Ersetzt voruebergehend die Statuswerte im rechten
// Fenster (siehe IngameScreen.show_inventory_overview_page()/
// hide_inventory_overview()) -- erscheint NIE im 12-Zeilen-Textbereich
// (docs/ingame_screen_implementation.md).
//
// Bewusst getrennt vom interaktiven Ausruesten (InventoryMenu, Tasten
// W/R, siehe docs/inventory_system_analysis.md Abschnitt 1): diese Klasse
// kennt keine Auswahl, keine Aktion, veraendert CharacterData nie.
// "Beliebige Taste" (Original: `POKE198,0:WAIT198,1`) schaltet zur
// naechsten Seite; nach der letzten Seite schliesst dieselbe Taste die
// Anzeige und stellt den normalen Statusbereich wieder her.
class InventoryOverviewMenu : public RefCounted {
    DDD_CLASS(InventoryOverviewMenu, RefCounted)
public:
    Signal closed{this, "closed"_s};

    bool is_open = false;
    Ref<IngameScreen> _ingame_screen;
    TypedArray<Ref<InventoryOverviewPage>> _pages;
    Int _page_index = -1;

    void open(
        Ref<IngameScreen> ingame_screen, Ref<CharacterData> character, Ref<GameFlagState> flag_state = nullptr,
        Ref<QuestItemState> quest_items = nullptr, String variant = InventoryOverviewService::VARIANT_WORLD());
    bool handle_input(Ref<InputEvent> event);
    void close();
    void _render_current_page();
};

}  // namespace ddd
