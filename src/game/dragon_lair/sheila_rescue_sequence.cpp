#include "game/dragon_lair/sheila_rescue_sequence.h"

namespace ddd {

const Dictionary& SheilaRescueSequence::WAIT_SECONDS_BY_LOOP() {
    static const Dictionary value = dict({{"300"_s, 0.3512}, {"300J"_s, 0.4515}, {"500"_s, 0.5445}, {"600"_s, 0.6420}, {"800"_s, 0.8445}});
    return value;
}

void SheilaRescueSequence::_init() {
    _steps = _build_steps();
}

void SheilaRescueSequence::start() {
    _cursor = 0;
}

bool SheilaRescueSequence::is_active() {
    return _cursor >= 0 && _cursor < _steps.size();
}

bool SheilaRescueSequence::is_finished() {
    return _cursor >= _steps.size();
}

Int SheilaRescueSequence::current_step_kind() {
    if (!is_active()) {
        return StepKind::TEXT;
    }
    return _steps[_cursor]->kind;
}

TypedArray<String> SheilaRescueSequence::current_lines() {
    if (!is_active()) {
        return TypedArray<String>();
    }
    return _steps[_cursor]->lines;
}

// Abweichung Nr. 329, am Original gemessen: jeder Textblock endet auf
// `GOSUB900` (Wartepunkt) -- AUSSER dem ersten. Z. 6021 druckt
// "BEFREIEN!" und laeuft ohne Tastendruck in die Animation (Z. 6022).
bool SheilaRescueSequence::current_waits_for_key() {
    return is_active() && _steps[_cursor]->kind == StepKind::TEXT && _cursor > 0;
}

// Ein Textblock, der NICHT direkt hinter einem anderen Textblock steht,
// beginnt mit einer Leerzeile: Z. 6020 `SYS5681:SYS5681` vor dem ersten,
// und hinter jeder Animation das `SYS5681` vor dem ersten `PRINT`, das zur
// Leerzeile des vorangegangenen Wartepunkts noch eine zweite setzt
// (gemessen: "IDEE...%" / leer / leer / "DIE PRINZESSIN").
bool SheilaRescueSequence::current_starts_with_blank_line() {
    if (!is_active() || _steps[_cursor]->kind != StepKind::TEXT) {
        return false;
    }
    return _cursor == 0 || _steps[_cursor - 1]->kind == StepKind::ANIMATION;
}

String SheilaRescueSequence::current_frame_block() {
    return is_active() ? _steps[_cursor]->frame_block : ""_s;
}

// Die Warteschleife hinter dem `index`-ten Bild des Blocks, in Sekunden.
double SheilaRescueSequence::current_tick_seconds(Int index) {
    return WAIT_SECONDS_BY_LOOP()[_steps[_cursor]->wait_loops[index]].to<double>() + STEP_PRINT_SECONDS;
}

// Die Wartezeit des aktuellen Schritts in Sekunden (Nr. 240.4) -- Summe
// seiner ausgezaehlten Original-Warteschleifen, sonst der alte Weg.
// Die Warteschleifen-Schluessel des aktuellen Schritts (Nr. 240.5) --
// fuer Tests, die die NEXT-Formen zaehlen.
TypedArray<String> SheilaRescueSequence::current_wait_loops() {
    if (!is_active()) {
        return TypedArray<String>();
    }
    return _steps[_cursor]->wait_loops;
}

// Die Pause vor dem ersten Bild des aktuellen Blocks (Nr. 340).
double SheilaRescueSequence::current_lead_seconds() {
    if (!is_active()) {
        return 0.0;
    }
    return _steps[_cursor]->lead_seconds();
}

double SheilaRescueSequence::current_duration_seconds() {
    if (!is_active()) {
        return ANIMATION_STEP_DELAY_SECONDS;
    }
    return _steps[_cursor]->duration_seconds();
}

// Die Klaenge des aktuellen Schritts, leer ausserhalb der Sequenz.
TypedArray<String> SheilaRescueSequence::current_sound_event_ids() {
    if (!is_active()) {
        return TypedArray<String>();
    }
    return _steps[_cursor]->sound_event_ids;
}

// Eine Folge aus `count` gleichen Ereignissen.
TypedArray<String> SheilaRescueSequence::_repeat(String event_id, Int count) {
    TypedArray<String> events;
    for (Int index = 0, index_end = count; index < index_end; ++index) {
        events.append(event_id);
    }
    return events;
}

// Rueckt genau einen Schritt vor, unabhaengig davon, ob TEXT oder
// ANIMATION -- der Controller entscheidet vorher, WANN advance() fuer
// welchen Schritttyp aufgerufen wird (Tastendruck vs. Timer).
void SheilaRescueSequence::advance() {
    if (_cursor < 0) {
        return;
    }
    _cursor += 1;
}

TypedArray<Ref<SheilaRescueSequence::Step>> SheilaRescueSequence::_build_steps() {
    TypedArray<Ref<SheilaRescueSequence::Step>> steps;
    // Z. 6020/6021.
    steps.append(
        make<SheilaRescueSequence::Step>(StepKind::TEXT, array_of<String>({"DU KANNST JETZT"_s, "DIE PRINZESSIN"_s, "BEFREIEN!"_s})));
    // Block E (Ketten-Loesen): 16 SYS30010-Einzelschritte live per
    // Breakpoint bestaetigt, reine Figuren-Icon-Laufbewegung (siehe
    // Analyse Abschnitt 11).
    //
    // Die Klaenge sind aus dem Quelltext ausgezaehlt und decken sich mit
    // dieser Messung: Z. 6024 laeuft (bei der ueblichen Ausgangsspalte)
    // fuenfmal, 6026 dreimal, 6028/6030 je einmal -- dann bricht die erste
    // Fessel (Z. 6032, `GOSUB30052`). Danach 6034 einmal, 6036 zweimal,
    // 6038 einmal, die zweite Fessel (Z. 6040), zuletzt 6042 und 6044.
    // Macht 16 Schritte und dazwischen zwei Fesseln.
    TypedArray<String> block_e = _repeat(SOUND_WALK_TO_PRINCESS, 10);
    block_e.append(SOUND_SHACKLE_BREAKS);
    block_e.append_array(_repeat(SOUND_WALK_TO_PRINCESS, 4));
    block_e.append(SOUND_SHACKLE_BREAKS);
    block_e.append_array(_repeat(SOUND_WALK_TO_PRINCESS, 2));
    // Die Wartepunkte des Blocks, Zeile fuer Zeile (Nr. 240.4/240.5):
    //   6024 x5 NEXT | 6026 x3 NEXTJ,I | 6028 NEXT
    //   6030 800 | 6032 500 (Fessel) | 6034 300 | 6036 x2 NEXTJ,I
    //   6038 800 | 6040 500 (Fessel) | 6042 600 | 6044 500
    // Zusammen 18 Wartepunkte, je Bild einer, mit vier Laengen und in
    // zwei NEXT-Formen.
    TypedArray<String> wait_e = array_of<String>(
        {"300"_s, "300"_s, "300"_s, "300"_s, "300"_s, "300J"_s, "300J"_s, "300J"_s, "300"_s, "800"_s, "500"_s, "300"_s, "300J"_s, "300J"_s,
         "800"_s, "500"_s, "600"_s, "500"_s});
    steps.append(make<SheilaRescueSequence::Step>(StepKind::ANIMATION, TypedArray<String>(), "free"_s, block_e, wait_e));
    // Z. 6050-6096: das Gespraech mit der Prinzessin, DREIZEHN Wartepunkte.
    // Jeder `GOSUB900` ist einer -- der Spieler blaettert dreizehnmal
    // weiter, nicht zweimal (Abweichung Nr. 118).
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"DIE PRINZESSIN"_s, "FÄLLT DIR FREU-"_s, "DESTRAHLEND UM"_s, "DEN HALS UND"_s, "SAGT: \"ICH DANKE"_s,
                                 "DIR! DU HAST"_s, "MICH ERRETTET."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"WIE KOMMT ES"_s, "NUR, DASS ES DIR"_s, "GELUNGEN IST,"_s, "DEN SCHRECKLI-"_s, "CHEN DRACHEN ZU"_s,
                                 "TÖTEN? DIE"_s, "BESTEN SOLDATEN"_s, "MEINES VATERS"_s, "HABEN VERSAGT.\""_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"DU ERZÄHLST IHR"_s, "DEINE GESCHICHTE"_s, "UND DAS, WAS DU"_s, "BISHER WEISST"_s, "UND WAS DU VOR-"_s,
                                 "HAST. SIE BLICKT"_s, "DICH STAUNEND AN"_s, "UND SAGT DANN:"_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"\"VIELLEICHT KANN"_s, "ICH DIR HELFEN."_s, "DER LINDWURM"_s, "SPRACH OFT DURCH"_s, "SEINE GEDANKEN"_s,
                                 "ZU MIR, TEILS UM"_s, "SICH AN MEINER"_s, "ANGST ZU WEIDEN,"_s, "TEILS AUS REINER"_s, "LANGEWEILE."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"EINMAL ERZÄHLTE"_s, "ER MIR, DASS ER"_s, "EINEN WUNDERBAR"_s, "FUNKELNDEN KRIS-"_s, "TALLSPLITTER GE-"_s,
                                 "FUNDEN HABE, DER"_s, "IM GRAS LAG."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT,
            array_of<String>({"DA DRACHEN ALLES"_s, "SAMMELN, WAS"_s, "GLÄNZT UND FUN-"_s, "KELT, HAT ER"_s, "IHN MITGENOMMEN."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"ER HAT IHN IN"_s, "SEINE SCHATZ-"_s, "HÖHLE GEBRACHT."_s, "ER BEWAHRT SEI-"_s, "NE SCHÄTZE NÄM-"_s,
                                 "LICH NICHT HIER"_s, "AUF, SONDERN ER"_s, "VERSTECKT SIE IN"_s, "EINER HÖHLE."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"DIE HÖHLE LIEGT"_s, "IN EINER TIEFEN"_s, "SCHLUCHT AM SÜD-"_s, "ZIPFEL DES KON-"_s, "TINENTES. ES"_s,
                                 "SOLL EIN TIEFES"_s, "LABYRINTH SEIN,"_s, "DAS VON MONSTERN"_s, "BEVÖLKERT IST."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"AN SEINER TIEF-"_s, "STEN STELLE IST"_s, "EINE GEHEIMTÜR"_s, "VERSTECKT. DIESE"_s, "TÜR HAT MAGISCHE"_s,
                                 "EIGENSCHAFTEN."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT,
            array_of<String>(
                {"NUR DER DRACHE"_s, "KONNTE SIE ÖFF-"_s, "NEN. KAM ER IN"_s, "IHRE NÄHE, ER-"_s, "SCHIEN EIN"_s, "SCHLÜSSELLOCH."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT,
            array_of<String>(
                {"VIELLEICHT RE-"_s, "AGIERT SIE JA"_s, "AUCH AUF DEINE"_s, "MAGISCHE RÜSTUNG"_s, "AUS DRACHEN-"_s, "SCHUPPEN."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"JEDENFALLS ÖFF-"_s, "NETE SICH DIE"_s, "TÜR SOBALD DAS"_s, "UNTIER EINE SEI-"_s, "NER KRALLEN IN"_s,
                                 "DAS SCHLÜSSEL-"_s, "LOCH SCHOB."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>({"WARTE MAL EINEN"_s, "MOMENT, MIR"_s, "KOMMT DA EINE"_s, "IDEE...\""_s})));
    // Block H, erste Haelfte (Z. 6100-6102): der Weg zur Pranke, drei
    // SYS30010-Einzelschritte. Im Original steht der Text der Z. 6103-6106
    // ZWISCHEN den beiden Haelften -- vorher lagen hier alle sechs Ticks
    // am Stueck und der Text dahinter (Abweichung Nr. 118).
    // Z. 6100 (300), 6101 (300), 6102 (500) -- die letzte ist laenger.
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::ANIMATION, TypedArray<String>(), "fetch"_s, _repeat(SOUND_FETCHES_CLAW, 3),
            array_of<String>({"300"_s, "300"_s, "500"_s})));
    // Z. 6096 `…IDEE...%":GOSUB900:FORI=0TO800:NEXT` -- nach der Taste.
    steps[steps.size() - 1]->lead_wait_loop = "800"_s;
    // Z. 6103-6106.
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"DIE PRINZESSIN"_s, "MACHT SICH AN"_s, "DER PRANKE DES"_s, "DRACHEN ZU"_s, "SCHAFFEN UND"_s,
                                 "TRENNT EINE"_s, "SEINER KRALLEN"_s, "AB..."_s})));
    // Block H, zweite Haelfte (Z. 6107-6109): der Rueckweg mit der Kralle.
    // Z. 6107/6108/6109 -- dreimal 300, hier stimmt der alte Grundtakt.
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::ANIMATION, TypedArray<String>(), "return"_s, _repeat(SOUND_RETURNS_WITH_CLAW, 3),
            array_of<String>({"300"_s, "300"_s, "300"_s})));
    // Z. 6106 `…AB...":GOSUB900:FORI=1TO500:NEXT` -- 500 statt 501
    // Durchlaeufe, 0,1 % kuerzer als die gemessene 0TO500; im Rahmen der
    // Messung (ein Jiffy auf 50 Laeufe) dieselbe Zahl.
    steps[steps.size() - 1]->lead_wait_loop = "500"_s;
    // Z. 6110-6124: der Abschied, fuenf Wartepunkte.
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"DIE PRINZESSIN"_s, "REICHT DIR DIE"_s, "DRACHENKRALLE"_s, "UND SAGT:"_s, "\"HIER, BENUTZE"_s,
                                 "DAS ALS SCHLÜS-"_s, "SEL FÜR DIE"_s, "MAGISCHE TÜR."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"ICH KEHRE NUN"_s, "ZURÜCK INS"_s, "SCHLOSS. ICH"_s, "LEIHE MIR DAZU"_s, "DIE FEUERECHSE"_s,
                                 "AUS. KEINE"_s, "ANGST, ICH"_s, "SCHICKE SIE WIE-"_s, "DER HIERHER"_s, "ZURÜCK."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>(
                                {"KOMM DOCH AUCH"_s, "MAL ZUM SCHLOSS."_s, "MEIN VATER, DER"_s, "KÖNIG, WIRD DICH"_s, "FÜR MEINE RET-"_s,
                                 "TUNG SICHER"_s, "REICH BELOHNEN."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT,
            array_of<String>({"UND DANN GEHE"_s, "DEN SPLITTER"_s, "HOLEN UND RETTE"_s, "UNSERE WELT."_s, "VIEL GLÜCK!\""_s})));
    // Block K (Abflug): die Prinzessin geht zum Hoehlenausgang hinaus.
    // Z. 6130 x3, 6132, 6133, 6134.
    // 6130 laeuft dreimal mit NEXTJ,I, 6132/6133/6134 je einmal mit
    // schlichtem NEXT (Nr. 240.5).
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::ANIMATION, TypedArray<String>(), "depart"_s, _repeat(SOUND_PRINCESS_DEPARTS, 6),
            array_of<String>({"300J"_s, "300J"_s, "300J"_s, "300"_s, "300"_s, "300"_s})));
    // Z. 6126 `GOSUB900:PRINTLEFT$(D$,14)SPC(15);:FORI=0TO500:NEXT`.
    steps[steps.size() - 1]->lead_wait_loop = "500"_s;
    // Z. 6134-6138.
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT,
            array_of<String>({"DIE PRINZESSIN"_s, "IST FORT. DAS"_s, "FLÜGELSCHLAGEN"_s, "DER FEUERECHSE"_s, "ENTFERNT SICH..."_s})));
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::TEXT, array_of<String>({"MINUTEN SPÄTER"_s, "IST DAS TIER"_s, "WIEDER ZURÜCK"_s, "UND WARTET AUF"_s, "DICH..."_s})));
    // Block M: die SPIELERFIGUR (`{05}` weiss, Zeichen YZ/ÄÖ) verlaesst die
    // Hoehle auf demselben Weg. Z. 6140, 6141 x3, 6142, 6143, 6144.
    // 6140 NEXT, 6141 dreimal NEXTJ,I, 6142/6143/6144 je NEXT.
    steps.append(
        make<SheilaRescueSequence::Step>(
            StepKind::ANIMATION, TypedArray<String>(), "leave"_s, _repeat(SOUND_FIRE_LIZARD_RETURNS, 7),
            array_of<String>({"300"_s, "300J"_s, "300J"_s, "300J"_s, "300"_s, "300"_s, "300"_s})));
    return steps;
}

static const ClassBinder<SheilaRescueSequence> binder_SheilaRescueSequence(
    "SheilaRescueSequence", "res://scripts/dragon_lair/sheila_rescue_sequence.gd", [](ClassInfo& c) {
        c.method("start", &SheilaRescueSequence::start);
        c.method("is_active", &SheilaRescueSequence::is_active);
        c.method("current_step_kind", &SheilaRescueSequence::current_step_kind);
    });

void SheilaRescueSequence::Step::_init(
    Int step_kind, TypedArray<String> step_lines, String step_frame_block, TypedArray<String> step_sounds,
    TypedArray<String> step_wait_loops) {
    kind = step_kind;
    lines = step_lines;
    frame_block = step_frame_block;
    sound_event_ids = step_sounds;
    wait_loops = step_wait_loops;
}

double SheilaRescueSequence::Step::lead_seconds() {
    if (lead_wait_loop.is_empty()) {
        return 0.0;
    }
    return to_float(SheilaRescueSequence::WAIT_SECONDS_BY_LOOP().get(lead_wait_loop, 0.0));
}

double SheilaRescueSequence::Step::duration_seconds(Int first_tick) {
    double total = 0.0;
    for (String loop_key : wait_loops.slice(first_tick)) {
        total += to_float(SheilaRescueSequence::WAIT_SECONDS_BY_LOOP().get(loop_key, SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS));
    }
    return total;
}

static const ClassBinder<SheilaRescueSequence::Step> binder_SheilaRescueSequence_Step("SheilaRescueSequence::Step", "", [](ClassInfo& c) {
    c.field("kind", &SheilaRescueSequence::Step::kind);
    c.field("lines", &SheilaRescueSequence::Step::lines);
    c.field("sound_event_ids", &SheilaRescueSequence::Step::sound_event_ids);
    c.method("lead_seconds", &SheilaRescueSequence::Step::lead_seconds);
    c.method("duration_seconds", &SheilaRescueSequence::Step::duration_seconds, [] { return array({0}); });
});

}  // namespace ddd
