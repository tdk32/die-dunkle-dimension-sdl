#include "game/audio/original_audio_controller.h"

#include "game/audio/death_screen_music_renderer.h"
#include "game/audio/dragon_lair_melody_renderer.h"
#include "game/audio/original_audio_catalog.h"
#include "game/audio/original_music_state.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sid_effect_prerenderer.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"
#include "game/audio/sound_effect_event_catalog.h"

namespace ddd {

OriginalAudioController::OriginalAudioController() {
    catalog = make<OriginalAudioCatalog>();
    effect_catalog = make<OriginalSoundEffectCatalog>();
    event_catalog = make<SoundEffectEventCatalog>();
    music_state = make<OriginalMusicState>();
    effect_state = make<OriginalSoundEffectState>();
    _renderer = make<SidEffectRenderer>();
    _prerenderer = make<SidEffectPrerenderer>();
}

// Tatsaechliche Wiedergabe -- im Editor unterdrueckt.
//
// Dieses Skript ist `@tool`, damit die Testsuiten es instanzieren koennen.
// Godot legt `@tool`-Autoloads aber AUCH im Editor an: ohne diese Bremse
// spielte jeder Testlauf die Kampfklaenge ueber die Lautsprecher und
// synthetisierte sie dafuer neu.
//
// Gebremst wird nur der letzte Schritt. Katalogsuche, Synthese,
// Zwischenspeicher, Zustand und die Blitzzeitachse laufen unveraendert
// durch, damit die Tests weiterhin dasselbe pruefen wie das Spiel tut.
//
// Der Nachklang einer Hortmelodie endet mit dem ersten Klang danach: dessen
// `SYS6041` loescht alle SID-Register (Nr. 402).
void OriginalAudioController::_start(Ref<AudioStreamPlayer> player) {
    if (player == _effect_player && music_state->is_playing && music_state->current_audio_id.begins_with(LAIR_MELODY_PREFIX)) {
        stop_music();
    }
    if (Engine::is_editor_hint()) {
        return;
    }
    player->play();
}

// Der gemeinsame Klangcontroller: das Autoload `OriginalAudio`.
//
// Warum nicht direkt `OriginalAudio` schreiben? Der Autoloadname ist im
// GDScript nur zur Laufzeit ein gueltiger Bezeichner. Derselbe Zugriffsweg
// wie bei `GameState` (`root.get_node_or_null("GameState")`) funktioniert
// dagegen ueberall.
//
// Gemessen, nicht angenommen: weil dieses Skript `@tool` ist, legt Godot das
// Autoload **auch im Editor** an -- die Testsuiten finden es also ebenfalls.
// Nur deshalb braucht es `_start()` als Wiedergabebremse; ohne `@tool` waere
// der Knoten im Editor gar nicht da.
//
// Aufrufer behandeln null als "kein Klang" und bauen sich NICHT selbst einen
// zweiten Controller -- der haette einen eigenen Renderzwischenspeicher und
// wuerde dieselben Klaenge erneut synthetisieren.
Ref<OriginalAudioController> OriginalAudioController::find_shared() {
    Ref<SceneTree> loop = cast<SceneTree>(Engine::get_main_loop());
    if (loop == nullptr) {
        return nullptr;
    }
    return cast<OriginalAudioController>(loop->root->get_node_or_null("OriginalAudio"_s));
}

// Ein Ereignis am geteilten Controller ausloesen, ohne ihn vorher zu suchen.
//
// Die drei Zeilen `find_shared()` / `null`-Pruefung / `play_event()` standen
// sonst in jedem Ortstreiber noch einmal -- und der Ortsschrittklang haengt
// an sieben verschiedenen Steuerungen (Stadt, Schloss, Druidenhuette,
// Magierorden, Feuerburg, Schaedelfeste, Drachenlager), weil das Original ihn
// in jedem Treiber einzeln auf Z. 6100 stehen hat.
//
// Fehlt das Autoload, bleibt es still: `false` heisst "kein Klang", nicht
// "Fehler" -- Aufrufer bauen sich KEINEN zweiten Controller (der haette einen
// eigenen Renderzwischenspeicher und synthetisierte alles doppelt).
// `variables` belegt BASIC-Variablen vor, die beim AUFRUFER stehen statt in
// der Klangzeile -- siehe SidEffectRenderer.render() und Abweichung Nr. 148.
bool OriginalAudioController::play_shared_event(String event_id, Dictionary variables) {
    Ref<OriginalAudioController> shared = find_shared();
    if (shared == nullptr) {
        return false;
    }
    return shared->play_event(event_id, variables);
}

void OriginalAudioController::_ready() {
    catalog->load_from_file();
    effect_catalog->load_from_file();
    event_catalog->load_from_file();
    _music_player = make<AudioStreamPlayer>();
    _music_player->name = "MusicPlayer"_s;
    add_child(_music_player);
    _effect_player = make<AudioStreamPlayer>();
    _effect_player->name = "EffectPlayer"_s;
    add_child(_effect_player);
    set_process(false);
    if (!Engine::is_editor_hint() && DisplayServer::get_name() != "headless"_s) {
        start_background_rendering();
    }
}

void OriginalAudioController::_exit_tree() {
    _finish_lair_melody_task();
    _prerenderer->stop();
}

// Startet den Vorab-Thread und bestellt jede Klangstelle einmal -- die mit
// Zufallsregistern zuerst, weil sie im Kampf als Erste gebraucht werden.
void OriginalAudioController::start_background_rendering() {
    background_rendering = true;
    _lair_melody_task = WorkerThreadPool::add_task(
        method(this, &OriginalAudioController::_render_lair_melodies_in_background, "_render_lair_melodies_in_background"_s));
    _prerenderer->finished_handler = method(this, &OriginalAudioController::_drain_background_renders, "_drain_background_renders"_s);
    _prerenderer->start();
    TypedArray<String> randomized;
    TypedArray<String> plain;
    for (String effect_id : effect_catalog->get_effect_ids()) {
        if (_has_random_registers(effect_catalog->get_effect(effect_id))) {
            randomized.append(effect_id);
        } else {
            plain.append(effect_id);
        }
    }
    for (String effect_id : randomized + plain) {
        _request_render(effect_id, Dictionary(), SidEffectPrerenderer::Kind::CACHE);
    }
}

void OriginalAudioController::_request_render(String effect_id, Dictionary variables, Int kind) {
    String cache_key = _cache_key(effect_id, variables);
    _render_args.set(cache_key, array({effect_id, variables}));
    _prerenderer->request(cache_key, _sequence_for(effect_id), variables, kind);
}

String OriginalAudioController::_cache_key(String effect_id, Dictionary variables) {
    return variables.is_empty() ? effect_id : "%s|%s"_s % array({effect_id, variables});
}

// Uebernimmt, was der Thread fertig hat. Eine Stelle, die bei jedem Anschlag
// anders klingen muss, bekommt sofort ihren Vorrat nachbestellt.
void OriginalAudioController::_drain_background_renders() {
    if (!background_rendering) {
        return;
    }
    for (Dictionary entry : _prerenderer->drain()) {
        String key = to_string(entry["key"_s]);
        Ref<SidEffectRenderResult> result = entry["result"_s].to<SidEffectRenderResult>();
        if (to_int(entry["kind"_s]) == SidEffectPrerenderer::Kind::VARIANT) {
            _variants.get_or_add(key, Array()).to<Array>().append(result);
            continue;
        }
        if (!_rendered.has(key)) {
            _rendered.set(key, result);
        }
        Array args = _render_args.get(key, Array()).to<Array>();
        if (args.is_empty()) {
            continue;
        }
        if (_varies_on_replay(effect_catalog->get_effect(to_string(args[0])), result)) {
            for (Int _i = 0; _i < VARIANT_POOL_SIZE; ++_i) {
                _request_render(to_string(args[0]), args[1].to<Dictionary>(), SidEffectPrerenderer::Kind::VARIANT);
            }
        }
    }
}

bool OriginalAudioController::_has_random_registers(Dictionary effect) {
    for (Variant entry : each<Variant>(effect.get("static_pokes"_s, Array()))) {
        if (truthy(entry.to<Dictionary>().get("randomized"_s, false))) {
            return true;
        }
    }
    return false;
}

// Startet Musik nur, wenn sie nicht bereits laeuft (Doppelschutz, siehe
// Klassendoku). Ruft man play_music() erneut mit derselben audio_id
// waehrend sie schon spielt, passiert nichts.
bool OriginalAudioController::play_music(String audio_id) {
    if (music_state->is_playing && music_state->current_audio_id == audio_id) {
        return true;
    }
    Dictionary event = catalog->get_event(audio_id);
    if (event.is_empty()) {
        last_warning = "OriginalAudioController: unbekannte audio_id '%s'"_s % audio_id;
        push_warning(last_warning);
        return false;
    }
    String stream_path = event.get("stream_path"_s, ""_s).to<String>();
    if (!ResourceLoader::exists(stream_path)) {
        last_warning = "OriginalAudioController: Audiodatei fehlt (noch nicht produziert): %s"_s % stream_path;
        push_warning(last_warning);
        music_state->current_audio_id = audio_id;
        music_state->is_playing = false;
        return false;
    }
    Ref<AudioStream> stream = cast<AudioStream>(load(stream_path));
    if (stream == nullptr) {
        last_warning = "OriginalAudioController: Audiodatei konnte nicht geladen werden: %s"_s % stream_path;
        push_warning(last_warning);
        return false;
    }
    // Das Manifest ist die einzige Quelle fuer die Schleife, nicht die
    // `.import`-Datei (2026-09-04, Nr. 252): dort steht `loop` seit jeher,
    // angewandt hat es niemand -- solange keine Datei da war, fiel das nicht
    // auf. Godots OGG-Importer legt `loop=false` an; wer eine Datei neu
    // einliest oder `.godot/` loescht, bekaeme sonst stillschweigend ein
    // Stueck, das nach 35 s aufhoert.
    if (is<AudioStreamOggVorbis>(stream)) {
        cast<AudioStreamOggVorbis>(stream)->loop = truthy(event.get("loop"_s, false));
        // Der zweite Durchlauf setzt hinter dem ersten Ton ein, damit an der
        // Naht der Nachhall des Schlusses steht (Abweichung Nr. 557).
        cast<AudioStreamOggVorbis>(stream)->loop_offset = to_float(event.get("loop_offset_seconds"_s, 0.0));
    }
    if (_music_player->get_playing()) {
        _music_player->stop();
    }
    _music_player->stream = stream;
    _music_player->volume_db = to_float(event.get("volume_db"_s, 0.0));
    _start(_music_player);
    music_state->current_audio_id = audio_id;
    music_state->is_playing = true;
    return true;
}

// Die Trauermusik des Todesbildschirms (`ddd.twnr.prg` Z. 3000-3046).
//
// Sie kommt nicht aus dem Manifest, sondern wird aus der Notentabelle
// SYNTHETISIERT -- wie jeder andere Originalklang im Port, nur mit einer
// eigenen Renderklasse, weil der Katalogrenderer keine Notenfolgen und
// keine Gesamtlautstaerke kennt (siehe DeathScreenMusicRenderer).
//
// Das Rendern der rund 26 Sekunden kostet spuerbar Zeit, deshalb wird der
// Stream beim ersten Abspielen erzeugt und behalten. Die Wiedergabe laeuft
// ueber denselben Musikplayer wie `play_music()`; `stop_music()` beendet
// sie.
bool OriginalAudioController::play_death_screen_music() {
    Ref<AudioStreamWAV> stream = get_death_screen_music_stream();
    if (stream == nullptr) {
        return false;
    }
    if (_music_player == nullptr) {
        last_warning = "OriginalAudioController: kein Musikplayer vorhanden"_s;
        push_warning(last_warning);
        return false;
    }
    if (_music_player->get_playing()) {
        _music_player->stop();
    }
    _music_player->stream = stream;
    _music_player->volume_db = 0.0;
    _start(_music_player);
    music_state->current_audio_id = DEATH_SCREEN_MUSIC_ID;
    music_state->is_playing = true;
    return true;
}

// Der gerenderte Stream, beim ersten Aufruf erzeugt. Oeffentlich, damit
// Tests ihn ohne Wiedergabe pruefen koennen.
Ref<AudioStreamWAV> OriginalAudioController::get_death_screen_music_stream() {
    if (_death_screen_music_stream != nullptr) {
        return _death_screen_music_stream;
    }
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    if (!renderer->load_default()) {
        last_warning = "OriginalAudioController: %s"_s % renderer->last_error;
        push_warning(last_warning);
        return nullptr;
    }
    _death_screen_music_stream = renderer->render();
    if (_death_screen_music_stream == nullptr) {
        last_warning = "OriginalAudioController: %s"_s % renderer->last_error;
        push_warning(last_warning);
    }
    return _death_screen_music_stream;
}

// Wie lange die Melodie laeuft -- der Todesbildschirm haelt so lange an.
double OriginalAudioController::get_death_screen_music_seconds() {
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    if (!renderer->load_default()) {
        return 0.0;
    }
    return renderer->total_seconds();
}

// Die drei statischen Zugaenge zur Trauermusik, nach demselben Muster wie
// play_shared_event(): fehlt das Autoload, bleibt es still.
bool OriginalAudioController::play_shared_death_screen_music() {
    Ref<OriginalAudioController> shared = find_shared();
    if (shared == nullptr) {
        return false;
    }
    return shared->play_death_screen_music();
}

double OriginalAudioController::shared_death_screen_music_seconds() {
    Ref<OriginalAudioController> shared = find_shared();
    if (shared == nullptr) {
        return 0.0;
    }
    return shared->get_death_screen_music_seconds();
}

void OriginalAudioController::stop_shared_music() {
    Ref<OriginalAudioController> shared = find_shared();
    if (shared != nullptr) {
        shared->stop_music();
    }
}

// Die beiden Melodien des Drachenhorts (Abweichung Nr. 402). Ein Hintergrund-
// auftrag rendert sie beim Spielstart; ohne ihn (Editor, Tests) entsteht der
// Stream beim ersten Abspielen.
bool OriginalAudioController::play_lair_melody(String melody_id) {
    _finish_lair_melody_task();
    if (!_lair_melodies.has(melody_id)) {
        _lair_melodies.set(melody_id, _render_lair_melody(melody_id));
    }
    Ref<AudioStreamWAV> stream = _lair_melodies[melody_id].to<AudioStreamWAV>();
    if (stream == nullptr || _music_player == nullptr) {
        last_warning = "OriginalAudioController: keine Melodie %s"_s % melody_id;
        push_warning(last_warning);
        return false;
    }
    _music_player->stop();
    _music_player->stream = stream;
    _music_player->volume_db = 0.0;
    _start(_music_player);
    music_state->current_audio_id = LAIR_MELODY_PREFIX + melody_id;
    music_state->is_playing = true;
    return true;
}

Ref<AudioStreamWAV> OriginalAudioController::_render_lair_melody(String melody_id) {
    Ref<DragonLairMelodyRenderer> renderer = make<DragonLairMelodyRenderer>();
    if (!renderer->load_melodies()) {
        return nullptr;
    }
    return renderer->render_melody(melody_id);
}

void OriginalAudioController::_render_lair_melodies_in_background() {
    Dictionary melodies;
    for (String melody_id : array_of<String>({DragonLairMelodyRenderer::ARRIVAL, DragonLairMelodyRenderer::VICTORY})) {
        melodies.set(melody_id, _render_lair_melody(melody_id));
    }
    _lair_melodies = melodies;
}

void OriginalAudioController::_finish_lair_melody_task() {
    if (_lair_melody_task >= 0) {
        WorkerThreadPool::wait_for_task_completion(_lair_melody_task);
        _lair_melody_task = -1;
    }
}

bool OriginalAudioController::play_shared_lair_melody(String melody_id) {
    Ref<OriginalAudioController> shared = find_shared();
    return shared != nullptr && shared->play_lair_melody(melody_id);
}

void OriginalAudioController::stop_music() {
    if (_music_player != nullptr && _music_player->get_playing()) {
        _music_player->stop();
    }
    music_state->is_playing = false;
}

bool OriginalAudioController::is_music_playing(String audio_id) {
    if (!music_state->is_playing) {
        return false;
    }
    if (audio_id.is_empty()) {
        return true;
    }
    return music_state->current_audio_id == audio_id;
}

// Kurzer Effekt, parallel zur laufenden Musik (eigener Player, siehe
// _ready()). Aktuell durch kein Original-Boot-/Introereignis belegt
// (siehe Klassendoku) -- bereits vollstaendig implementiert fuer
// kuenftige, belegte Effekte.
bool OriginalAudioController::play_effect(String audio_id) {
    Dictionary event = catalog->get_event(audio_id);
    if (event.is_empty()) {
        last_warning = "OriginalAudioController: unbekannte audio_id '%s'"_s % audio_id;
        push_warning(last_warning);
        return false;
    }
    String stream_path = event.get("stream_path"_s, ""_s).to<String>();
    if (!ResourceLoader::exists(stream_path)) {
        last_warning = "OriginalAudioController: Audiodatei fehlt (noch nicht produziert): %s"_s % stream_path;
        push_warning(last_warning);
        return false;
    }
    Ref<AudioStream> stream = cast<AudioStream>(load(stream_path));
    if (stream == nullptr) {
        return false;
    }
    _effect_player->stream = stream;
    _effect_player->volume_db = to_float(event.get("volume_db"_s, 0.0));
    _start(_effect_player);
    effect_state->last_audio_id = audio_id;
    effect_state->last_started_at_msec = Time::get_ticks_msec();
    return true;
}

// Spielt eine Original-Klangstelle aus dem Klangkatalog, z.B. "twna_l590"
// (die Trefferunterroutine der Weltkarte, 25 Aufrufe). Der Stream wird beim
// ersten Aufruf synthetisiert und danach wiederverwendet.
//
// Gibt false zurueck, wenn die Kennung unbekannt ist oder die Stelle
// nachweislich nichts Hoerbares erzeugt (Fortsetzungszeilen ohne Gate) --
// in beiden Faellen steht der Grund in last_warning.
bool OriginalAudioController::play_original_effect(String effect_id, Dictionary variables) {
    Ref<SidEffectRenderResult> rendered = get_rendered_effect(effect_id, variables);
    if (rendered == nullptr) {
        return false;
    }
    if (!rendered->is_audible()) {
        last_warning =
            "OriginalAudioController: Klangstelle '%s' erzeugt keinen Ton (%s)"_s % array({effect_id, ", "_s.join(rendered->warnings)});
        return false;
    }
    _effect_player->stream = rendered->stream;
    _effect_player->volume_db = 0.0;
    _start(_effect_player);
    effect_state->last_audio_id = effect_id;
    effect_state->last_started_at_msec = Time::get_ticks_msec();
    _current_loop_seconds = rendered->sweep_seconds;
    _begin_screen_flashes(rendered);
    effect_started.emit(effect_id);
    return true;
}

// Spielt den Klang eines SPIELEREIGNISSES, z.B. "world_combat_enemy_parries".
//
// Das ist der Weg, den Spielsysteme nehmen sollen -- nicht
// play_original_effect() mit einer Zeilennummer. Welche Zeile zu welchem
// Ereignis gehoert, steht belegt in data/audio/sound_effect_events.json
// (Stufe A4); im Spielcode hat eine Zeilennummer nichts verloren.
//
// Ein unbekanntes Ereignis ist kein Fehler: es wird gewarnt und still
// weitergespielt, damit ein Tippfehler in einer Kennung nicht das Spiel
// anhaelt.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 120): hier stand als Begruendung
// "228 Ausloeserstellen ausserhalb der Weltkarte sind noch nicht benannt".
// Das war der Stand des Bautags -- die Zuordnung ist fuer alle achtzehn
// Treiber vollstaendig (`uncovered_sites: 0`). Ein unbekannter Name ist
// deshalb heute keine Luecke mehr, sondern ein Fehler des Aufrufers; genau
// darum prueft `tests/test_sound_event_wiring_coverage.gd`, dass jede im
// Spielcode verdrahtete Kennung im Katalog steht.
bool OriginalAudioController::play_event(String event_id, Dictionary variables) {
    return _play_effect_chain_head(effect_fallthrough_chain(_effect_id_for_event(event_id)), variables);
}

// Die Klangstelle eines Ereignisses, "" wenn es keine hat. Setzt dabei
// `last_warning` -- Aufrufer muessen die Warnung nicht selbst formulieren.
String OriginalAudioController::_effect_id_for_event(String event_id) {
    if (event_id.is_empty()) {
        return ""_s;
    }
    if (!event_catalog->has_event(event_id)) {
        last_warning = "OriginalAudioController: Ereignis '%s' ist nicht zugeordnet"_s % event_id;
        return ""_s;
    }
    String effect_id = event_catalog->get_effect_id(event_id);
    if (effect_id.is_empty()) {
        last_warning = "OriginalAudioController: Ereignis '%s' hat keine Klangstelle"_s % event_id;
    }
    return effect_id;
}

// Die Klangstellen, die EIN `GOSUB` des Originals abarbeitet: die
// angesprungene Zeile und alles, was ohne `RETURN` dahinter folgt.
//
// Der Beleg ist `twnm`/`twnp` Z. 30053, der Wandstoss -- die Zeile hat kein
// `RETURN` und faellt nach Z. 30054 durch:
//
//   30053 POKE53281,2:SYS6041:...:J=9^40:POKE53281,.
//   30054 SYS6041:POKES+5,41:POKES+1,20+FNR(20):POKES+4,129:RETURN
//
// `GOSUB30053` spielt also beide Zeilen nacheinander, `GOSUB30054` (elf
// weitere Aufrufer) nur die zweite. Welche Zeile durchfaellt, rechnet
// `tools/extract_sound_effects.py::build_fallthroughs()` aus dem
// Kontrollfluss und legt es als `falls_through_to` in den Katalog; hier wird
// es nur nachgeschlagen.
//
// NICHT dasselbe wie `sequence` (siehe _sequence_for()): dort ergeben mehrere
// Zeilen EINEN Klang mit gemeinsamem Zeitstrahl. Hier sind es zwei eigene
// Klaenge nacheinander -- die zweite Zeile faengt mit `SYS6041` an, raeumt
// also die Stimme des ersten ab.
//
// Der `has()`-Abbruch ist eine Schleifenbremse, kein erwarteter Fall: eine
// Ringverkettung waere ein Katalogfehler.
TypedArray<String> OriginalAudioController::effect_fallthrough_chain(String effect_id) {
    TypedArray<String> chain;
    String current = effect_id;
    while (!current.is_empty() && !chain.has(current)) {
        chain.append(current);
        current = to_string(effect_catalog->get_effect(current).get("falls_through_to"_s, ""_s));
    }
    return chain;
}

// Spielt das erste HOERBARE Glied und stellt den Rest vorne in die
// Warteschlange -- vor alles, was dort schon steht. Ein stummes Glied haelt
// nicht auf, es wird uebersprungen.
bool OriginalAudioController::_play_effect_chain_head(TypedArray<String> effects, Dictionary variables) {
    TypedArray<String> pending = effects.duplicate();
    while (!pending.is_empty()) {
        String effect_id = pending.pop_front();
        if (!play_original_effect(effect_id, variables)) {
            continue;
        }
        for (Int index = pending.size() - 1; index > -1; --index) {
            _chain_effects.push_front(pending[index]);
        }
        _chain_active = !_chain_effects.is_empty();
        _chain_wait_seconds = _wait_before_next_link(effect_id);
        _update_processing();
        return true;
    }
    return false;
}

// Bis zum naechsten Glied: der Schleifentakt, wenn das Original hier in einer
// Schleife anschlaegt (Nr. 400), sonst die gemessene Klangdauer. Das letzte
// Glied klingt immer aus.
double OriginalAudioController::_wait_before_next_link(String effect_id) {
    if (_chain_active && _chain_strike_seconds.has(effect_id)) {
        return to_float(_chain_strike_seconds[effect_id]);
    }
    return _current_effect_duration();
}

// Mehrere Ereignisse NACHEINANDER anschlagen, jedes wenn das vorige zu Ende
// ist -- nicht alle im selben Bild.
//
// Gebraucht wird das ueberall dort, wo das Original zwei Klangzeilen ohne
// Warteschleife dazwischen abarbeitet. Der Waechterkampf der Schaedelfeste ist
// der deutlichste Fall:
//
//   580 SYS6041:...:POKES+5,9:POKES+4,129      Hieb: Gate
//   582 FORI=9TO35:POKES+1,I:NEXT:...:RETURN   Hieb: die Rampe IST die Dauer
//   622 K=FNR(20):IFK<3GOTO630                 sofort danach der Wurf
//   630 ...:SYS6041:POKES+5,10:...             Treffer: neues Gate
//
// Zwischen dem Ende der Rampe und dem naechsten `SYS6041` steht keine einzige
// Warteschleife: das Original spielt den zweiten Klang, sobald der erste
// ausgelaufen ist. Genau das tut diese Kette -- die Wartezeit ist die
// **gemessene Dauer** des laufenden Gliedes, kein gewaehlter Abstand.
//
// Ohne sie bliebe von einem Angriff nur ein Klang uebrig: `play_event()`
// ersetzt den Stream des Effektspielers, der zweite Anschlag im selben Bild
// schnitte den ersten also ab.
//
// Ein stummes Glied (unbekanntes Ereignis, Stelle ohne Ton) haelt die Kette
// nicht auf -- sie rueckt sofort zum naechsten weiter. Rueckgabe ist wie bei
// play_event() der Erfolg des ERSTEN hoerbaren Gliedes.
bool OriginalAudioController::play_event_chain(Array event_ids, Dictionary variables) {
    _chain_effects.clear();
    _chain_wait_seconds = 0.0;
    _chain_active = false;
    _chain_strike_seconds.clear();
    TypedArray<String> queued;
    for (Variant entry : event_ids) {
        double strike = event_catalog->get_strike_seconds(to_string(entry));
        if (strike > 0.0) {
            _chain_strike_seconds.set(_effect_id_for_event(to_string(entry)), strike);
        }
        queued.append_array(effect_fallthrough_chain(_effect_id_for_event(to_string(entry))));
    }
    // Die Vorbelegung gilt fuer JEDES Glied der Kette. Klangstellen ohne
    // die betreffende Variable ignorieren sie -- der Renderer wertet nur
    // aus, was in ihren eigenen Ausdruecken steht.
    _chain_variables = variables.duplicate();
    return _play_effect_chain_head(queued, variables);
}

// Der Anschlagtakt eines Ereignisses am geteilten Controller, 0 ohne Schleife
// oder ohne Controller (Nr. 400).
double OriginalAudioController::shared_strike_seconds(String event_id) {
    Ref<OriginalAudioController> shared = find_shared();
    return shared != nullptr ? shared->event_catalog->get_strike_seconds(event_id) : 0.0;
}

// Wie lange diese Ereignisse als Kette klingen (Nr. 353) -- fuer Bilder,
// die mit einem spaeteren Glied zusammenfallen sollen.
double OriginalAudioController::get_event_chain_seconds(Array event_ids) {
    double seconds = 0.0;
    for (Variant entry : event_ids) {
        seconds += get_effect_chain_seconds(effect_fallthrough_chain(_effect_id_for_event(to_string(entry))));
    }
    return seconds;
}

double OriginalAudioController::get_effect_chain_seconds(Array effect_ids) {
    double seconds = 0.0;
    for (String effect_id : each<String>(effect_ids)) {
        Ref<SidEffectRenderResult> rendered = _rendered.get(effect_id).to<SidEffectRenderResult>();
        if (rendered == nullptr) {
            rendered = get_rendered_effect(effect_id);
        }
        if (rendered != nullptr && rendered->is_audible()) {
            seconds += rendered->duration_seconds;
        }
    }
    return seconds;
}

// Dasselbe am geteilten Controller, ohne ihn vorher zu suchen (siehe
// play_shared_event()).
bool OriginalAudioController::play_shared_event_chain(Array event_ids, Dictionary variables) {
    Ref<OriginalAudioController> shared = find_shared();
    if (shared == nullptr) {
        return false;
    }
    return shared->play_event_chain(event_ids, variables);
}

// Ein Ereignis HINTEN an die Kette haengen, statt den laufenden Klang
// abzuschneiden.
//
// Gebraucht wird das dort, wo die Klaenge nicht aus einer Aktion stammen,
// sondern aus dem Textfluss: der Abspann der Schaedelfeste meldet Explosion
// (Z. 5030) und Druckwelle (Z. 5042) als zwei getrennte Schritte an, zwischen
// denen im Port nichts liegt. Ohne Anhaengen bliebe von der Explosion nichts
// uebrig.
//
// Laeuft gerade nichts, ist das schlicht `play_event()`.
bool OriginalAudioController::enqueue_event(String event_id) {
    TypedArray<String> effects = effect_fallthrough_chain(_effect_id_for_event(event_id));
    if (effects.is_empty()) {
        return false;
    }
    if (_chain_active || _chain_wait_seconds > 0.0) {
        _chain_effects.append_array(effects);
        _chain_active = true;
        _update_processing();
        return true;
    }
    return _play_effect_chain_head(effects);
}

// Dasselbe am geteilten Controller.
bool OriginalAudioController::enqueue_shared_event(String event_id) {
    Ref<OriginalAudioController> shared = find_shared();
    if (shared == nullptr) {
        return false;
    }
    return shared->enqueue_event(event_id);
}

// Wartet die Kette gerade auf das naechste Glied?
bool OriginalAudioController::is_chaining() {
    return _chain_active;
}

// Alles Ausstehende verwerfen. Der laufende Klang selbst wird nicht
// abgebrochen -- nur die noch nicht angeschlagenen Glieder verfallen.
void OriginalAudioController::reset_event_chain() {
    _chain_effects.clear();
    _chain_wait_seconds = 0.0;
    _chain_active = false;
    _update_processing();
}

bool OriginalAudioController::_start_next_chain_effect() {
    while (!_chain_effects.is_empty()) {
        String effect_id = _chain_effects.pop_front();
        if (!play_original_effect(effect_id, _chain_variables)) {
            // Kein Ton an dieser Stelle -- weiter, ohne Wartezeit.
            continue;
        }
        _chain_active = !_chain_effects.is_empty();
        _chain_wait_seconds = _wait_before_next_link(effect_id);
        _update_processing();
        return true;
    }
    _chain_active = false;
    _chain_wait_seconds = 0.0;
    _update_processing();
    return false;
}

// Die Dauer des laufenden Klangs fuer Aufrufer, die ihn ausklingen lassen.
double OriginalAudioController::get_current_effect_seconds() {
    return _current_effect_duration();
}

// Wie lange das Original an der Klangschleife des laufenden Effekts noch
// haengt (Abweichung Nr. 393). NICHT die Klangdauer: der Ausklang laeuft im
// SID weiter, waehrend BASIC schon den naechsten Text druckt. 0, wenn der
// Effekt keine Schleife hat oder sie vorbei ist.
double OriginalAudioController::get_current_loop_seconds() {
    double elapsed = double(Time::get_ticks_msec() - effect_state->last_started_at_msec) / 1000.0;
    return maxf(_current_loop_seconds - elapsed, 0.0);
}

// Nr. 505: wie lange das Original an den Klaengen des laufenden Zuges noch
// haengt -- die ausstehenden Glieder ganz, das letzte nur bis zum Ende seiner
// Schleife.
double OriginalAudioController::get_remaining_turn_seconds() {
    if (!_chain_active) {
        return get_current_loop_seconds();
    }
    double seconds = _chain_wait_seconds + get_effect_chain_seconds(_chain_effects.slice(0, -1));
    Ref<SidEffectRenderResult> last = get_rendered_effect(_chain_effects[-1], _chain_variables);
    return seconds + (last != nullptr ? last->sweep_seconds : 0.0);
}

double OriginalAudioController::shared_remaining_turn_seconds() {
    Ref<OriginalAudioController> shared = find_shared();
    return shared != nullptr ? shared->get_remaining_turn_seconds() : 0.0;
}

// Dasselbe am geteilten Controller, 0 ohne einen.
double OriginalAudioController::shared_current_loop_seconds() {
    Ref<OriginalAudioController> shared = find_shared();
    return shared != nullptr ? shared->get_current_loop_seconds() : 0.0;
}

// Die Dauer des zuletzt angeschlagenen Effekts, 0 wenn er unbekannt ist.
double OriginalAudioController::_current_effect_duration() {
    Ref<SidEffectRenderResult> rendered = _rendered.get(effect_state->last_audio_id).to<SidEffectRenderResult>();
    return rendered != nullptr ? rendered->duration_seconds : 0.0;
}

// Ein Zeitschritt der Klangfolge. `_process()` ruft das; Tests takten es von
// Hand, weil ein Autoload im Editor-Testlauf keinen verlaesslichen Frametakt
// hat.
// Heruntergezaehlt wird auch dann, wenn kein Glied mehr aussteht: nur so
// weiss enqueue_event(), ob der laufende Klang noch spielt.
void OriginalAudioController::advance_event_chain(double delta) {
    if (_chain_wait_seconds <= 0.0) {
        return;
    }
    _chain_wait_seconds -= delta;
    if (_chain_wait_seconds > 0.0) {
        return;
    }
    // Was ueber den Takt hinausging, wird beim naechsten Anschlag abgezogen:
    // sonst dehnt der Bildtakt fuenfzig Anschlaege um eine halbe Sekunde.
    double late = -_chain_wait_seconds;
    _chain_wait_seconds = 0.0;
    if (_chain_active) {
        _start_next_chain_effect();
        if (_chain_active && _chain_strike_seconds.has(effect_state->last_audio_id)) {
            _chain_wait_seconds = maxf(_chain_wait_seconds - late, 0.001);
        }
    } else {
        _update_processing();
    }
}

// Spielt die `index`-te Klangstelle eines Ereignisses.
//
// Gedacht fuer die Sprunglisten des Originals: `twna` Z. 582 lautet
// `ONPEEK(49157)GOSUB584,585,585,586,584` -- der Reisemodus (1-5) waehlt
// unmittelbar den Klang aus. Die Reihenfolge der `effect_ids` im Katalog IST
// diese Liste, `index` ist also `Modus - 1`.
//
// Damit bleibt die Verteilungstabelle in den Daten und wandert nicht als
// `match`-Block in den Spielcode: kommt eine weitere ON..GOSUB-Liste dazu,
// reicht ein neuer Katalogeintrag.
bool OriginalAudioController::play_event_variant(String event_id, Int index) {
    if (event_id.is_empty()) {
        return false;
    }
    if (!event_catalog->has_event(event_id)) {
        last_warning = "OriginalAudioController: Ereignis '%s' ist nicht zugeordnet"_s % event_id;
        return false;
    }
    String effect_id = event_catalog->get_effect_id_at(event_id, index);
    if (effect_id.is_empty()) {
        last_warning = "OriginalAudioController: Ereignis '%s' hat keine Klangstelle %d"_s % array({event_id, index});
        return false;
    }
    // Auch eine Variante ist ein `GOSUB` und spielt alles mit, was ohne
    // `RETURN` dahinter steht (siehe effect_fallthrough_chain()).
    return _play_effect_chain_head(effect_fallthrough_chain(effect_id));
}

// Rendert eine Klangstelle (oder liefert sie aus dem Zwischenspeicher).
// null, wenn die Kennung nicht im Katalog steht.
// `variables` geht als Vorbelegung an den Renderer und **in den
// Zwischenspeicherschluessel** -- dieselbe Klangzeile mit anderem `Z` ist
// ein anderes Ergebnis (Abweichung Nr. 148).
Ref<SidEffectRenderResult> OriginalAudioController::get_rendered_effect(String effect_id, Dictionary variables) {
    _drain_background_renders();
    String cache_key = _cache_key(effect_id, variables);
    Ref<SidEffectRenderResult> cached = _rendered.get(cache_key).to<SidEffectRenderResult>();
    if (cached != nullptr && !_varies_on_replay(effect_catalog->get_effect(effect_id), cached)) {
        return cached;
    }
    // Nr. 351: eine vorab gewuerfelte Fassung nehmen und eine neue bestellen.
    if (cached != nullptr && background_rendering) {
        _request_render(effect_id, variables, SidEffectPrerenderer::Kind::VARIANT);
        Array pool = _variants.get(cache_key, Array()).to<Array>();
        if (!pool.is_empty()) {
            Ref<SidEffectRenderResult> variant = pool.pop_front().to<SidEffectRenderResult>();
            _rendered.set(cache_key, variant);
            return variant;
        }
        // Vorrat gerade leer (viele Treffer kurz hintereinander): lieber die
        // letzte Fassung noch einmal als ein stehendes Bild.
        return cached;
    }
    if (!effect_catalog->has_effect(effect_id)) {
        last_warning = "OriginalAudioController: unbekannte Klangstelle '%s'"_s % effect_id;
        push_warning(last_warning);
        return nullptr;
    }
    Ref<SidEffectRenderResult> rendered = _renderer->render_sequence(_sequence_for(effect_id), variables);
    if (rendered->has_errors()) {
        last_warning = "OriginalAudioController: '%s' nicht renderbar: %s"_s % array({effect_id, ", "_s.join(rendered->errors)});
        push_warning(last_warning);
    }
    _rendered.set(cache_key, rendered);
    return rendered;
}

// Die Katalogzeilen, die zusammen EINEN Klang ergeben.
//
// Das Original verteilt einen Klang oft ueber mehrere BASIC-Zeilen -- Gate
// und Huellkurve auf der einen, die Tonhoehe auf der naechsten. Welche
// zusammengehoeren, rechnet `tools/extract_sound_effects.py` aus dem
// Kontrollfluss des Treibers und legt es als `sequence` in den Katalog; hier
// wird es nur nachgeschlagen. Ohne Eintrag ist die Zeile fuer sich allein
// ein Klang -- der Regelfall.
Array OriginalAudioController::_sequence_for(String effect_id) {
    Dictionary effect = effect_catalog->get_effect(effect_id);
    Array ids = effect.get("sequence"_s, Array()).to<Array>();
    if (ids.is_empty()) {
        return array({effect});
    }
    Array sequence;
    for (Variant entry : ids) {
        Dictionary member = effect_catalog->get_effect(to_string(entry));
        if (member.is_empty()) {
            continue;
        }
        sequence.append(member);
    }
    return !sequence.is_empty() ? sequence : array({effect});
}

// Klingt diese Stelle bei jedem Anschlag anders? Zwei Gruende, und sie wiegen
// verschieden schwer.
//
// **1. Gewuerfelte Register.** Ein Drittel der Klangstellen wuerfelt die
// Tonhoehe: `twna` Z. 591 `POKES+1,40+FNR(50)`, Z. 592 `20+FNR(20)`, dazu die
// wortgleichen Kopien in `twnm`/`twnn`/`twnp` Z. 30052/30054 -- insgesamt 21
// Stellen, alle am Frequenzregister. Das Original wuerfelt bei **jedem**
// Aufruf neu; im Kampf klingt deshalb kein Treffer wie der vorige. Hier gibt
// es keine Ausnahme fuer lange Klaenge: eine eingefrorene Tonhoehe waere
// hoerbar falsch, ein Ruckler nicht.
//
// **2. Die Rauschphase.** Das Schieberegister laeuft ebenfalls weiter (siehe
// `SidEffectRenderer.noise_phase`), aber der Unterschied ist klein --
// hoerbar nur bei sehr kurzen Stoessen. Dafuer lohnt kein Neurendern, wenn es
// nicht mehr in ein Bild passt (siehe REPLAY_RENDER_MAX_SECONDS).
bool OriginalAudioController::_varies_on_replay(Dictionary effect, Ref<SidEffectRenderResult> rendered) {
    for (Variant entry : each<Variant>(effect.get("static_pokes"_s, Array()))) {
        if (truthy(entry.to<Dictionary>().get("randomized"_s, false))) {
            return true;
        }
    }
    if (_sweeps_roll_dice(effect)) {
        return true;
    }
    if (rendered->duration_seconds > REPLAY_RENDER_MAX_SECONDS) {
        return false;
    }
    for (Dictionary entry : rendered->voices) {
        if (truthy(entry.get("is_noise"_s, false))) {
            return true;
        }
    }
    return false;
}

// Nr. 396: dieselbe Regel fuer Schleifen, deren RUMPF wuerfelt -- etwa die
// Trainingsschlaege (`POKES+1,20+FNR(20)` je Durchlauf). Der Wurf steckt dort
// im Ausdruck des Schleifenereignisses, nicht in einem festen Register.
bool OriginalAudioController::_sweeps_roll_dice(Dictionary effect) {
    for (Variant sweep : each<Variant>(effect.get("sweeps"_s, Array()))) {
        for (Variant event : each<Variant>(sweep.to<Dictionary>().get("body_events"_s, Array()))) {
            String expression = str(event.to<Dictionary>().get("expression"_s, ""_s));
            if (expression.contains("RND"_s) || expression.contains("FNR"_s)) {
                return true;
            }
        }
    }
    return false;
}

// Leert den Renderzwischenspeicher -- nur fuer Tests und fuer den Fall, dass
// der Katalog zur Laufzeit neu geladen wurde.
void OriginalAudioController::clear_rendered_effects() {
    _rendered.clear();
}

bool OriginalAudioController::is_flashing() {
    return _flash_active;
}

void OriginalAudioController::_begin_screen_flashes(Ref<SidEffectRenderResult> rendered) {
    // Nr. 510: schneidet ein neuer Klang den alten ab, endet auch dessen
    // Blitz -- sonst bliebe der Schirm in seiner Farbe stehen.
    if (_flash_active) {
        _flash_active = false;
        screen_flash_finished.emit();
    }
    _flash_steps = rendered->flash_steps;
    _flash_index = 0;
    _flash_elapsed = 0.0;
    _flash_duration = rendered->duration_seconds;
    if (_flash_steps.is_empty()) {
        _flash_active = false;
        _update_processing();
        return;
    }
    _flash_active = true;
    _update_processing();
    // Alles, was bei 0 s liegt, gehoert zum Anschlag des Tones -- sofort, nicht
    // erst im naechsten Frame.
    _emit_due_flashes();
}

// Der Bildtakt laeuft, solange EINE der beiden Zeitachsen ihn braucht: die
// Blitzfolge eines Effekts oder eine laufende/wartende Klangfolge.
void OriginalAudioController::_update_processing() {
    set_process(_flash_active || _chain_active || _chain_wait_seconds > 0.0);
}

void OriginalAudioController::_process(double delta) {
    advance_event_chain(delta);
    if (!_flash_active) {
        _update_processing();
        return;
    }
    _flash_elapsed += delta;
    _emit_due_flashes();
    if (_flash_index >= _flash_steps.size() && _flash_elapsed >= _flash_duration) {
        _flash_active = false;
        _update_processing();
        screen_flash_finished.emit();
    }
}

void OriginalAudioController::_emit_due_flashes() {
    while (_flash_index < _flash_steps.size()) {
        Dictionary step = _flash_steps[_flash_index];
        if (to_float(step.get("time_seconds"_s, 0.0)) > _flash_elapsed) {
            return;
        }
        _flash_index += 1;
        screen_flash_changed.emit(to_int(step.get("register"_s, 53281)), to_int(step.get("color_index"_s, 0)));
    }
}

static const ClassBinder<OriginalAudioController> binder_OriginalAudioController(
    "OriginalAudioController", "res://scripts/audio/original_audio_controller.gd", [](ClassInfo& c) {
        c.field("catalog", &OriginalAudioController::catalog);
        c.method("_start", &OriginalAudioController::_start);
        c.method("play_shared_event", &OriginalAudioController::play_shared_event, [] { return array({Dictionary()}); });
    });

}  // namespace ddd
