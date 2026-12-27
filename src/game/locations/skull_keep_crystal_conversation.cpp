#include "game/locations/skull_keep_crystal_conversation.h"

#include "game/dialogue/location_dialogue_step.h"

namespace ddd {

const Dictionary& SkullKeepCrystalConversation::ITEM_KEYWORDS() {
    static const Dictionary value = dict({{"KRIS"_s, "TALLSPLITTER"_s}, {"SPLI"_s, "TTER"_s}});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::NO_SENSE_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAS HAT HIER"_s, "KEINEN SINN!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::NO_SHARD_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU HAST DEN"_s, "SPLITTER NICHT!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::TOO_FAR_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU BIST ZU WEIT"_s, "VOM KRISTALL"_s, "ENTFERNT!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::WRONG_CELL_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"DU STEHST NICHT"_s, "NEBEN DER"_s, "SCHARTE IM"_s, "KRISTALL, WO DER"_s, "SPLITTER FEHLT!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::RAISE_SHARD_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DU HEBST DEN"_s, "SPLITTER HOCH"_s, "ÜBER DIE NARBE"_s, "IM KRISTALL. DER"_s, "SPLITTER GLÜHT"_s, "AUF. GLEICH WIRD"_s,
         "SICH DEIN"_s, "SCHICKSAL"_s, "ERFÜLLEN."_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::QUESTION_LINES() {
    static const TypedArray<String> value = array_of<String>({"WAS RUFST DU,"_s, "WÄHREND DU DEN"_s, "KRISTALL HEILST?"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::SHOUT_INTRO_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DER SPLITTER"_s, "PULSIERT WARM IN"_s, "DEINER HAND. DER"_s, "KRISTALL BEGINNT"_s, "ZU VIBRIEREN UND"_s, "ZU SUMMEN."_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::SHOUT_LOOK_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DU BLICKST DEM"_s, "GRAUENHAFTEN"_s, "ERZDÄMON FEST"_s, "IN SEINE UNBE-"_s, "SCHREIBLICHEN"_s, "AUGEN UND"_s, "BRÜLLST AUS"_s,
         "LEIBESKRÄFTEN:"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::SHOUT_DROP_LINES() {
    static const TypedArray<String> value = array_of<String>({"DANN LÄSST DU"_s, "DEN SPLITTER"_s, "HERABSAUSEN..."_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::FAILURE_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DER SPLITTER"_s, "SCHLÄGT MIT"_s, "EINEM SINGENDEN"_s, "TON EINEN FUNKEN"_s, "AUF DER OBER-"_s, "FLÄCHE DES KRIS-"_s,
         "TALLS, ABER"_s, "SONST PASSIERT"_s, "NICHTS."_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::FAILURE_TAIL_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DER SPLITTER"_s, "VERSCHMILZT"_s, "NICHT MIT DEM"_s, "KRISTALL; IM"_s, "GEGENTEIL, EINE"_s, "WELLE DES BÖSEN"_s,
         "SCHLÄGT DIR ENT-"_s, "GEGEN UND VER-"_s, "MISCHT SICH MIT"_s, "DEM GELÄCHTER"_s, "DES ERZDÄMONS..."_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::DOOM_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"WAS HAST DU"_s, "GETAN?"_s, "DER NAME DES"_s, "BÖSEN HAT DIE"_s, "GANZE MACHT DES"_s, "ERZDÄMONS FREI-"_s, "GESETZT. DER"_s,
         "KRISTALL IST"_s, "REGELRECHT"_s, "EXPLODIERT."_s, "DAMIT IST JEDE"_s, "HOFFNUNG FÜR"_s, "DIESE WELT"_s, "VERLOREN!"_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::DOOM_TAIL_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"ABER DU HAST"_s, "KEINE GELEGEN-"_s, "HEIT MEHR,"_s, "DEINEN FEHLER"_s, "ZU BEREUEN."_s});
    return value;
}

const TypedArray<String>& SkullKeepCrystalConversation::DOOM_DEATH_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DAS LETZTE, WAS"_s, "DU SPÜRST, IST,"_s, "WIE DER NAME DES"_s, "BÖSEN DIR LEIB"_s, "UND SEELE VER-"_s, "BRENNT, WÄHREND"_s,
         "DIE SPLITTER DES"_s, "KRISTALLS DEINEN"_s, "KÖRPER ZER-"_s, "FETZEN..."_s});
    return value;
}

void SkullKeepCrystalConversation::_init(Vector2i player_position, bool has_shard) {
    _player_position = player_position;
    _has_shard = has_shard;
}

// Z. 2000: `PRINT"BENUTZE {9E}- WAS?{13}{05}":SYS5681` plus Z. 2010
// `PRINT"{C7}{9D}";`.
//
// Drei Teile, die der Port bis zum 2026-08-25 zu einem gelben
// `PROMPT` zusammengezogen hat (Abweichung Nr. 183):
//
// 1. `BENUTZE ` haengt OHNE eigenes `SYS5681` an die Cursorzeile der
//    Bewegungsschleife (Z. 105 `PRINT"{05}@{C7}{9D}";`) und ist weiss.
// 2. `- WAS?` steht in derselben Zeile, aber gelb (`{9E}`).
// 3. Erst `SYS5681` am Ende von Z. 2000 beginnt die Eingabezeile; die
//    vier Buchstaben stehen also DARUNTER, ab Spalte 0 -- anders als
//    im Dungeon (`twnm`/`twnp` Z. 5300), wo das Semikolon die
//    Aufforderung stehen laesst und die Buchstaben hinter ihr wachsen.
TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::start() {
    is_active = true;
    mode = Mode::AWAITING_ITEM;
    input_buffer = ""_s;
    shout_buffer = ""_s;
    outcome = Outcome::NONE;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, USE_HEADER));
    steps.append(LocationDialogueStep::coloured_append(USE_PROMPT, LocationDialogueStep::Role::HEADER));
    steps.append(LocationDialogueStep::cursor());
    return steps;
}

// Z. 2020-2030: vier Buchstaben, dann ausgewertet.
TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || mode != Mode::AWAITING_ITEM || input_buffer.length() >= USE_WORD_LENGTH) {
        return empty;
    }
    input_buffer += letter;
    if (input_buffer.length() < USE_WORD_LENGTH) {
        return empty;
    }
    String keyword = input_buffer;
    input_buffer = ""_s;
    return _process_item_keyword(keyword);
}

// Z. 2240-2260: freie Eingabe, DEL korrigiert, RETURN bestaetigt.
TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::handle_shout_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || mode != Mode::AWAITING_SHOUT) {
        return empty;
    }
    if (shout_buffer.length() >= LocationDialogueStep::TEXT_INPUT_DEFAULT_LENGTH) {
        return empty;
    }
    shout_buffer += letter.to_upper();
    return empty;
}

void SkullKeepCrystalConversation::handle_shout_backspace() {
    if (!is_active || mode != Mode::AWAITING_SHOUT) {
        return;
    }
    if (shout_buffer.length() > 0) {
        shout_buffer = shout_buffer.substr(0, shout_buffer.length() - 1);
    }
}

// Z. 2220: `IFU$=CHR$(13)ANDK>.` -- eine leere Eingabe wird ignoriert.
TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::handle_shout_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || mode != Mode::AWAITING_SHOUT || shout_buffer.is_empty()) {
        return steps;
    }
    String word = shout_buffer;
    shout_buffer = ""_s;
    return _resolve_shout(word);
}

TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::_process_item_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!ITEM_KEYWORDS().has(keyword)) {
        // Z. 2060.
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, " "_s));
        steps.append_array(LocationDialogueStep::coloured_lines(NO_SENSE_LINES(), NO_SENSE_COLOR));
        steps.append_array(_end_steps());
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, ITEM_KEYWORDS()[keyword].to<String>()));
    // Z. 2100.
    if (!_has_shard) {
        steps.append_array(LocationDialogueStep::coloured_lines(NO_SHARD_LINES(), NO_SHARD_COLOR));
        steps.append_array(_end_steps());
        return steps;
    }
    // Z. 2110.
    if (!(_player_position.x >= NEAR_X_MIN && _player_position.x <= NEAR_X_MAX && _player_position.y <= NEAR_Y_MAX)) {
        steps.append_array(LocationDialogueStep::coloured_lines(TOO_FAR_LINES(), TOO_FAR_COLOR));
        steps.append_array(_end_steps());
        return steps;
    }
    // Z. 2120.
    if (_player_position != CRYSTAL_POSITION) {
        steps.append_array(LocationDialogueStep::coloured_lines(WRONG_CELL_LINES(), WRONG_CELL_COLOR));
        steps.append_array(_end_steps());
        return steps;
    }
    // Z. 2130-2140.
    mode = Mode::AWAITING_SHOUT;
    steps.append_array(LocationDialogueStep::coloured_lines(RAISE_SHARD_LINES(), RAISE_SHARD_COLOR));
    steps.append_array(_wait_point_steps(true));
    // Z. 2138 endet auf `GOSUB990:PRINT"WAS RUFST DU,"` -- der Wartepunkt
    // druckt nichts und schaltet deshalb auch keine Farbe um.
    steps.append_array(LocationDialogueStep::coloured_lines(QUESTION_LINES(), RAISE_SHARD_COLOR));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::TEXT_INPUT));
    return steps;
}

// Z. 2300-2339 / 2400-2454 / 5000.
// Abweichung Nr. 277: die Schaedelfeste wartet mit `GOSUB990`, der
// Wartemarke in Zelle 2023 -- `twnq` kennt keine Zeile 960 und damit keinen
// Seitenumbruch mit Zeilenvorschub:
//
//   990 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE2023,32:POKE198,0
//
// Zeichengleich mit `twnj` Z. 4405/4505 (das Kartenspiel in Mubrak), wofuer
// der Port `wait_in_corner` schon hat. Betroffen sind alle acht
// Wartepunkte dieses Gespraechs: Z. 2138, 2306, 2320, 2332, 2339, 2440,
// 2446 und 2453.
Ref<LocationDialogueStep> SkullKeepCrystalConversation::_corner_wait_step() {
    Ref<LocationDialogueStep> step = LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT);
    step->wait_in_corner = true;
    return step;
}

TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::_wait_point_steps(bool print_follows) {
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>({_corner_wait_step()});
    Int blanks = print_follows ? WAIT_POINT_SCROLLS - 1 : WAIT_POINT_SCROLLS;
    for (Int _i = 0, i_end = blanks; _i < i_end; ++_i) {
        steps.append(LocationDialogueStep::blank());
    }
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::_resolve_shout(String word) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append_array(_coloured_block(SHOUT_INTRO_LINES(), SHOUT_COLOR));
    steps.append_array(_wait_point_steps(true));
    steps.append_array(LocationDialogueStep::coloured_lines(SHOUT_LOOK_LINES(), SHOUT_COLOR));
    // Z. 2314: `PRINT"{9E}%"A$"!%"` -- die eigene Antwort in Gelb.
    steps.append(LocationDialogueStep::coloured_line("\"%s!\""_s % word, SHOUT_ECHO_COLOR));
    steps.append_array(LocationDialogueStep::coloured_lines(SHOUT_DROP_LINES(), SHOUT_COLOR));
    // Z. 2320: Fehlschlag (Z. 2322) und Fluch (Z. 2428) drucken gleich in die
    // zweite geschobene Zeile, der Sieg nicht -- siehe unten.
    steps.append_array(_wait_point_steps(true));
    if (word == VICTORY_WORD) {
        outcome = Outcome::VICTORY;
        mode = Mode::CLOSED;
        is_active = false;
        // Z. 5010 beginnt mit `SYS5681` -- die zweite Zeile bleibt leer.
        steps.append(LocationDialogueStep::blank());
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    if (word == DOOM_WORD) {
        outcome = Outcome::DOOM;
        mode = Mode::CLOSED;
        is_active = false;
        // Z. 2401-2404: drei Stimmen gleichzeitig, unmittelbar hinter `HP=0`
        // -- der Fluch klingt VOR dem ersten Wort seines Textes.
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_CURSE_KILLS));
        // Abweichung Nr. 331: Z. 2430 beginnt mit `GOSUB999`
        // (`SYS5681:SYS5681`) -- eine Leerzeile zwischen "GETAN?" und
        // "DER NAME DES".
        steps.append_array(LocationDialogueStep::coloured_lines(DOOM_LINES().slice(0, 2), DOOM_COLOR));
        steps.append(LocationDialogueStep::blank());
        steps.append_array(LocationDialogueStep::coloured_lines(DOOM_LINES().slice(2), DOOM_COLOR));
        steps.append_array(_wait_point_steps(true));
        steps.append_array(LocationDialogueStep::coloured_lines(DOOM_TAIL_LINES(), DOOM_COLOR));
        steps.append_array(_wait_point_steps(true));
        steps.append_array(LocationDialogueStep::coloured_lines(DOOM_DEATH_LINES(), DOOM_COLOR));
        // Z. 2453 `...FETZEN...":GOSUB990`, dann Z. 2454 `GOTO13000` -- der
        // Port hatte diesen Wartepunkt nicht (Nr. 332).
        steps.append_array(_wait_point_steps(false));
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    // Z. 2322-2339: folgenlos, zurueck in die Bewegungsschleife.
    mode = Mode::CLOSED;
    is_active = false;
    steps.append_array(LocationDialogueStep::coloured_lines(FAILURE_LINES().slice(0, WRONG_WORD_EFFECT_AFTER_LINE), FAILURE_COLOR));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_WRONG_WORD));
    steps.append_array(LocationDialogueStep::coloured_lines(FAILURE_LINES().slice(WRONG_WORD_EFFECT_AFTER_LINE), FAILURE_COLOR));
    steps.append_array(_wait_point_steps(true));
    steps.append_array(LocationDialogueStep::coloured_lines(FAILURE_TAIL_LINES(), FAILURE_COLOR));
    // Z. 2339 `...ERZDÄMONS...":GOSUB990:GOTO100` -- der Port hatte diesen
    // Wartepunkt nicht (Nr. 332).
    steps.append_array(_wait_point_steps(false));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// Ein Abschnitt in EINER Farbe, mit der Leerzeile davor -- nur fuer Z. 2300
// `PRINT" {13}":SYS5681:SYS5681:PRINT"{9F}DER SPLITTER"`: zwei Vorschuebe,
// der zweite ist die Zeile selbst.
//
// Die fuenf Antworten auf `BENUTZE - WAS?` (Z. 2060/2102/2112/2122/2130)
// haben dagegen je nur EIN `SYS5681` vor dem ersten `PRINT` und stehen
// direkt unter der Eingabezeile -- am Original gemessen (Abweichung
// Nr. 333). Bis dahin liefen auch sie hier durch.
TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::_coloured_block(Array lines, Int petscii_code) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(LocationDialogueStep::coloured_lines(lines, petscii_code));
    return steps;
}

// Z. 2060/2102/2114/2124 kehren alle mit GOTO100 in die Bewegungsschleife
// zurueck. Dort setzt Z. 105 `SYS5681:PRINT"{05}@{C7}{9D}";` die
// Cursorzeile mit EINEM Vorschub -- keine Leerzeile davor (gemessen,
// Abweichung Nr. 333; der Port hatte eine).
TypedArray<Ref<LocationDialogueStep>> SkullKeepCrystalConversation::_end_steps() {
    mode = Mode::CLOSED;
    is_active = false;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

static const ClassBinder<SkullKeepCrystalConversation> binder_SkullKeepCrystalConversation(
    "SkullKeepCrystalConversation", "res://scripts/locations/skull_keep_crystal_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &SkullKeepCrystalConversation::is_active);
        c.field("mode", &SkullKeepCrystalConversation::mode);
        c.field("input_buffer", &SkullKeepCrystalConversation::input_buffer);
        c.field("outcome", &SkullKeepCrystalConversation::outcome);
        c.method("start", &SkullKeepCrystalConversation::start);
        c.method("handle_letter", &SkullKeepCrystalConversation::handle_letter);
    });

}  // namespace ddd
