#include "game/death/death_animation_player.h"

#include "game/ui/c64_palette.h"

namespace ddd {

Dictionary DeathAnimationPlayer::load_data(String path) {
    if (!FileAccess::file_exists(path)) {
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(FileAccess::get_file_as_string(path));
    return is<Dictionary>(parsed) ? parsed.to<Dictionary>() : Dictionary();
}

// `section_starts`: Beginn der vier Musikteile und ihr Ende (fuenf Werte).
// `rise_times`: das Ende jedes Schritts der Schlusspassage.
bool DeathAnimationPlayer::configure(
    Dictionary data, TypedArray<double> section_starts, TypedArray<double> rise_times, Ref<CanvasItem> skull, Ref<Node2D> soul,
    Ref<CanvasItem> bar, Ref<Control> message) {
    _data = data;
    _skull = skull;
    _soul = soul;
    _bar = bar;
    _message = message;
    _events.clear();
    _next_event = 0;
    _elapsed = 0.0;
    if (data.is_empty() || section_starts.size() < 5) {
        return false;
    }
    _schedule_fade_in(section_starts[1]);
    _add(section_starts[2], method(this, &DeathAnimationPlayer::_show_bar, "_show_bar"_s));
    for (double time : rise_times) {
        _add(time, method(this, &DeathAnimationPlayer::_raise_soul, "_raise_soul"_s));
    }
    _add(section_starts[3], method(this, &DeathAnimationPlayer::_hide_sprites, "_hide_sprites"_s));
    _schedule_ending(section_starts[4]);
    _events.sort_custom(
        lambda(this, [=, this](Dictionary a, Dictionary b) mutable -> bool { return to_float(a["time"_s]) < to_float(b["time"_s]); }));
    _show_start();
    return true;
}

// Wie lange die Animation dauert -- bis zum Ende der Schlusspause.
double DeathAnimationPlayer::total_seconds() {
    return !_events.is_empty() ? to_float(_events[_events.size() - 1]["time"_s]) : 0.0;
}

void DeathAnimationPlayer::start() {
    if (_timer == nullptr) {
        _timer = make<Timer>();
        _timer->one_shot = true;
        _timer->timeout.connect(method(this, &DeathAnimationPlayer::_on_timer, "_on_timer"_s));
        add_child(_timer);
    }
    _arm_timer();
}

// Arbeitet alle Ereignisse bis `seconds` ab (Tests, und der Zeitgeber).
void DeathAnimationPlayer::advance_to(double seconds) {
    _elapsed = maxf(_elapsed, seconds);
    while (_next_event < _events.size() && to_float(_events[_next_event]["time"_s]) <= _elapsed) {
        Dictionary event = _events[_next_event];
        _next_event += 1;
        event["action"_s].to<Callable>().call();
    }
}

bool DeathAnimationPlayer::is_finished() {
    return _next_event >= _events.size() && !_events.is_empty();
}

void DeathAnimationPlayer::_on_timer() {
    if (_next_event < _events.size()) {
        advance_to(to_float(_events[_next_event]["time"_s]));
    }
    _arm_timer();
}

void DeathAnimationPlayer::_arm_timer() {
    if (_next_event >= _events.size()) {
        return;
    }
    double wait = to_float(_events[_next_event]["time"_s]) - _elapsed;
    if (wait <= 0.0) {
        _on_timer();
        return;
    }
    _timer->start(wait);
}

void DeathAnimationPlayer::_add(double time, Callable action) {
    _events.append(dict({{"time"_s, time}, {"action"_s, action}}));
}

// Z. 40: der Totenkopf ist noch nicht da, Sprite 1 steht unten, Sprite 2
// kommt erst mit Z. 3028.
void DeathAnimationPlayer::_show_start() {
    Dictionary soul_record = _data.get("sprites"_s, Dictionary()).to<Dictionary>().get("soul"_s, Dictionary()).to<Dictionary>();
    Dictionary bar_record = _data.get("sprites"_s, Dictionary()).to<Dictionary>().get("bar"_s, Dictionary()).to<Dictionary>();
    if (_skull != nullptr) {
        _skull->visible = false;
    }
    if (_soul != nullptr) {
        _soul->position = Vector2(to_float(soul_record.get("screen_x"_s, 0)), to_float(soul_record.get("screen_y"_s, 0)));
        _soul->visible = true;
    }
    if (_bar != nullptr) {
        cast<Node2D>(_bar)->position = Vector2(to_float(bar_record.get("screen_x"_s, 0)), to_float(bar_record.get("screen_y"_s, 0)));
        _bar->visible = false;
    }
}

// Z. 3021, in der Pause hinter Strophe 1: vier Drucke von `T$`.
void DeathAnimationPlayer::_schedule_fade_in(double verse_two_start) {
    Dictionary skull = _data.get("skull"_s, Dictionary()).to<Dictionary>();
    Array colours = skull.get("fade_in_colours"_s, Array()).to<Array>();
    double first = verse_two_start - to_float(skull.get("fade_in_lead_seconds"_s, 0.0));
    double step = to_float(skull.get("fade_in_step_seconds"_s, 0.0));
    for (Int index = 0, index_end = colours.size(); index < index_end; ++index) {
        Int colour = to_int(colours[index]);
        _add(first + step * index, lambda(this, [=, this]() mutable -> void { _colour_skull(colour); }));
    }
}

// Z. 50 und 60: ausblenden mit je einem Vorschub, drei Vorschuebe, Pause.
void DeathAnimationPlayer::_schedule_ending(double music_end) {
    Dictionary skull = _data.get("skull"_s, Dictionary()).to<Dictionary>();
    Dictionary tail = _data.get("tail"_s, Dictionary()).to<Dictionary>();
    Array colours = skull.get("fade_out_colours"_s, Array()).to<Array>();
    double step = to_float(skull.get("fade_out_step_seconds"_s, 0.0));
    // Nr. 348: Z. 50 beginnt 0,79 J nach dem letzten Gate-aus.
    double start = music_end + to_float(skull.get("fade_out_lead_seconds"_s, 0.0));
    for (Int index = 0, index_end = colours.size(); index < index_end; ++index) {
        Int colour = to_int(colours[index]);
        _add(start + step * index, lambda(this, [=, this]() mutable -> void { _colour_skull(colour); }));
        _add(start + step * (index + 1), method(this, &DeathAnimationPlayer::_scroll_window, "_scroll_window"_s));
    }
    double printed = start + step * colours.size();
    for (Int index = 0, index_end = to_int(tail.get("scrolls"_s, 0)); index < index_end; ++index) {
        _add(
            printed + to_float(tail.get("scroll_step_seconds"_s, 0.0)) * (index + 1),
            method(this, &DeathAnimationPlayer::_scroll_window, "_scroll_window"_s));
    }
    _add(printed + to_float(tail.get("seconds"_s, 0.0)), method(this, &DeathAnimationPlayer::_finish, "_finish"_s));
}

void DeathAnimationPlayer::_colour_skull(Int colour_index) {
    if (_skull == nullptr) {
        return;
    }
    _skull->modulate = C64Palette::color(colour_index);
    _skull->visible = true;
}

void DeathAnimationPlayer::_show_bar() {
    if (_bar != nullptr) {
        _bar->visible = true;
    }
}

// Z. 3045 `Y=Y-1:POKEV+3,Y`.
void DeathAnimationPlayer::_raise_soul() {
    if (_soul != nullptr) {
        _soul->position.y -= 1.0;
    }
}

// Z. 3046 `POKEV+21,.`.
void DeathAnimationPlayer::_hide_sprites() {
    if (_soul != nullptr) {
        _soul->visible = false;
    }
    if (_bar != nullptr) {
        _bar->visible = false;
    }
}

// `SYS5681`: "DU BIST TOT!" rutscht eine Zeile hoch und faellt nach Zeile
// 12 aus dem Fenster.
void DeathAnimationPlayer::_scroll_window() {
    if (_message == nullptr) {
        return;
    }
    _message->position.y -= LINE_HEIGHT;
    if (_message->position.y < FIRST_LINE_Y) {
        _message->visible = false;
    }
}

void DeathAnimationPlayer::_finish() {
    finished.emit();
}

static const ClassBinder<DeathAnimationPlayer> binder_DeathAnimationPlayer(
    "DeathAnimationPlayer", "res://scripts/death/death_animation_player.gd", [](ClassInfo& c) {
        c.method("total_seconds", &DeathAnimationPlayer::total_seconds);
        c.method("start", &DeathAnimationPlayer::start);
    });

}  // namespace ddd
