#include "game/audio/sid_effect_renderer.h"

#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_envelope_generator.h"
#include "game/audio/sid_envelope_table.h"
#include "game/audio/sid_expression_evaluator.h"

namespace ddd {

SidEffectRenderer::SidEffectRenderer() {
    _evaluator = make<SidExpressionEvaluator>();
}

const Dictionary& SidEffectRenderer::MEASURED_STATEMENT_SECONDS() {
    static const Dictionary value = dict({{"9^40"_s, 0.0946}});
    return value;
}

// Setzt einen festen Zufallsstrom -- fuer Tests, die eine gewuerfelte Tonhoehe
// (`40+FNR(50)`) reproduzierbar brauchen.
void SidEffectRenderer::set_rng(Ref<RandomNumberGenerator> rng) {
    _rng = rng;
}

// Eine einzelne Katalogzeile. Der Einzelfall von render_sequence().
// `initial_variables` belegt BASIC-Variablen vor, die der Katalog nicht
// kennen kann, weil sie beim AUFRUFER stehen. Beispiel: `twnd` Z. 1035
// blitzt mit `K=Z-K`, aber `Z` kommt aus Z. 1033 (`Z=5`, Entgiften) oder
// Z. 1039 (`Z=18`, Regenerieren) -- dieselbe Klangzeile, zwei Farbenpaare.
// Siehe Abweichung Nr. 148.
Ref<SidEffectRenderResult> SidEffectRenderer::render(Dictionary effect, Dictionary initial_variables) {
    return render_sequence(array({effect}), initial_variables);
}

// Mehrere Katalogzeilen als EIN Klang.
//
// Das Original verteilt einen Klang oft ueber zwei oder drei BASIC-Zeilen:
// die erste setzt Huellkurve und Gate, die naechste faehrt die Tonhoehe hoch
// (`twnd` Z. 1034/1035 -- die Heilerbehandlung). Manchmal andersherum, die
// Tonhoehe zuerst und das Gate danach (`twnq` Z. 630/632). Zeile fuer Zeile
// gerendert ergibt beides nichts: die eine Haelfte hat keine Frequenz, die
// andere kein Gate.
//
// Deshalb laufen Registerstand, Zeitzeiger, Frequenzstufen, Blitze und
// Gate-Enden hier durch ALLE Zeilen der Folge, statt bei jeder neu
// anzufangen. Welche Zeilen zusammengehoeren, entscheidet nicht diese Klasse,
// sondern der Katalog (`sequence` im Eintrag, gerechnet von
// tools/extract_sound_effects.py aus dem Kontrollfluss des Treibers).
Ref<SidEffectRenderResult> SidEffectRenderer::render_sequence(Array effects, Dictionary initial_variables) {
    Ref<SidEffectRenderResult> result = make<SidEffectRenderResult>();
    last_error = ""_s;
    if (effects.is_empty()) {
        result->errors.append("Leere Klangfolge"_s);
        last_error = result->errors[0];
        return result;
    }
    Dictionary first = effects[0].to<Dictionary>();
    result->effect_id = to_string(first.get("effect_id"_s, ""_s));
    for (Variant entry : effects) {
        if (!entry.to<Dictionary>().has("raw_line"_s)) {
            result->errors.append("Katalogeintrag ohne raw_line: %s"_s % to_string(entry.to<Dictionary>().get("effect_id"_s, "?"_s)));
            last_error = result->errors[0];
            return result;
        }
    }
    _strokes = Dictionary();
    Dictionary registers = _initial_registers(first, result);
    Dictionary timeline = _empty_timeline(registers, first);
    // Vorbelegte Variablen gelten ab der ersten Zeile der Folge.
    for (Variant name : initial_variables.keys()) {
        timeline["variables"_s].to<Dictionary>().set(to_string(name), to_float(initial_variables[name]));
    }
    for (Variant entry : effects) {
        Dictionary effect = entry.to<Dictionary>();
        TypedArray<Int> resolved_pokes = _apply_static_pokes(effect, registers, result);
        _accumulate_timeline(effect, registers, resolved_pokes, timeline, result);
    }
    if (result->has_errors()) {
        last_error = result->errors[0];
        return result;
    }
    result->flash_steps = timeline["flashes"_s].to<TypedArray<Dictionary>>();
    result->sweep_seconds = timeline["duration_seconds"_s].to<double>();
    double duration = timeline["duration_seconds"_s].to<double>();
    TypedArray<Dictionary> voices = _prepare_voices(registers, duration, timeline["gate_off_seconds"_s].to<Dictionary>(), result);
    for (Dictionary voice : voices) {
        voice.set(
            "oscillator_start_seconds"_s,
            to_float(timeline["oscillator_start_seconds"_s].to<Dictionary>().get(to_int(voice["voice"_s]), 0.0)));
        _attach_strokes(voice);
    }
    if (voices.is_empty()) {
        // Kein Fehler: Fortsetzungszeilen (kind "register_only") setzen nur
        // Register und erzeugen bewusst keinen Ton.
        result->duration_seconds = duration;
        return result;
    }
    duration = maxf(duration, _longest_voice_duration(voices));
    // Die Obergrenze gilt stehenbleibenden Toenen. Eine Folge einzelner
    // Anschlaege endet von selbst und darf laenger sein (`twne` Z. 1162:
    // acht Schlaege, im Mittel 7,6 s).
    double limit = _strokes.is_empty() ? MAX_DURATION_SECONDS : maxf(MAX_DURATION_SECONDS, duration);
    duration = clampf(duration, MIN_DURATION_SECONDS, limit);
    result->duration_seconds = duration;
    result->stream = _synthesize(voices, timeline["frequency_steps"_s].to<Dictionary>(), registers, duration);
    for (Dictionary voice : voices) {
        _describe_frequency_range(
            voice["summary"_s].to<Dictionary>(),
            invoke(timeline["frequency_steps"_s], "get"_s, to_int(voice["voice"_s]), Array()).to<Array>());
        result->voices.append(voice["summary"_s].to<Dictionary>());
    }
    return result;
}

// Bei einem Sweep gibt es keine EINE Tonhoehe. Ohne Spanne stuende im Bericht
// der Registerstand 0 -- also "0 Hz" fuer einen Effekt, der hoerbar rampt.
void SidEffectRenderer::_describe_frequency_range(Dictionary summary, Array steps) {
    Int lowest = 255;
    Int highest = 0;
    for (Variant entry : steps) {
        Int value = to_int(entry.to<Dictionary>()["value"_s]);
        if (value <= 0) {
            // Der Anfangswert 0 ist der Zustand nach SYS6041, keine Tonhoehe.
            continue;
        }
        lowest = mini(lowest, value);
        highest = maxi(highest, value);
    }
    if (highest == 0) {
        return;
    }
    summary.set("frequency_hz"_s, frequency_hz(highest));
    summary.set("frequency_hz_low"_s, frequency_hz(lowest));
    summary.set("frequency_hz_high"_s, frequency_hz(highest));
    summary.set("frequency_is_swept"_s, lowest != highest);
    summary.set("noise_shift_rate_hz"_s, noise_shift_rate_hz(highest));
}

// Ausgangszustand der Register. SYS6041 nullt $D400-$D40D, also Stimme 1 und 2
// vollstaendig -- danach ist jeder nicht gesetzte Wert nachweislich 0.
// Ohne SYS6041 ist die Zeile eine Fortsetzung; der Vorzustand steht dann in
// einer frueheren Zeile und ist hier nicht bekannt.
Dictionary SidEffectRenderer::_initial_registers(Dictionary effect, Ref<SidEffectRenderResult> result) {
    Dictionary registers = dict({{1, _empty_voice_registers()}, {2, _empty_voice_registers()}, {3, _empty_voice_registers()}});
    if (!truthy(effect.get("resets_voices"_s, false))) {
        result->warnings.append(
            "Kein SYS6041 in dieser Zeile -- Registerstand aus einer frueheren Zeile "_s
            + "unbekannt, alles Nichtgesetzte wird als 0 angenommen."_s);
    }
    return registers;
}

Dictionary SidEffectRenderer::_empty_voice_registers() {
    return dict(
        {{REGISTER_FREQ_LO, 0},
         {REGISTER_FREQ_HI, 0},
         {REGISTER_PULSE_LO, 0},
         {REGISTER_PULSE_HI, 0},
         {REGISTER_CONTROL, 0},
         {REGISTER_ATTACK_DECAY, 0},
         {REGISTER_SUSTAIN_RELEASE, 0}});
}

// Wendet die Pokes ausserhalb jeder Schleife an und gibt die aufgeloesten Werte
// in Zeilenreihenfolge zurueck.
//
// Die Rueckgabe ist kein Beiwerk: ein Drittel der Klangstellen wuerfelt die
// Tonhoehe (`40+FNR(50)`). Wuerde die Zeitachse denselben Ausdruck ein zweites
// Mal auswerten, klaenge der Effekt auf einer anderen Frequenz, als der
// Ergebnisbericht ausweist -- ein Fehler, den kein Test bemerkt, weil beide
// Werte fuer sich genommen im gueltigen Bereich liegen.
// Ein Registerschreibzugriff auf den simulierten SID -- mit der
// Steuerbyte-Sonderregel aus _apply_static_pokes().
//
// Ausgelagert, seit auch der SCHLEIFENRUMPF Register schreiben darf: die
// beiden Trainingsschleifen (`twnc` 1080/1081, `twnf` 1114/1115) setzen
// Steuerbyte und Huellkurve hinter dem `FOR`, und `twnj` 4140 gatet in
// jedem Durchlauf neu an. Wer diese Schreibzugriffe verwirft, hat am Ende
// eine Stimme ohne Wellenform -- und rendert Stille.
void SidEffectRenderer::_write_register(Dictionary registers, Int voice, String register_, Int value) {
    if (value < 0) {
        return;
    }
    if (!registers.has(voice) || !truthy(invoke(registers[voice], "has"_s, register_))) {
        return;
    }
    // Steuerbyte: der ERSTE Schreibzugriff mit gesetztem Gate gewinnt; ein
    // spaeteres Abgaten ist der Ausklang, kein Widerruf. Herleitung samt
    // Belegen in _apply_static_pokes().
    if (register_ == REGISTER_CONTROL) {
        Int current = to_int(registers[voice][register_]);
        if ((current & 0x01) != 0 && (value & 0x01) == 0) {
            registers[voice].set(register_, (value & 0x0E) | 0x01 | ((current | value) & 0xF0));
            return;
        }
    }
    registers[voice].set(register_, value);
}

TypedArray<Int> SidEffectRenderer::_apply_static_pokes(Dictionary effect, Dictionary registers, Ref<SidEffectRenderResult> result) {
    TypedArray<Int> resolved;
    for (Variant entry : each<Variant>(effect.get("static_pokes"_s, Array()))) {
        Dictionary poke = entry.to<Dictionary>();
        if (!poke.has("voice"_s)) {
            continue;
        }
        Int voice = to_int(poke["voice"_s]);
        String register_ = to_string(poke.get("register"_s, ""_s));
        Int value = _evaluate(to_string(poke.get("expression"_s, ""_s)), Dictionary(), result);
        resolved.append(value);
        if (value < 0) {
            continue;
        }
        if (!registers.has(voice) || !truthy(invoke(registers[voice], "has"_s, register_))) {
            continue;
        }
        // Steuerbyte: der ERSTE Schreibzugriff mit gesetztem Gate gewinnt.
        //
        // `twna` Z. 58 (Kampfbeginn) gated zu Beginn auf (33) und am
        // Zeilenende wieder ab (32), damit die Release-Phase einsetzt. Wer nur
        // den Endstand betrachtet, sieht ein geloeschtes Gate und rendert
        // STILLE -- so war es, bis eine Tonaufnahme des Originals den
        // fehlenden Klang zeigte. Das Abgaten ist kein Widerruf des Tones,
        // sondern sein Ausklang; wann es passiert, traegt die Zeitachse.
        if (register_ == REGISTER_CONTROL) {
            Int current = to_int(registers[voice][register_]);
            if ((current & 0x01) != 0 && (value & 0x01) == 0) {
                // Das Gate bleibt an -- der Ton wird nicht widerrufen, er
                // klingt aus. Die uebrigen Bits gelten aber SEHR WOHL, denn
                // sie beschreiben die Release-Phase:
                //
                //   Wellenform   VEREINIGUNG beider Schreibzugriffe. `twnd`
                //     Z. 1036 loescht das Steuerbyte ganz (`POKES+4,0`) --
                //     der Heilerklang haette danach gar keine Wellenform
                //     mehr. `twnm` Z. 5530 gated umgekehrt mit Steuerbyte 13
                //     an (TEST+Ring+Gate, KEIN Wellenformbit) und waehlt die
                //     Wellenform erst beim Abgaten (32 = Saegezahn). Beide
                //     Male klingt, was IRGENDWANN waehrend des Tones
                //     ausgewaehlt war.
                //   TEST/Ring   vom Abgaten, denn nur der Endzustand steht
                //     waehrend des Ausklangs an. `twnm` Z. 5530 loescht damit
                //     sein TEST-Bit, das den Oszillator sonst anhielte.
                //
                // Das ist eine Naeherung: der Renderer kennt EINE Wellenform
                // je Stimme und Klang, nicht ihren Verlauf. Sie ist an dieser
                // Stelle belegt -- `twnm_l5530` galt bis heute als "zu Recht
                // stumm, das Original macht nichts hoerbar", und der echte
                // SID spielt sie: 0,68 s bei 12,4 % Spitze, in zwei
                // unabhaengigen Durchgaengen auf 0,1 % gleich gemessen.
                registers[voice].set(register_, (value & 0x0E) | 0x01 | ((current | value) & 0xF0));
                continue;
            }
        }
        registers[voice].set(register_, value);
    }
    return resolved;
}

// Baut die Zeitachse: wann welches Register welchen Wert bekommt, und wann der
// Bildschirm blitzt. Beides aus derselben Quelle, damit es nicht auseinander
// laeuft.
// Der leere Zeitstrahl vor der ersten Zeile.
//
// `gate_off` haelt den Zeitpunkt, an dem eine Stimme wieder abgegatet wird --
// Beginn der Release-Phase. Fehlt der Eintrag, bleibt das Gate an (der
// Regelfall: im Original beendet dann erst der naechste SYS6041 den Ton).
Dictionary SidEffectRenderer::_empty_timeline(Dictionary registers, Dictionary first) {
    Dictionary frequency_steps;
    for (Variant voice : registers.keys()) {
        frequency_steps.set(voice, array({dict({{"time_seconds"_s, 0.0}, {"value"_s, to_int(registers[voice][REGISTER_FREQ_HI])}})}));
    }
    // Ab schema_version 2 fuehren die Zeilenereignisse die Frequenz. Der
    // Anfangswert ist dann der Zustand NACH SYS6041 -- also 0 --, nicht der
    // Endstand der Register: ein `POKES+1` hinter einer Schleife darf nicht
    // rueckwirkend schon zu Beginn gelten.
    if (!first.get("line_events"_s, Array()).to<Array>().is_empty()) {
        for (Variant voice : frequency_steps.keys()) {
            frequency_steps[voice][0].to<Dictionary>().set("value"_s, 0);
        }
    }
    return dict(
        {{"frequency_steps"_s, frequency_steps},
         {"flashes"_s, TypedArray<Dictionary>()},
         {"duration_seconds"_s, 0.0},
         {"gate_off_seconds"_s, Dictionary()},  // Nr. 347: ab wann der Oszillator einer Stimme laeuft -- nur gesetzt,
                                                // wenn sie mit Testbit oder ohne Wellenform angeschlagen und erst
                                                // spaeter freigegeben wird (twnm Z. 5530/5532). Dazu das zuletzt
                                                // geschriebene Steuerbyte je Stimme, wie es im Chip steht.

         {"oscillator_start_seconds"_s, Dictionary()},
         {"live_control"_s, Dictionary()},  // BASIC-Variablen der Folge. Sie leben laenger als eine Zeile und
                                            // laenger als ein Schleifendurchlauf: `twnb` Z. 1004 setzt `K=7`,
                                            // Z. 1005 kippt es in jedem Durchlauf mit `K=10-K`. Genau dieses
                                            // Weitertragen macht die Rampe aus -- ein je Durchlauf frisch
                                            // angelegtes Woerterbuch ergaebe immer denselben Wert.

         {"variables"_s, Dictionary()}});
}

// Haengt EINE Katalogzeile an den laufenden Zeitstrahl an. `timeline` wird
// dabei veraendert -- genau das ist der Punkt: in einer Folge fuehren die
// spaeteren Zeilen den Zustand der frueheren weiter.
void SidEffectRenderer::_accumulate_timeline(
    Dictionary effect, Dictionary registers, TypedArray<Int> resolved_pokes, Dictionary timeline, Ref<SidEffectRenderResult> result) {
    Dictionary frequency_steps = timeline["frequency_steps"_s].to<Dictionary>();
    TypedArray<Dictionary> flashes = timeline["flashes"_s].to<TypedArray<Dictionary>>();
    Dictionary gate_off = timeline["gate_off_seconds"_s].to<Dictionary>();
    Dictionary variables = timeline["variables"_s].to<Dictionary>();
    Array sweeps = effect.get("sweeps"_s, Array()).to<Array>();
    double cursor = timeline["duration_seconds"_s].to<double>();
    // Die Zeile wird in ihrer Textreihenfolge abgearbeitet. Das ist keine
    // Formsache: `twna` Z. 309 setzt die Bildschirmfarbe VOR der Rampe und
    // loescht sie erst DANACH -- der Blitz dauert also die ganze Schleife.
    // Wer beide Pokes auf 0 s legt, blitzt null Sekunden lang.
    //
    // Innerhalb eines Abschnitts zwischen zwei Schleifen wird kein Abstand
    // erfunden: die einzelnen BASIC-Anweisungen kosten wenige Millisekunden,
    // und ein gefittetes Kostenmodell traegt nachweislich nicht (Analyse
    // Abschnitt 4.1, Gegenprobe 15 % daneben).
    Array events = effect.get("line_events"_s, Array()).to<Array>();
    if (events.is_empty()) {
        // Aeltere Katalogfassung (schema_version < 2): dann wenigstens die
        // Schleifen der Reihe nach, ohne Zeilenblitze.
        for (Variant sweep_entry : sweeps) {
            cursor = _apply_sweep(sweep_entry, frequency_steps, flashes, variables, cursor, registers, result);
        }
        timeline.set("duration_seconds"_s, cursor);
        return;
    }
    // Laeuft mit den "sid"-Ereignissen mit, damit jeder Ausdruck genau den Wert
    // behaelt, den _apply_static_pokes ihm gegeben hat.
    Int poke_index = 0;
    for (Variant entry : events) {
        Dictionary event = entry.to<Dictionary>();
        const String subject = to_string(event.get("kind"_s, ""_s));
        if (subject == "sweep"_s) {
            Int index = to_int(event.get("index"_s, -1));
            if (index >= 0 && index < sweeps.size()) {
                cursor = _apply_sweep(sweeps[index], frequency_steps, flashes, variables, cursor, registers, result);
            }
        } else if (subject == "assign"_s) {
            _assign(event, variables);
            // Die eine Ausnahme zur "kein Abstand"-Regel oben: eine
            // Zuweisung, die im Original die Wartezeit IST. Gemessen,
            // nicht geschaetzt -- siehe MEASURED_STATEMENT_SECONDS.
            cursor += to_float(MEASURED_STATEMENT_SECONDS().get(to_string(event.get("expression"_s, ""_s)), 0.0));
        } else if (subject == "screen_flash"_s) {
            Int color = _evaluate(to_string(event.get("expression"_s, ""_s)), variables, result);
            if (color >= 0) {
                flashes.append(dict(
                    {{"time_seconds"_s, cursor}, {"register"_s, to_int(event.get("register"_s, 53281))}, {"color_index"_s, color & 0x0F}}));
            }
        } else if (subject == "wait"_s) {
            // Nr. 342: eine leere Warteschleife (`FORI=0TO444:NEXT`). Die
            // Dauer steht gemessen im Katalog, siehe WAIT_LOOP_JIFFIES im
            // Extraktor.
            cursor += to_float(event.get("seconds"_s, 0.0));
        } else if (subject == "voice_reset"_s) {
            // Nr. 519/529: das `SYS6041` am Zeilenende schneidet hier ab.
            _open_single_strokes(timeline["live_control"_s].to<Dictionary>());
            _end_strokes(cursor);
        } else if (subject == "sid"_s) {
            Int value = -1;
            if (poke_index < resolved_pokes.size()) {
                value = resolved_pokes[poke_index];
            }
            poke_index += 1;
            String written = to_string(event.get("register"_s, ""_s));
            if (written == REGISTER_CONTROL && value >= 0) {
                _track_oscillator_start(timeline, to_int(event.get("voice"_s, 1)), value, cursor);
            }
            if (written == REGISTER_CONTROL && value >= 0 && (value & 0x01) == 0) {
                // Gate faellt: ab hier laeuft die Release-Phase.
                gate_off.set(to_int(event.get("voice"_s, 1)), cursor);
                continue;
            }
            Int voice_number = to_int(event.get("voice"_s, 1));
            if (written == REGISTER_CONTROL && value >= 0 && (value & 0x01) == 1 && gate_off.has(voice_number)
                && to_float(gate_off[voice_number]) >= cursor) {
                // Nr. 342: `POKES+4,0:...:POKES+4,129` (Z. 6100 in elf
                // Treibern) loescht das Gate und setzt es im selben
                // Augenblick neu -- das ist ein Anschlag, kein Loslassen.
                gate_off.erase(voice_number);
            }
            if (written == REGISTER_CONTROL && value >= 0 && (value & 0x01) == 1 && cursor > 0.0) {
                // Die Huellkurve beginnt in _prepare_voices immer bei 0 s.
                // Solange das Gate am Anfang der Folge faellt, stimmt das
                // -- zwischen zwei Anweisungen erfindet der Zeitstrahl
                // bewusst keinen Abstand. Faellt es SPAETER, waere der
                // Anschlag falsch getaktet; dann soll es auffallen.
                result->warnings.append(
                    "Gate der Stimme %d faellt erst bei %.3f s -- die Huellkurve beginnt trotzdem bei 0."_s
                    % array({to_int(event.get("voice"_s, 1)), cursor}));
            }
            // Frequenzschreibzugriffe ausserhalb einer Schleife sind
            // Stufen auf derselben Zeitachse; die uebrigen Register
            // (Steuerbyte, Huellkurve) wurden bereits gesetzt.
            if (written != REGISTER_FREQ_HI) {
                continue;
            }
            Int voice = to_int(event.get("voice"_s, 1));
            if (value >= 0 && frequency_steps.has(voice)) {
                invoke(frequency_steps[voice], "append"_s, dict({{"time_seconds"_s, cursor}, {"value"_s, value}}));
            }
        }
    }
    timeline.set("duration_seconds"_s, cursor);
}

// Nr. 347: das Testbit haelt den Oszillator an, und ohne Wellenformbit gibt
// er nichts aus. `twnm` Z. 5530 schlaegt so an (13 = Test + Ring + Gate) --
// die Huellkurve laeuft, zu hoeren ist nichts. Erst Z. 5532 schreibt 32:
// Saegezahn, Testbit aus, Gate aus. Ab DIESEM Augenblick schwingt der
// Oszillator, und hoerbar ist nur der Release. Der Port spielte den
// Saegezahn ab 0 s mit voller Lautstaerke.
void SidEffectRenderer::_track_oscillator_start(Dictionary timeline, Int voice, Int value, double cursor) {
    Dictionary live = timeline["live_control"_s].to<Dictionary>();
    Int previous = to_int(live.get(voice, 0));
    live.set(voice, value);
    bool was_held = (previous & 0x01) != 0 && ((previous & 0xF0) == 0 || (previous & 0x08) != 0);
    bool runs_now = (value & 0xF0) != 0 && (value & 0x08) == 0;
    Dictionary starts = timeline["oscillator_start_seconds"_s].to<Dictionary>();
    if (was_held && runs_now && !starts.has(voice)) {
        starts.set(voice, cursor);
    }
}

// Ein Sweep ist eine BASIC-FOR-Schleife. Innerhalb eines Durchlaufs werden die
// Anweisungen des Rumpfes der Reihe nach abgearbeitet -- deshalb werden die
// `body_events` gleichmaessig ueber die gemessene Durchlaufdauer verteilt.
// Das ist eine Naeherung: die einzelnen Anweisungen kosten unterschiedlich viel
// (Analyse Abschnitt 4.1, Zahlenliterale). Gemessen ist die Dauer des GANZEN
// Durchlaufs, nicht die der Einzelanweisung -- die Gleichverteilung erfindet
// also nichts hinzu, sie verteilt nur das Gemessene.
double SidEffectRenderer::_apply_sweep(
    Variant sweep_entry, Dictionary frequency_steps, TypedArray<Dictionary> flashes, Dictionary variables, double start_seconds,
    Dictionary registers, Ref<SidEffectRenderResult> result) {
    Dictionary sweep = sweep_entry.to<Dictionary>();
    Int iterations = sweep.get("iterations"_s) != nullptr ? to_int(sweep.get("iterations"_s, 0)) : 0;
    if (iterations <= 0) {
        result->warnings.append("Sweep ohne bekannte Durchlaufzahl: %s"_s % to_string(sweep.get("raw"_s, ""_s)));
        return start_seconds;
    }
    if (!sweep.has("seconds_per_iteration"_s)) {
        result->warnings.append("Sweep ohne gemessene Dauer: %s"_s % to_string(sweep.get("body"_s, ""_s)));
        return start_seconds;
    }
    double per_iteration = to_float(sweep["seconds_per_iteration"_s]);
    String loop_variable = to_string(sweep.get("loop_variable"_s, "I"_s));
    Int start_value = to_int(sweep.get("start"_s, 0));
    Int step = to_int(sweep.get("step"_s, 1));
    Array events = sweep.get("body_events"_s, Array()).to<Array>();
    if (events.is_empty()) {
        // Aeltere Katalogfassung (schema_version 1) oder ein Rumpf ohne POKEs:
        // dann bleiben wenigstens die Frequenzziele.
        for (Variant target : each<Variant>(sweep.get("targets"_s, Array()))) {
            events.append(dict(
                {{"kind"_s, "sid"_s},
                 {"voice"_s, target.to<Dictionary>().get("voice"_s, 1)},
                 {"register"_s, target.to<Dictionary>().get("register"_s, REGISTER_FREQ_HI)},
                 {"expression"_s, target.to<Dictionary>().get("expression"_s, ""_s)}}));
        }
    }
    // `NEXT J,I` schliesst zwei Schleifen auf einmal. Die aeussere fuehrt die
    // Zeit (gemessen wurde ein voller Durchlauf VON IHR, also die ganze innere
    // Schleife), die innere fuehrt die Tonhoehe. Ohne sie bliebe `J` in
    // `POKES+1,J` ungebunden und die Rampe stumm.
    Dictionary inner = sweep.get("inner_loop"_s, Dictionary()).to<Dictionary>();
    Dictionary hold = sweep.get("hold"_s, Dictionary()).to<Dictionary>();
    if (!hold.is_empty()) {
        return _apply_held_loop(sweep, events, start_seconds, variables, frequency_steps, flashes, registers, result);
    }
    for (Int index = 0, index_end = iterations; index < index_end; ++index) {
        // Die Schleifenvariable wird in die MITLAUFENDE Umgebung geschrieben,
        // nicht in ein frisches Woerterbuch: eine Variable, die der Rumpf
        // kippt (`K=10-K`), muss den Durchlauf ueberleben.
        variables.set(loop_variable, start_value + index * step);
        double iteration_start = start_seconds + double(index) * per_iteration;
        if (inner.is_empty()) {
            _apply_body(events, variables, iteration_start, per_iteration, frequency_steps, flashes, registers, result);
            continue;
        }
        _apply_inner_loop(inner, events, variables, iteration_start, per_iteration, frequency_steps, flashes, registers, result);
    }
    return start_seconds + double(iterations) * per_iteration;
}

// Eine Schleife, deren Rumpf seine Stimme je Durchlauf neu anschlaegt und
// danach nur noch wartet (`...:POKES+4,17:K=60+200*RND(TI):FORJ=0TOK`,
// Abweichung Nr. 391).
//
// Der Rumpf steht im KOPF des Durchlaufs, nicht ueber ihn verteilt: der
// Rahmenblitz dauert im Original nur diese wenigen Anweisungen. Die
// Warteschleife dahinter ist so lang wie der gerade gewuerfelte Endwert;
// der Kopf ist, was vom gemessenen Mittel nach der mittleren Wartezeit bleibt.
double SidEffectRenderer::_apply_held_loop(
    Dictionary sweep, Array events, double start_seconds, Dictionary variables, Dictionary frequency_steps, TypedArray<Dictionary> flashes,
    Dictionary registers, Ref<SidEffectRenderResult> result) {
    Dictionary hold = sweep["hold"_s].to<Dictionary>();
    double mean_value = to_float(hold["mean_value"_s]);
    double seconds_per_count = to_float(hold["seconds_per_count"_s]);
    double head_seconds = maxf(to_float(sweep["seconds_per_iteration"_s]) - mean_value * seconds_per_count, 0.0);
    double cursor = start_seconds;
    for (Int index = 0, index_end = to_int(sweep["iterations"_s]); index < index_end; ++index) {
        variables.set(
            to_string(sweep.get("loop_variable"_s, "I"_s)), to_int(sweep.get("start"_s, 0)) + index * to_int(sweep.get("step"_s, 1)));
        _apply_body(events, variables, cursor, head_seconds, frequency_steps, flashes, registers, result);
        double count = _evaluator->evaluate(to_string(hold["expression"_s]), variables, _rng);
        if (is_nan(count)) {
            count = mean_value;
        }
        cursor += head_seconds + count * seconds_per_count;
    }
    return cursor;
}

// `SYS6041` im Rumpf: alle klingenden Anschlaege enden hier.
void SidEffectRenderer::_end_strokes(double at_seconds) {
    for (Variant voice : _strokes.keys()) {
        Dictionary last = _strokes[voice].to<Array>().back().to<Dictionary>();
        last.set("end_seconds"_s, minf(to_float(last["end_seconds"_s]), at_seconds));
    }
}

// Eine Stimme, deren Gate nur einmal am Anfang faellt, fuehrt sonst keine
// Anschlagliste. Damit das `SYS6041` am Zeilenende auch sie beendet, bekommt
// sie hier ihren einen Anschlag (Nr. 529).
void SidEffectRenderer::_open_single_strokes(Dictionary live_control) {
    for (Int voice : each<Int>(live_control.keys())) {
        if ((to_int(live_control[voice]) & 0x01) == 1 && !_strokes.has(voice)) {
            _strokes.set(voice, array({dict({{"start_seconds"_s, 0.0}, {"end_seconds"_s, INF}})}));
        }
    }
}

// Gibt der Stimme ihre Anschlaege mit; ihre Dauer reicht dann bis zum
// Ausklang des letzten.
void SidEffectRenderer::_attach_strokes(Dictionary voice) {
    Array strokes = _strokes.get(to_int(voice["voice"_s]), Array()).to<Array>();
    voice.set("strokes"_s, strokes);
    voice["summary"_s].to<Dictionary>().set("stroke_count"_s, maxi(strokes.size(), 1));
    if (!strokes.is_empty()) {
        Dictionary last = strokes.back().to<Dictionary>();
        voice.set(
            "natural_duration"_s,
            minf(to_float(voice["natural_duration"_s]) + to_float(last["start_seconds"_s]), to_float(last["end_seconds"_s])));
    }
}

// Ein Durchlauf des inneren Rumpfs: die Ereignisse werden gleichmaessig ueber
// die gemessene Durchlaufdauer verteilt. Gemessen ist der ganze Durchlauf,
// nicht die Einzelanweisung -- die Gleichverteilung erfindet also nichts
// hinzu, sie verteilt nur das Gemessene.
void SidEffectRenderer::_apply_body(
    Array events, Dictionary variables, double start_seconds, double span_seconds, Dictionary frequency_steps,
    TypedArray<Dictionary> flashes, Dictionary registers, Ref<SidEffectRenderResult> result) {
    double slot = span_seconds / double(maxi(events.size(), 1));
    for (Int event_index = 0, event_index_end = events.size(); event_index < event_index_end; ++event_index) {
        Dictionary event = events[event_index].to<Dictionary>();
        // Nr. 519: einzeln gemessene Ereignisse bringen ihre Zeit selbst mit.
        double at = start_seconds + to_float(event.get("at_seconds"_s, double(event_index) * slot));
        if (to_string(event.get("kind"_s, ""_s)) == "assign"_s) {
            _assign(event, variables);
            continue;
        }
        if (to_string(event.get("kind"_s, ""_s)) == "voice_reset"_s) {
            _end_strokes(at);
            continue;
        }
        Int value = _evaluate(to_string(event.get("expression"_s, ""_s)), variables, result);
        if (value < 0) {
            continue;
        }
        if (to_string(event.get("kind"_s, ""_s)) == "screen_flash"_s) {
            flashes.append(
                dict({{"time_seconds"_s, at}, {"register"_s, to_int(event.get("register"_s, 53281))}, {"color_index"_s, value & 0x0F}}));
            continue;
        }
        String register_ = to_string(event.get("register"_s, ""_s));
        Int voice = to_int(event.get("voice"_s, 1));
        if (register_ != REGISTER_FREQ_HI) {
            // Steuerbyte, Huellkurve und Frequenz-Lo aus dem RUMPF gehoeren
            // genauso zum Klang wie die vor der Schleife. Bis 2026-08-19
            // wurden sie hier verworfen -- eine Stelle, die ihre Wellenform
            // erst im Rumpf waehlt, blieb dadurch stumm.
            _write_register(registers, voice, register_, value);
            if (register_ == REGISTER_CONTROL && (value & 0x01) == 1 && _body_resets_voices(events)) {
                _strokes.get_or_add(voice, Array()).to<Array>().append(dict({{"start_seconds"_s, at}, {"end_seconds"_s, INF}}));
            }
            continue;
        }
        if (!frequency_steps.has(voice)) {
            continue;
        }
        invoke(frequency_steps[voice], "append"_s, dict({{"time_seconds"_s, at}, {"value"_s, value}}));
    }
}

bool SidEffectRenderer::_body_resets_voices(Array events) {
    return events.any(
        lambda(this, [=, this](Dictionary event) mutable -> bool { return to_string(event.get("kind"_s, ""_s)) == "voice_reset"_s; }));
}

// Die innere Schleife einer `NEXT J,I`-Verschachtelung, EINMAL durchlaufen.
//
// Ihre Grenzen duerfen an der aeusseren Variablen haengen (`FORJ=I TO I+30`),
// deshalb werden sie hier mit der bereits gebundenen Umgebung ausgewertet.
// Die Zeit kommt von aussen: die gemessene Dauer EINES aeusseren Durchlaufs
// wird auf die inneren Durchlaeufe aufgeteilt.
void SidEffectRenderer::_apply_inner_loop(
    Dictionary inner, Array events, Dictionary outer_variables, double start_seconds, double span_seconds, Dictionary frequency_steps,
    TypedArray<Dictionary> flashes, Dictionary registers, Ref<SidEffectRenderResult> result) {
    Int count = inner.get("iterations"_s) != nullptr ? to_int(inner.get("iterations"_s, 0)) : 0;
    if (count <= 0) {
        result->warnings.append("Innere Schleife ohne bekannte Durchlaufzahl: %s"_s % to_string(inner.get("start_expression"_s, ""_s)));
        return;
    }
    String variable = to_string(inner.get("loop_variable"_s, "J"_s));
    Int inner_step = to_int(inner.get("step"_s, 1));
    Int first = _evaluator->evaluate_register(to_string(inner.get("start_expression"_s, ""_s)), outer_variables, _rng);
    if (first < 0) {
        result->warnings.append("Innere Schleifengrenze nicht auswertbar: '%s'"_s % to_string(inner.get("start_expression"_s, ""_s)));
        return;
    }
    double slice_seconds = span_seconds / double(count);
    for (Int index = 0, index_end = count; index < index_end; ++index) {
        outer_variables.set(variable, first + index * inner_step);
        _apply_body(
            events, outer_variables, start_seconds + double(index) * slice_seconds, slice_seconds, frequency_steps, flashes, registers,
            result);
    }
}

// Baut je hoerbarer Stimme Huellkurve und Wellenform. Eine Stimme klingt nur,
// wenn ihr Steuerbyte eine Wellenform UND das Gate gesetzt hat.
TypedArray<Dictionary> SidEffectRenderer::_prepare_voices(
    Dictionary registers, double duration, Dictionary gate_off, Ref<SidEffectRenderResult> result) {
    TypedArray<Dictionary> voices;
    for (Int voice_number : array_of<Int>({1, 2, 3})) {
        Dictionary voice_registers = registers[voice_number].to<Dictionary>();
        Int control = to_int(voice_registers[REGISTER_CONTROL]);
        if ((control & 0x01) == 0) {
            continue;
        }
        Int waveform_bits = control & 0xF0;
        if (waveform_bits == 0) {
            result->warnings.append("Stimme %d hat Gate, aber keine Wellenform"_s % voice_number);
            continue;
        }
        Ref<SidEnvelopeGenerator> envelope = make<SidEnvelopeGenerator>();
        envelope->configure_from_registers(
            to_int(voice_registers[REGISTER_ATTACK_DECAY]), to_int(voice_registers[REGISTER_SUSTAIN_RELEASE]));
        double natural = envelope->natural_duration_seconds();
        if (gate_off.has(voice_number)) {
            // Die Zeile gated selbst ab -- Spielzeit bis dahin plus Release.
            // Nr. 342: wie auf dem Chip aus JEDER Phase. Die Heilerklaenge
            // (`twnb` Z. 514, `twnc`-`twnj` Z. 1036, A12 D9 S0) loesen das
            // Gate nach 1,35 s, ihr Abfall reichte bis 1,77 s.
            envelope->gate_off_seconds = to_float(gate_off[voice_number]);
            envelope->release_from_any_phase = true;
            // Faellt das Gate vor dem Sustain, beginnt der Release hoeher --
            // schlimmstenfalls am Spitzenpegel (Sustainregister 15).
            Int released_from = envelope->sustain;
            if (envelope->gate_off_seconds < SidEnvelopeTable::attack_seconds(envelope->attack)
                                                 + SidEnvelopeTable::decay_seconds(envelope->decay, envelope->sustain)) {
                released_from = 15;
            }
            natural = envelope->gate_off_seconds + SidEnvelopeTable::release_seconds(envelope->release, released_from);
        } else if (natural < 0.0) {
            // Sustain > 0: der Ton wuerde stehenbleiben. Im Original beendet
            // ihn der naechste SYS6041; hier wird das Gate am Ende der Zeile
            // gezogen, damit der Stream in Stille endet statt hart abzureissen.
            envelope->gate_off_seconds = maxf(duration, SidEnvelopeTable::attack_seconds(envelope->attack));
            natural = envelope->gate_off_seconds + SidEnvelopeTable::release_seconds(envelope->release, envelope->sustain);
            result->warnings.append(
                "Stimme %d haelt auf Sustain %d -- im Original beendet erst der naechste SYS6041 den Ton."_s
                % array({voice_number, envelope->sustain}));
        }
        voices.append(dict(
            {{"voice"_s, voice_number},
             {"registers"_s, voice_registers},
             {"envelope"_s, envelope},
             {"waveform_bits"_s, waveform_bits},
             {"ring_modulation"_s, (control & 0x04) != 0},
             {"test_bit"_s, (control & 0x08) != 0},
             {"natural_duration"_s, natural},
             {"summary"_s,
              dict(
                  {{"voice"_s, voice_number},
                   {"control_raw"_s, control},
                   {"waveform"_s, _waveform_name(waveform_bits, (control & 0x04) != 0)},
                   {"ring_modulation"_s, (control & 0x04) != 0},
                   {"attack"_s, envelope->attack},
                   {"decay"_s, envelope->decay},
                   {"sustain"_s, envelope->sustain},
                   {"release"_s, envelope->release},
                   {"attack_seconds"_s, SidEnvelopeTable::attack_seconds(envelope->attack)},
                   {"decay_seconds"_s, SidEnvelopeTable::decay_seconds(envelope->decay, envelope->sustain)},
                   {"frequency_hz"_s, frequency_hz(to_int(voice_registers[REGISTER_FREQ_HI]), to_int(voice_registers[REGISTER_FREQ_LO]))},
                   {"is_noise"_s, (waveform_bits & 0x80) != 0},
                   {"noise_shift_rate_hz"_s,
                    noise_shift_rate_hz(to_int(voice_registers[REGISTER_FREQ_HI]), to_int(voice_registers[REGISTER_FREQ_LO]))},
                   {"natural_duration_seconds"_s, natural}})}}));
    }
    return voices;
}

double SidEffectRenderer::_longest_voice_duration(TypedArray<Dictionary> voices) {
    double longest = 0.0;
    for (Dictionary voice : voices) {
        longest = maxf(longest, to_float(voice["natural_duration"_s]));
    }
    return longest;
}

String SidEffectRenderer::_waveform_name(Int waveform_bits, bool ring_modulation) {
    PackedStringArray names;
    if ((waveform_bits & 0x10) != 0) {
        names.append(ring_modulation ? "triangle_ring"_s : "triangle"_s);
    }
    if ((waveform_bits & 0x20) != 0) {
        names.append("sawtooth"_s);
    }
    if ((waveform_bits & 0x40) != 0) {
        names.append("pulse"_s);
    }
    if ((waveform_bits & 0x80) != 0) {
        names.append("noise"_s);
    }
    return "+"_s.join(names);
}

// Tonhoehe des Oszillators. Der Akkumulator wird pro Systemtakt um den
// 16-Bit-Registerwert erhoeht und laeuft bei 2^24 ueber.
double SidEffectRenderer::frequency_hz(Int freq_high, Int freq_low) {
    Int register_value = (clampi(freq_high, 0, 255) << 8) | clampi(freq_low, 0, 255);
    return double(register_value) * SidEnvelopeTable::PAL_CLOCK_HZ / double(ACCUMULATOR_SIZE);
}

// Schieberate des Rauschregisters. Nicht dasselbe wie die
// Oszillatorfrequenz: das LFSR schiebt bei jedem Uebergang von Bit 19 des
// Akkumulators, also 16-mal so oft wie eine volle Akkumulatorrunde. DIESE
// Zahl bestimmt, ob Rauschen hell oder dunkel klingt -- `frequency_hz` bei
// einer Rauschstimme als "Tonhoehe" zu lesen, fuehrt in die Irre
// (Hi-Byte 12 heisst 180 Hz Oszillator, aber 2886 Hz Rauschen).
double SidEffectRenderer::noise_shift_rate_hz(Int freq_high, Int freq_low) {
    Int register_value = (clampi(freq_high, 0, 255) << 8) | clampi(freq_low, 0, 255);
    return double(register_value) * SidEnvelopeTable::PAL_CLOCK_HZ / double(Int(1) << 20);
}

Ref<AudioStreamWAV> SidEffectRenderer::_synthesize(
    TypedArray<Dictionary> voices, Dictionary frequency_steps, Dictionary registers, double duration) {
    Int sample_count = maxi(Int(roundf(duration * double(SAMPLE_RATE))), 1);
    PackedFloat32Array mix;
    mix.resize(sample_count);
    for (Dictionary voice : voices) {
        // Ringmodulation zieht ihr zweites MSB aus der VORGAENGERSTIMME
        // (1 <- 3, 2 <- 1, 3 <- 2). Deren Frequenzregister wird mitgegeben,
        // damit ihr Akkumulator hier mitlaeuft -- steht sie still (der
        // Regelfall, weil nur twnq Stimme 3 beschreibt), bleibt ihr MSB 0.
        Int source_voice = to_int(voice["voice"_s]) == 1 ? 3 : to_int(voice["voice"_s]) - 1;
        Dictionary source_registers = registers.get(source_voice, Dictionary()).to<Dictionary>();
        Int source_frequency = (to_int(source_registers.get(REGISTER_FREQ_HI, 0)) << 8) | to_int(source_registers.get(REGISTER_FREQ_LO, 0));
        _render_voice(voice, frequency_steps.get(to_int(voice["voice"_s]), Array()).to<Array>(), source_frequency, mix, sample_count);
    }
    PackedByteArray data;
    data.resize(sample_count * 2);
    for (Int index = 0, index_end = sample_count; index < index_end; ++index) {
        double sample = clampf(mix[index], -1.0, 1.0);
        Int value = Int(roundf(sample * 32767.0));
        data.encode_s16(index * 2, value);
    }
    Ref<AudioStreamWAV> stream = make<AudioStreamWAV>();
    stream->format = AudioStreamWAV::FORMAT_16_BITS;
    stream->mix_rate = SAMPLE_RATE;
    stream->stereo = false;
    stream->data = data;
    return stream;
}

void SidEffectRenderer::_render_voice(Dictionary voice, Array steps, Int ring_source_frequency, PackedFloat32Array mix, Int sample_count) {
    Dictionary registers = voice["registers"_s].to<Dictionary>();
    Ref<SidEnvelopeGenerator> envelope = voice["envelope"_s].to<SidEnvelopeGenerator>();
    envelope->reset();
    Int waveform_bits = to_int(voice["waveform_bits"_s]);
    bool ring_modulation = truthy(voice["ring_modulation"_s]);
    if (truthy(voice["test_bit"_s])) {
        // Testbit haelt den Oszillator an -- der Ton bliebe stumm.
        return;
    }
    Int freq_low = to_int(registers[REGISTER_FREQ_LO]);
    Int pulse_width = ((to_int(registers[REGISTER_PULSE_HI]) & 0x0F) << 8) | to_int(registers[REGISTER_PULSE_LO]);
    Int accumulator = 0;
    Int ring_accumulator = 0;
    // Das Rauschregister startet NICHT bei jedem Effekt neu -- siehe
    // `noise_phase`. Es wird am Ende dieser Stimme zurueckgeschrieben.
    Int lfsr = noise_phase;
    Int step_index = 0;
    Int current_high = to_int(registers[REGISTER_FREQ_HI]);
    if (!steps.is_empty()) {
        current_high = to_int(steps[0].to<Dictionary>()["value"_s]);
    }
    double seconds_per_sample = 1.0 / double(SAMPLE_RATE);
    double clocks_per_sample = SidEnvelopeTable::PAL_CLOCK_HZ * seconds_per_sample;
    double oscillator_start = to_float(voice.get("oscillator_start_seconds"_s, 0.0));
    // Nr. 391: ohne eigene Anschlaege gilt EIN Gate ab 0 s.
    Array strokes = voice.get("strokes"_s, Array()).to<Array>();
    Int stroke_index = -1;
    double stroke_start = 0.0;
    double stroke_end = INF;
    for (Int index = 0, index_end = sample_count; index < index_end; ++index) {
        double time = double(index) * seconds_per_sample;
        if (time < oscillator_start) {
            // Testbit/keine Wellenform: stumm, der Akkumulator steht auf 0.
            // Die Huellkurve laeuft trotzdem -- das Gate ist an, sie steht
            // beim Freigeben auf ihrem Spitzenpegel.
            envelope->level_at(time);
            continue;
        }
        while (stroke_index + 1 < strokes.size() && time >= to_float(strokes[stroke_index + 1].to<Dictionary>()["start_seconds"_s])) {
            stroke_index += 1;
            stroke_start = to_float(strokes[stroke_index].to<Dictionary>()["start_seconds"_s]);
            stroke_end = to_float(strokes[stroke_index].to<Dictionary>()["end_seconds"_s]);
            envelope->reset();
        }
        if (!strokes.is_empty() && (stroke_index < 0 || time >= stroke_end)) {
            // Zwischen `SYS6041` und dem naechsten Gate: alle Register auf 0.
            continue;
        }
        while (step_index + 1 < steps.size() && time >= to_float(steps[step_index + 1].to<Dictionary>()["time_seconds"_s])) {
            step_index += 1;
            current_high = to_int(steps[step_index].to<Dictionary>()["value"_s]);
        }
        Int register_value = (clampi(current_high, 0, 255) << 8) | freq_low;
        Int increment = Int(roundf(double(register_value) * clocks_per_sample));
        Int previous = accumulator;
        accumulator = imod(accumulator + increment, ACCUMULATOR_SIZE);
        if (ring_source_frequency > 0) {
            ring_accumulator = imod(ring_accumulator + Int(roundf(double(ring_source_frequency) * clocks_per_sample)), ACCUMULATOR_SIZE);
        }
        // Mehrere gesetzte Wellenformbits werden im SID nicht addiert, sondern
        // bitweise UND-verknuepft. minf() ist die Naeherung dafuer im
        // Wertebereich 0..1 -- deshalb startet sample bei 1,0.
        double sample = 1.0;
        if ((waveform_bits & 0x10) != 0) {
            sample = minf(sample, _triangle(accumulator, ring_accumulator, ring_modulation));
        }
        if ((waveform_bits & 0x20) != 0) {
            sample = minf(sample, double(accumulator) / double(ACCUMULATOR_SIZE));
        }
        if ((waveform_bits & 0x40) != 0) {
            sample = minf(sample, accumulator >> 12 >= pulse_width ? 1.0 : 0.0);
        }
        if ((waveform_bits & 0x80) != 0) {
            // Das Rauschregister schiebt bei jedem Uebergang von Bit 19 des
            // Akkumulators. Bei hohen Frequenzen faellt mehr als ein Schub auf
            // einen Audiosample -- deshalb gezaehlt statt "einmal pro Sample".
            for (Int _shift = 0, shift_end = _noise_shift_count(previous, increment); _shift < shift_end; ++_shift) {
                lfsr = _shift_lfsr(lfsr);
            }
            sample = minf(sample, double(_noise_output(lfsr)) / 255.0);
        }
        double level = envelope->level_at(time - stroke_start);
        mix.set(index, mix[index] + (sample * 2.0 - 1.0) * level * VOICE_GAIN);
    }
    if ((waveform_bits & 0x80) != 0) {
        noise_phase = lfsr;
    }
}

// Dreieck: die oberen 11 Bit unter dem MSB, in der zweiten Halbwelle
// gespiegelt. Bei Ringmodulation liefert Stimme 3 das MSB -- und die steht in
// allen sechs betroffenen Klangstellen still (Frequenzregister 0, siehe
// Klassendoku), also ist es konstant 0. Damit entfaellt die Spiegelung und aus
// dem Dreieck wird ein Saegezahn doppelter Frequenz.
// Dreieck: die oberen 11 Bit, in der zweiten Halbwelle gespiegelt.
//
// Ringmodulation **verknuepft die beiden MSBs mit XOR**, sie ersetzt das
// eigene nicht durch das der Vorgaengerstimme. Der Unterschied ist hoerbar
// und war in der ersten Fassung falsch modelliert:
//
//   XOR (richtig)     Stimme 3 still (MSB 0) -> Spiegelung wie ohne Ring
//                     -> ganz normales Dreieck bei f
//   Ersetzen (falsch) Stimme 3 still -> keine Spiegelung
//                     -> Saegezahn bei 2f
//
// Am Original entschieden (docs/original_step_sound_live_measurement.md
// Abschnitt 9): mit stillgelegter Stimme 3 zeigt die Parade ausschliesslich
// UNGERADE Harmonische mit 1/n^2-Abfall (-19,2 dB bei 3f, -28,8 dB bei 5f)
// und den Grundton exakt beim Registerwert -- das ist ein Dreieck, kein
// Saegezahn. Laeuft Stimme 3 dagegen, entstehen Seitenbaender bei f +/- f3;
// auch das ist gemessen.
double SidEffectRenderer::_triangle(Int accumulator, Int ring_accumulator, bool ring_modulation) {
    Int ramp = (accumulator >> 12) & 0x7FF;
    Int msb = (accumulator >> 23) & 1;
    if (ring_modulation) {
        msb ^= (ring_accumulator >> 23) & 1;
    }
    if (msb == 1) {
        ramp = ~ramp & 0x7FF;
    }
    return double(ramp) / 2047.0;
}

// Anzahl der 0->1-Uebergaenge von Bit 19 waehrend eines Samples.
Int SidEffectRenderer::_noise_shift_count(Int previous, Int increment) {
    if (increment <= 0) {
        return 0;
    }
    return ((previous + increment) >> 20) - (previous >> 20);
}

// 23-Bit-Schieberegister des SID: neues Bit 0 = Bit 22 XOR Bit 17.
Int SidEffectRenderer::_shift_lfsr(Int lfsr) {
    Int feedback = ((lfsr >> 22) ^ (lfsr >> 17)) & 1;
    return ((lfsr << 1) | feedback) & 0x7FFFFF;
}

// Die acht Ausgangsbits werden verstreut aus dem Register abgegriffen.
Int SidEffectRenderer::_noise_output(Int lfsr) {
    return (((lfsr >> 22) & 1) << 7) | (((lfsr >> 20) & 1) << 6) | (((lfsr >> 16) & 1) << 5) | (((lfsr >> 13) & 1) << 4)
           | (((lfsr >> 11) & 1) << 3) | (((lfsr >> 7) & 1) << 2) | (((lfsr >> 4) & 1) << 1) | ((lfsr >> 2) & 1);
}

// Fuehrt eine BASIC-Zuweisung aus (`K=7`, `K=10-K`, `HP=HP-30`).
//
// Nicht ueber `evaluate_register()`: eine Variable ist kein Registerwert und
// darf ausserhalb von 0-255 liegen (`K=898-11*I` ist eine Speicheradresse).
//
// Steht rechts etwas, das dieser Auswerter nicht kennt -- der Regelfall bei
// Treiberzustand wie `HP=HP-30` --, wird die Variable UNGUELTIG statt still
// auf 0 gesetzt. Sonst wuerde ein Frequenzausdruck, der sie liest, eine
// erfundene Tonhoehe liefern; unbekannt bleibt sie dagegen als Warnung
// sichtbar. Eine Warnung gibt es hier trotzdem nicht: die allermeisten
// Zuweisungen einer Klangzeile haben mit dem Klang nichts zu tun.
void SidEffectRenderer::_assign(Dictionary event, Dictionary variables) {
    String name = to_string(event.get("variable"_s, ""_s));
    if (name.is_empty()) {
        return;
    }
    double value = _evaluator->evaluate(to_string(event.get("expression"_s, ""_s)), variables, _rng);
    if (is_nan(value)) {
        variables.erase(name);
        return;
    }
    variables.set(name, value);
}

Int SidEffectRenderer::_evaluate(String expression, Dictionary variables, Ref<SidEffectRenderResult> result) {
    if (expression.is_empty()) {
        return -1;
    }
    Int value = _evaluator->evaluate_register(expression, variables, _rng);
    if (value < 0) {
        result->warnings.append("Ausdruck nicht auswertbar: '%s' (%s)"_s % array({expression, _evaluator->last_error}));
    }
    return value;
}

static const ClassBinder<SidEffectRenderer> binder_SidEffectRenderer(
    "SidEffectRenderer", "res://scripts/audio/sid_effect_renderer.gd", [](ClassInfo& c) {
        c.field("_rng", &SidEffectRenderer::_rng);
        c.method("frequency_hz", &SidEffectRenderer::frequency_hz, [] { return array({0}); });
        c.method("noise_shift_rate_hz", &SidEffectRenderer::noise_shift_rate_hz, [] { return array({0}); });
    });

}  // namespace ddd
