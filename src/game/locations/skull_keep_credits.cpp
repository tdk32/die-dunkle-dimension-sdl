#include "game/locations/skull_keep_credits.h"

#include "game/dialogue/location_dialogue_step.h"

namespace ddd {

const Dictionary& SkullKeepCredits::ROLE_BY_NAME() {
    static const Dictionary value = dict(
        {{"INPUT"_s, LocationDialogueStep::Role::INPUT},
         {"GREETING"_s, LocationDialogueStep::Role::GREETING},
         {"HEADER"_s, LocationDialogueStep::Role::HEADER},
         {"SPEECH"_s, LocationDialogueStep::Role::SPEECH},
         {"NARRATOR"_s, LocationDialogueStep::Role::NARRATOR},
         {"ALERT"_s, LocationDialogueStep::Role::ALERT}});
    return value;
}

void SkullKeepCredits::_init(String data_path) {
    _load(data_path);
}

bool SkullKeepCredits::is_loaded() {
    return !steps.is_empty();
}

// Eine frische Kopie der Schrittfolge -- der Renderer verbraucht sein Array.
TypedArray<Ref<LocationDialogueStep>> SkullKeepCredits::build_steps() {
    TypedArray<Ref<LocationDialogueStep>> copy;
    copy.append_array(steps);
    return copy;
}

// Die Bilddaten einer ID, oder ein leeres Dictionary.
Dictionary SkullKeepCredits::picture(String picture_id) {
    return pictures.get(picture_id, Dictionary()).to<Dictionary>();
}

void SkullKeepCredits::_load(String data_path) {
    String text = FileAccess::get_file_as_string(data_path);
    if (text.is_empty()) {
        push_warning("Abspanndaten fehlen: %s"_s % data_path);
        return;
    }
    Variant parsed = JSON::parse_string(text);
    if (!is<Dictionary>(parsed)) {
        push_warning("Abspanndaten sind kein JSON-Objekt: %s"_s % data_path);
        return;
    }
    Dictionary data = parsed.to<Dictionary>();
    _load_pictures(data.get("pictures"_s, Array()).to<Array>());
    _load_fall(data.get("fall_into_nothing"_s, Dictionary()).to<Dictionary>());
    _load_steps(data.get("sequence"_s, Array()).to<Array>());
}

void SkullKeepCredits::_load_pictures(Array entries) {
    for (Variant entry : entries) {
        Dictionary record = entry.to<Dictionary>();
        String picture_id = to_string(record.get("picture_id"_s, ""_s));
        if (picture_id.is_empty()) {
            continue;
        }
        String path = to_string(record.get("path"_s, ""_s));
        pictures.set(
            picture_id,
            dict(
                {{"texture"_s, ResourceLoader::exists(path) ? cast<Texture2D>(ResourceLoader::load(path)) : Ref<Texture2D>(nullptr)},
                 {"columns"_s, to_int(record.get("columns"_s, 0))},
                 {"rows"_s, to_int(record.get("rows"_s, 0))},
                 {"origin"_s, Vector2i(
                                  to_int(record.get("origin_x"_s, 0)),
                                  to_int(record.get("origin_y"_s, 0)))},  // "window" = Textfensterausgabe, "screen" = ueberschreibt den
                                                                          // Kartenbereich. Siehe Analyse Abschnitt 10.

                 {"mode"_s,
                  to_string(record.get("mode"_s, "screen"_s))},  // Bleibt hinter den folgenden Bildern stehen (Nr. 515); die Phasen
                                                                 // einer Animation liegen nebeneinander.

                 {"backdrop"_s, truthy(record.get("backdrop"_s, false))},
                 {"frames"_s, to_int(record.get("frames"_s, 1))},
                 {"frame_seconds"_s, to_float(record.get("frame_seconds"_s, 0.0))}}));
    }
}

// Der Sturz kommt als Datenblock, nicht als Schrittfolge -- die Begruendung
// steht in `LocationDialogueRenderer.Pause.EXTERNAL`. Hier werden nur die
// vier Figurtexturen nachgeladen, alles andere reicht der Lader durch.
void SkullKeepCredits::_load_fall(Dictionary record) {
    if (record.is_empty()) {
        return;
    }
    fall_into_nothing = record.duplicate(true);
    Dictionary figure = fall_into_nothing.get("figure"_s, Dictionary()).to<Dictionary>();
    TypedArray<Ref<Texture2D>> textures;
    for (Variant path : figure.get("phases"_s, Array()).to<Array>()) {
        String text_path = to_string(path);
        textures.append(ResourceLoader::exists(text_path) ? cast<Texture2D>(ResourceLoader::load(text_path)) : Ref<Texture2D>(nullptr));
    }
    figure.set("textures"_s, textures);
    fall_into_nothing.set("figure"_s, figure);
}

// Die sechs Stufen aus Z. 5222-5232, in der Reihenfolge des Originals.
Array SkullKeepCredits::fall_stages() {
    return fall_into_nothing.get("stages"_s, Array()).to<Array>();
}

// Die 24 Farbwerte der Tabelle bei `$C100` -- Index 1..24 wie im Original,
// Element 0 dieser Liste ist also der Wert fuer X=1.
Array SkullKeepCredits::fall_colour_table() {
    return fall_into_nothing.get("colour_table"_s, Array()).to<Array>();
}

void SkullKeepCredits::_load_steps(Array sequence) {
    for (Variant entry : sequence) {
        Dictionary record = entry.to<Dictionary>();
        const String subject = to_string(record.get("kind"_s, ""_s));
        if (subject == "LINE"_s) {
            String role_name = to_string(record.get("role"_s, "SPEECH"_s));
            Int role = ROLE_BY_NAME().get(role_name, LocationDialogueStep::Role::SPEECH).to<Int>();
            steps.append(LocationDialogueStep::line(to_string(record.get("text"_s, ""_s)), role));
        } else if (subject == "BLANK"_s) {
            steps.append(LocationDialogueStep::blank());
        } else if (subject == "WAIT"_s) {
            // Abweichung Nr. 277: die Schaedelfeste wartet mit `GOSUB990`,
            // nicht mit `GOSUB960` -- `twnq` kennt gar keine Zeile 960:
            //
            //   990 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE2023,32:POKE198,0
            //
            // Das ist die Wartemarke in Zelle 2023 (Zeile 24, Spalte 39),
            // weiss, und danach geloescht -- keine eingerueckte
            // Cursorzeile. Die zwei Vorschuebe dahinter (Z. 990 faellt in
            // Z. 999 durch, Nr. 332) stehen als BLANK in der JSON, nicht
            // hier. Zeichengleich mit `twnj`
            // Z. 4405/4505, wofuer der Port `wait_in_corner` schon hat.
            // Alle dreizehn Wartepunkte dieser Datei tragen ihre
            // `basic_line`, und alle dreizehn sind `GOSUB990`
            // (Z. 5016/5024/5028/5058/5062/5120/5124/5144/5149/5210/
            // 5242/5244/5246, in beiden Auflagen gleich).
            Ref<LocationDialogueStep> wait_step = LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT);
            wait_step->wait_in_corner = true;
            steps.append(wait_step);
        } else if (subject == "PICTURE"_s) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PICTURE, to_string(record.get("picture_id"_s, ""_s))));
        } else if (subject == "EFFECT"_s) {
            // Der Klang steht an SEINER Stelle im Textfluss: die Explosion
            // hinter "WEISSEN LICHT...", die Druckwelle direkt danach, das
            // Sonnenlicht vor "DIE WOLKENDECKE REISST AUF". `text` traegt
            // hier gleich den Ereignisnamen und keine ortseigene Kennung --
            // der Abspann hat keine anderen Effekte.
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, to_string(record.get("event_id"_s, ""_s))));
        } else if (subject == "DELAY"_s) {
            // Eine gemessene Warteschleife der Explosion (`twnq`
            // Z. 5034-5048). Sie wartet auf keine Taste -- der Abspann
            // laeuft von selbst weiter (Abweichung Nr. 240.7).
            steps.append(LocationDialogueStep::delay(to_float(record.get("seconds"_s, 0.0))));
        } else if (subject == "SCREEN_COLOR"_s) {
            // `"<ziel>:<c64index>"` -- was ein Ziel bedeutet, weiss der
            // SkullKeepController, nicht dieser Lader.
            steps.append(
                LocationDialogueStep::make(
                    LocationDialogueStep::Kind::SCREEN_COLOR,
                    "%s:%d"_s % array({to_string(record.get("target"_s, ""_s)), to_int(record.get("color_index"_s, 0))})));
        }
    }
    // Z. 5256 ist `GOTO 5256` -- der Abspann laeuft im Original nicht zurueck
    // ins Spiel. Der Port haengt deshalb einen letzten Wartepunkt an, damit
    // das Schlussbild stehen bleibt, bis der Spieler eine Taste drueckt.
    if (!steps.is_empty()) {
        // Auch dieser erfundene Wartepunkt bekommt die Eckmarke (Nr. 277) --
        // eine eingerueckte Cursorzeile wuerde das Schlussbild um eine Zeile
        // nach oben schieben, also genau das zerstoeren, wofuer sie da ist.
        Ref<LocationDialogueStep> final_wait = LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT);
        final_wait->wait_in_corner = true;
        steps.append(final_wait);
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    }
}

static const ClassBinder<SkullKeepCredits> binder_SkullKeepCredits(
    "SkullKeepCredits", "res://scripts/locations/skull_keep_credits.gd", [](ClassInfo& c) {
        c.field("pictures", &SkullKeepCredits::pictures);
        c.field("fall_into_nothing", &SkullKeepCredits::fall_into_nothing);
        c.field("steps", &SkullKeepCredits::steps);
    });

}  // namespace ddd
