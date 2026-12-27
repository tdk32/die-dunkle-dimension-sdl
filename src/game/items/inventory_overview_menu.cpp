#include "game/items/inventory_overview_menu.h"

#include "game/items/inventory_overview_page.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// `flag_state`/`quest_items` speisen die Seite SONSTIGES, `variant`
// waehlt zwischen der Weltkarten- und der Dungeonfassung des
// Unterprogramms (zwei abweichende Texte, siehe
// InventoryOverviewService). Alle drei haben Vorgabewerte, damit
// bestehende Aufrufer und Tests unveraendert bleiben.
void InventoryOverviewMenu::open(
    Ref<IngameScreen> ingame_screen, Ref<CharacterData> character, Ref<GameFlagState> flag_state, Ref<QuestItemState> quest_items,
    String variant) {
    _ingame_screen = ingame_screen;
    _pages = InventoryOverviewService::build_pages(character, flag_state, quest_items, variant);
    _page_index = 0;
    is_open = !_pages.is_empty();
    if (is_open) {
        _render_current_page();
    }
}

// true, wenn die Eingabe verbraucht wurde -- der Aufrufer darf sie dann
// nicht mehr an Bewegung/Dialog weiterreichen. Jede Taste blaettert
// weiter bzw. schliesst nach der letzten Seite (Original: "beliebige
// Taste", kein Zurueckblaettern, siehe Klassendoku).
bool InventoryOverviewMenu::handle_input(Ref<InputEvent> event) {
    if (!is_open) {
        return false;
    }
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    _page_index += 1;
    if (_page_index >= _pages.size()) {
        close();
    } else {
        _render_current_page();
    }
    return true;
}

void InventoryOverviewMenu::close() {
    if (!is_open) {
        return;
    }
    is_open = false;
    _page_index = -1;
    if (_ingame_screen != nullptr) {
        _ingame_screen->hide_inventory_overview();
    }
    closed.emit();
}

// KORRIGIERT 2026-08-12 (Live-Vergleich im Original): hier stand zusaetzlich
// die feste Ueberschrift "INVENTUR" ueber der rechten Spalte. Die gibt es im
// Original nicht -- Z. 540 druckt `INVENTUR` mit einem schmucklosen `PRINT`
// ins TEXTFENSTER (der Controller erledigt das jetzt), und die rechte Spalte
// beginnt direkt mit dem Seiteninhalt.
//
// Zwischen Kategorieueberschrift und erstem Eintrag steht im Original eine
// LEERZEILE: Z. 541 setzt die Ueberschrift auf `I=2`, danach `I=3`, und die
// Eintragsschleife erhoeht `I` VOR dem ersten Druck auf 4.
void InventoryOverviewMenu::_render_current_page() {
    Ref<InventoryOverviewPage> page = _pages[_page_index];
    TypedArray<String> body_lines;
    if (page->title != ""_s) {
        body_lines.append(page->title);
        body_lines.append(""_s);
    }
    body_lines.append_array(page->lines);
    _ingame_screen->show_inventory_overview_page(body_lines);
}

static const ClassBinder<InventoryOverviewMenu> binder_InventoryOverviewMenu(
    "InventoryOverviewMenu", "res://scripts/items/inventory_overview_menu.gd", [](ClassInfo& c) {
        c.field("closed", &InventoryOverviewMenu::closed);
        c.field("is_open", &InventoryOverviewMenu::is_open);
        c.field("_ingame_screen", &InventoryOverviewMenu::_ingame_screen);
        c.method("open", &InventoryOverviewMenu::open, [] { return array({nullptr, nullptr, InventoryOverviewService::VARIANT_WORLD()}); });
        c.method("handle_input", &InventoryOverviewMenu::handle_input);
    });

}  // namespace ddd
