#include "game/cities/city_map_data.h"

#include "game/cities/city_npc_runtime_state.h"

namespace ddd {

bool CityMapData::is_inside(Vector2i position) {
    return position.x >= 0 && position.x < width && position.y >= 0 && position.y < height;
}

// Das Kartenfeld, das der C64 an dieser Fensterposition liest. Die Karte
// liegt fortlaufend ab 6144 (`6144+X+35*Y`); das 11x11-Fenster kennt keinen
// Kartenrand und liest rechts von Spalte 34 einfach die naechste Zeile
// weiter (Abweichung Nr. 359, in Ackbah am Original gesehen). Ober- und
// unterhalb der Karte liegt fremder Speicher: dort `(-1, -1)`.
Vector2i CityMapData::wrap_position(Vector2i position) {
    Int index = position.y * width + position.x;
    if (width <= 0 || index < 0 || index >= width * height) {
        return Vector2i(-1, -1);
    }
    return Vector2i(imod(index, width), idiv(index, width));
}

Int CityMapData::get_tile(Vector2i position) {
    if (!is_inside(position)) {
        push_error("CityMapData.get_tile: Position %s liegt ausserhalb von %s (%dx%d)."_s % array({position, city_id, width, height}));
        return -1;
    }
    return tiles[position.y][position.x];
}

// Schreibt einen Kartenwert -- im Original ein `POKE` in den Kartenpuffer
// ab 6144 (`$1800`). Bislang braucht das nur die Peep-Show-Luke in Mubrak,
// die drei Wandfelder fuer genau einen Bildaufbau oeffnet und sofort wieder
// schliesst (ddd.twnj.prg Z. 1112/1113, siehe PeepShowService).
//
// `collision_grid` bleibt bewusst unberuehrt: es ist die vorberechnete
// Fassung von `walkable_tile_values` und im Original gar nicht vorhanden.
// Waehrend der drei geoeffneten Felder nimmt das Spiel ohnehin keine
// Eingabe an -- ein begehbarer Durchgang entsteht dadurch nie.
void CityMapData::set_tile(Vector2i position, Int value) {
    if (!is_inside(position)) {
        push_error("CityMapData.set_tile: Position %s liegt ausserhalb von %s (%dx%d)."_s % array({position, city_id, width, height}));
        return;
    }
    tiles[position.y].set(position.x, value);
}

// Dauerhafter Kartenwechsel: Kachel UND Begehbarkeit. Das Original prueft
// bei jedem Schritt die Kachel selbst (Z. 210-234), der Port das
// vorberechnete `collision_grid` -- ohne Nachziehen bliebe eine
// weggezauberte Mauer unsichtbar stehen (Abweichung Nr. 370).
void CityMapData::replace_tile(Vector2i position, Int value) {
    if (!is_inside(position)) {
        return;
    }
    set_tile(position, value);
    if (position.y >= collision_grid.size()) {
        return;
    }
    Array row = collision_grid[position.y].to<Array>();
    if (position.x < row.size()) {
        row.set(position.x, walkable_tile_values.has(value) ? "walkable"_s : "blocked"_s);
    }
}

String CityMapData::get_collision(Vector2i position) {
    if (!is_inside(position)) {
        return "blocked"_s;
    }
    return to_string(collision_grid[position.y][position.x]);
}

// `direction` ist die Richtung, aus der das Feld betreten wird. Sie wird
// nur fuer die Ost-Sonderregel gebraucht (siehe east_blocked_tile_values);
// ohne Angabe gilt die richtungslose Pruefung wie bisher.
bool CityMapData::is_walkable(Vector2i position, Vector2i direction) {
    if (!is_inside(position)) {
        return false;
    }
    if (get_collision(position) != "walkable"_s) {
        return false;
    }
    // Z. 234 (OSTEN) von ddd.twni/twnj.prg traegt gegenueber Z. 210/220/230
    // ein zusaetzliches `ORJ=6`: in Muspel und Mubrak ist Tile 6 von Westen
    // her NICHT betretbar, aus allen anderen Richtungen schon.
    if (direction == Vector2i::RIGHT && east_blocked_tile_values.has(get_tile(position))) {
        return false;
    }
    return get_npc_at(position).is_empty();
}

// Z. 230/234 der Schaedelfeste: darf der Spieler von `from` aus in
// `direction` ueberhaupt losgehen? Geprueft wird die AUSGANGSspalte, genau
// wie im Original -- und nur waagerecht.
bool CityMapData::is_horizontal_move_allowed(Vector2i from, Vector2i direction) {
    if (direction == Vector2i::LEFT && movement_bound_x_min >= 0) {
        return from.x > movement_bound_x_min;
    }
    if (direction == Vector2i::RIGHT && movement_bound_x_max >= 0) {
        return from.x < movement_bound_x_max;
    }
    return true;
}

// Abweichung Nr. 273: der Ausgang ist eine ZEILE, keine Stelle.
//
//     105 PRINT"{05}@{C7}{9D}";:Z=0:IFY=37GOTO3300
//
// Die Bedingung ist allein `Y=37` -- die Spalte kommt darin nicht vor. Wer
// die unterste begehbare Zeile betritt, wird gefragt, ganz gleich wo. Die
// Zeile steht zeichengleich in ELF Ortstreibern (`twnc`-`twnl`, `twno`,
// `twnq`) und in beiden Auflagen.
//
// Bis zum 2026-09-06 verglich diese Methode ganze (x|y)-Paare, und
// `exit_positions` traegt je Ort nur ein bis zwei davon. In den zwoelf
// Orten zusammen fuehrten deshalb **246** begehbare Felder der Zeile 37
// ungefragt aus dem Ort heraus -- in einen Kartenbereich (Zeile 38 und
// tiefer), den das Original nie zeigt, weil dort schon gefragt worden
// waere. Am Geraet gefunden: Ackbah liess sich ueber Spalte 15 verlassen,
// ohne dass die Frage kam.
//
// Die EINTRAEGE bleiben punktgenau, denn `get_exit_travel_mode()` braucht
// die Spalte: `twng` Z. 6015 (`IFX=29THENPOKE49157,2`) und `twnf` Z. 6015
// (`IFX=6THENPOKE49157,3`) haengen am X, nicht an der Zeile.
bool CityMapData::is_exit(Vector2i position) {
    for (Dictionary exit_position : exit_positions) {
        if (position.y == to_int(exit_position.get("y"_s, -1))) {
            return true;
        }
    }
    return false;
}

// `ddd.twng.prg` Z. 6015 (`IFX=29THENPOKE49157,2`) und `ddd.twnf.prg`
// Z. 6015 (`IFX=6THENPOKE49157,3`): Ackbah und Gaht haben neben dem Stadttor
// einen zweiten Ausgang, der den Spieler beritten in die Welt entlaesst. Die
// Zeile steht in keinem anderen der 18 Treiber. Sie ist bedingungslos --
// nicht der Kauf setzt die Fortbewegungsart, sondern dieser Ausgang; der
// Kauf setzt den Spieler nur davor (Z. 1222). 0 = keine Aenderung.
Int CityMapData::get_exit_travel_mode(Vector2i position) {
    for (Dictionary exit_position : exit_positions) {
        Vector2i exit = Vector2i(to_int(exit_position.get("x"_s, -1)), to_int(exit_position.get("y"_s, -1)));
        if (position == exit) {
            return to_int(exit_position.get("travel_mode"_s, 0));
        }
    }
    return 0;
}

Vector2i CityMapData::get_entry_position(String entry_id) {
    for (Dictionary entry : entry_positions) {
        if (to_string(entry.get("id"_s, ""_s)) == entry_id) {
            return Vector2i(to_int(entry.get("x"_s, 0)), to_int(entry.get("y"_s, 0)));
        }
    }
    if (!entry_positions.is_empty()) {
        Dictionary fallback = entry_positions[0];
        return Vector2i(to_int(fallback.get("x"_s, 0)), to_int(fallback.get("y"_s, 0)));
    }
    return Vector2i::ZERO;
}

String CityMapData::get_exit_prompt(Vector2i position) {
    return "\n"_s.join(PackedStringArray(get_exit_prompt_lines(position)));
}

// `confirmation_text` ist eine **Zeilenliste**, und zwar an allen vierzehn
// Orten. Die Original-PRINT-Grenzen sind Teil der Quelle und duerfen nicht
// der zeichenbasierten Umbruchlogik des Textfensters ueberlassen werden
// (siehe IngameScreen: der Umbruch ist rein zeichenbasiert, nicht
// wortbasiert).
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 134): hier stand "Die Staedte/
// Magierorden legen `confirmation_text` als einzelnen String ab, Burg
// Fulgar dagegen als Zeilenliste". Das galt einmal, aber die Staedte waren
// laengst umgestellt -- und die **Magierorden nie**. Ihre beiden Dateien
// trugen `"MOECHTEST DU|DEN TURM|VERLASSEN?"` als einen String, und
// niemand im Port teilt an `|`. Der Spieler sah die Striche.
//
// Der String-Zweig unten bleibt als Rueckfallweg stehen (`String(...)`
// waere auf einem Array ein Laufzeitfehler), hat aber seit dem 2026-08-21
// keinen Nutzer mehr. Die Suite `magic_order_controller` haelt das fest.
TypedArray<String> CityMapData::get_exit_prompt_lines(Vector2i position) {
    for (Dictionary exit_position : exit_positions) {
        // Nr. 446: Z. 3300 nennt den Ort in jeder Spalte der Ausgangszeile.
        if (position.y != to_int(exit_position.get("y"_s, -1))) {
            continue;
        }
        Variant raw = exit_position.get("confirmation_text"_s, ""_s);
        if (is<Array>(raw)) {
            TypedArray<String> lines;
            for (Variant line : each<Variant>(raw)) {
                lines.append(to_string(line));
            }
            return lines;
        }
        TypedArray<String> single;
        String text = to_string(raw);
        if (!text.is_empty()) {
            single.append(text);
        }
        return single;
    }
    TypedArray<String> empty;
    return empty;
}

TypedArray<Dictionary> CityMapData::get_npc_spawns() {
    return npc_spawns;
}

void CityMapData::set_npc_runtime_states(TypedArray<Ref<CityNPCRuntimeState>> states) {
    npc_runtime_states = states;
}

void CityMapData::clear_npc_runtime_states() {
    npc_runtime_states.clear();
}

TypedArray<Ref<CityNPCRuntimeState>> CityMapData::get_npc_runtime_states() {
    return npc_runtime_states;
}

TypedArray<Dictionary> CityMapData::get_npc_draw_entries() {
    if (npc_runtime_states.is_empty()) {
        return npc_spawns;
    }
    TypedArray<Dictionary> entries;
    for (Ref<CityNPCRuntimeState> state : npc_runtime_states) {
        if (state->enabled && state->is_drawn) {
            entries.append(state->to_npc_dictionary());
        }
    }
    return entries;
}

// Wer antwortet, wenn der Spieler von `player_position` aus die Figur auf
// `target` anspricht. Meist die Figur selbst -- nur der Schatzwaechter des
// Schlosses haengt am Feld des SPIELERS, nicht an einer Wache:
//
//     260 ...IFJ=21THENH=1:IFX=11ANDY=6THENH=2
//
// Von dort aus ist jede Wache der Schatzwaechter, auch eine laufende; von
// ueberall sonst ist auch die Wache vor der Kammer eine gewoehnliche
// (Nr. 546). In den Ortsdaten steht das als `speaks_from` und
// `elsewhere_npc_id`.
Dictionary CityMapData::get_speaker_at(Vector2i target, Vector2i player_position) {
    Dictionary npc = get_npc_at(target);
    if (npc.is_empty()) {
        return npc;
    }
    for (Dictionary spawn : npc_spawns) {
        if (!spawn.has("speaks_from"_s) || to_int(spawn.get("raw_tile"_s, -1)) != to_int(npc.get("raw_tile"_s, -2))) {
            continue;
        }
        Dictionary cell = spawn["speaks_from"_s].to<Dictionary>();
        if (player_position == Vector2i(to_int(cell["x"_s]), to_int(cell["y"_s]))) {
            return spawn;
        }
        if (npc.get("npc_id"_s) == spawn.get("npc_id"_s)) {
            return _spawn_by_id(to_string(spawn.get("elsewhere_npc_id"_s, ""_s)));
        }
    }
    return npc;
}

Dictionary CityMapData::_spawn_by_id(String npc_id) {
    for (Dictionary spawn : npc_spawns) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == npc_id) {
            return spawn;
        }
    }
    return Dictionary();
}

Dictionary CityMapData::get_npc_at(Vector2i position) {
    if (!npc_runtime_states.is_empty()) {
        for (Ref<CityNPCRuntimeState> state : npc_runtime_states) {
            if (state->enabled && state->is_drawn && state->current_position == position) {
                return state->to_npc_dictionary();
            }
        }
        return Dictionary();
    }
    for (Dictionary npc : npc_spawns) {
        Vector2i npc_position = Vector2i(
            to_int(npc.get("local_position"_s, Dictionary()).to<Dictionary>().get("x"_s, -1)),
            to_int(npc.get("local_position"_s, Dictionary()).to<Dictionary>().get("y"_s, -1)));
        if (npc_position == position) {
            return npc;
        }
    }
    return Dictionary();
}

static const ClassBinder<CityMapData> binder_CityMapData("CityMapData", "res://scripts/cities/city_map_data.gd", [](ClassInfo& c) {
    c.field("schema_version", &CityMapData::schema_version);
    c.field("city_id", &CityMapData::city_id);
    c.field("area_id", &CityMapData::area_id);
    c.field("display_name", &CityMapData::display_name);
    c.field("width", &CityMapData::width);
    c.field("height", &CityMapData::height);
    c.field("tile_size", &CityMapData::tile_size);
    c.field("tiles", &CityMapData::tiles);
    c.field("entry_positions", &CityMapData::entry_positions);
    c.field("exit_positions", &CityMapData::exit_positions);
    c.field("npc_spawns", &CityMapData::npc_spawns);
    c.field("walkable_tile_values", &CityMapData::walkable_tile_values);
    c.field("east_blocked_tile_values", &CityMapData::east_blocked_tile_values);
    c.method("get_speaker_at", &CityMapData::get_speaker_at);
    c.method("get_npc_at", &CityMapData::get_npc_at);
});

}  // namespace ddd
