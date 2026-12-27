#include "game/ui/pause_banner_sequence.h"

#include "game/ui/ingame_screen.h"
#include "game/ui/pause_banner_view.h"

namespace ddd {

// Erkennt die Pausetaste **layoutunabhaengig** (Abweichung Nr. 263).
//
// `physical_keycode` beschreibt die Position auf einer **US-QWERTY**-Tastatur.
// Auf einem deutschen Layout sitzt dort das `ß`, waehrend die Taste mit
// `-`/`_` an der US-Position von `/` liegt -- die Originaltaste war damit
// auf der Zieltastatur gar nicht erreichbar. Deshalb zaehlt zusaetzlich der
// layoutabhaengige `keycode` und das tatsaechlich erzeugte Zeichen.
//
// Die physische Position bleibt gueltig, damit die 4000 Prueflaeufe (die
// nur `physical_keycode` setzen) und US-Tastaturen unveraendert arbeiten.
bool PauseBannerSequence::is_pause_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return false;
    }
    if (key_event->physical_keycode == PAUSE_PHYSICAL_KEYCODE) {
        return true;
    }
    if (key_event->keycode == KEY_MINUS || key_event->keycode == KEY_UNDERSCORE) {
        return true;
    }
    return key_event->unicode == PAUSE_UNICODE_UNDERSCORE || key_event->unicode == PAUSE_UNICODE_MINUS;
}

// Baut die Anzeige auf und liefert die Blinkflaeche zurueck (oder `null`,
// wenn kein Bildschirm da ist).
Ref<PauseBannerView> PauseBannerSequence::open(Ref<IngameScreen> screen, Int lines_before_text) {
    if (screen == nullptr) {
        return nullptr;
    }
    Ref<Control> container = screen->get_message_area_container();
    if (container == nullptr) {
        return nullptr;
    }
    // Z. 457 `PRINT"{9D}  {13}"`: der Eingabecursor der Hauptschleife wird
    // ueberschrieben, bevor irgendetwas anderes passiert. Die Dungeonfassung
    // (Z. 31000) hat diese Zeile nicht -- dort steht an der Stelle bereits
    // eine frische Zeile, das Leeren aendert also nichts.
    screen->set_message_log_line(IngameScreen::MESSAGE_LOG_LINE_COUNT - 1, ""_s);
    for (Int _line = 0, line_end = lines_before_text; _line < line_end; ++_line) {
        screen->push_blank_line();
    }
    // Schwarz auf schwarz -- sichtbar macht die Buchstaben allein
    // PauseBannerView.
    screen->set_message_log_line(IngameScreen::MESSAGE_LOG_LINE_COUNT - 1, BANNER_TEXT, Color::BLACK);
    for (Int _line = 0; _line < LINES_AFTER_TEXT; ++_line) {
        screen->push_blank_line();
    }
    // Erst JETZT anlegen: die fuenf Leerzeilen haben den Text schon an seine
    // Zeile geschoben, die Blinkflaeche startet also ohne Versatz.
    Ref<PauseBannerView> view = make<PauseBannerView>();
    view->name = "PauseBanner"_s;
    view->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
    container->add_child(view);
    if (!screen->message_log_scrolled.is_connected(
            method(view, &PauseBannerView::_on_message_log_scrolled, "_on_message_log_scrolled"_s))) {
        screen->message_log_scrolled.connect(method(view, &PauseBannerView::_on_message_log_scrolled, "_on_message_log_scrolled"_s));
    }
    return view;
}

// Z. 459: sieben Leerzeilen, danach ist die Anzeige weg.
void PauseBannerSequence::close(Ref<IngameScreen> screen, Ref<PauseBannerView> view) {
    if (screen != nullptr) {
        for (Int _line = 0; _line < LINES_ON_RESUME; ++_line) {
            screen->push_blank_line();
        }
    }
    if (view == nullptr || !is_instance_valid(view)) {
        return;
    }
    if (screen != nullptr
        && screen->message_log_scrolled.is_connected(
            method(view, &PauseBannerView::_on_message_log_scrolled, "_on_message_log_scrolled"_s))) {
        screen->message_log_scrolled.disconnect(method(view, &PauseBannerView::_on_message_log_scrolled, "_on_message_log_scrolled"_s));
    }
    view->queue_free();
}

static const ClassBinder<PauseBannerSequence> binder_PauseBannerSequence(
    "PauseBannerSequence", "res://scripts/ui/pause_banner_sequence.gd",
    [](ClassInfo& c) { c.method("open", &PauseBannerSequence::open, [] { return array({PauseBannerSequence::LINES_BEFORE_TEXT}); }); });

}  // namespace ddd
