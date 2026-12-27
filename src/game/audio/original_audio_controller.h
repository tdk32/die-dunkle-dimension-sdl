// Uebersetzt aus scripts/audio/original_audio_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class OriginalAudioCatalog;
class OriginalMusicState;
class OriginalSoundEffectCatalog;
class OriginalSoundEffectState;
class SidEffectPrerenderer;
class SidEffectRenderResult;
class SidEffectRenderer;
class SoundEffectEventCatalog;

// Zentrale Audioverwaltung fuer Boot/Intro/Startmenue/Charaktererstellung
// (siehe docs/boot_intro_audio_implementation_decision.md,
// Architekturregel "Keine AudioStreamPlayer-Erzeugung in einzelnen
// Introbildschirm-Skripten"). Diese Klasse kennt keine Szenen und wechselt
// nie selbst die Szene -- Aufrufer (z.B. OriginalIntroController) fragen
// nur Wiedergabe/Stop an.
//
// Drei Musikereignisse sind belegt: `title_theme` (unsere Auflage,
// `ddd.musc`, siehe docs/original_boot_intro_audio_inventory.md) sowie seit
// dem 2026-08-20 `g64_intro_theme_dsnd` und `g64_intro_theme_dtun`, die
// beiden Stuecke der G64-Introengine (live gemessen, siehe
// docs/g64_intro_scroll_speed_measurement.md Abschnitt 5). Keine der drei
// Audiodateien wurde bisher produziert (siehe
// Entscheidungsdokument Abschnitt 3); play_music() behandelt einen
// fehlenden Stream als stillen No-Op mit Warnung, nicht als Fehler, damit
// die Zustandsmaschine unabhaengig vom Vorhandensein des Assets korrekt
// funktioniert und testbar bleibt.
//
// Seit Stufe A3 kommt der zweite Weg dazu: play_original_effect() spielt eine
// der 243 aus den Originaltreibern extrahierten Klangstellen, die zur Laufzeit
// synthetisiert wird (SidEffectRenderer). Diese Effekte brauchen keine
// Audiodatei -- sie stehen als SID-Registerfolge im Katalog.
class OriginalAudioController : public Node {
    DDD_CLASS(OriginalAudioController, Node)
public:
    // Kennung der Todesbildschirm-Musik im `music_state`. Sie steht bewusst
    // NICHT im Audiomanifest: dort liegen Dateien, hier wird synthetisiert.
    inline static const String DEATH_SCREEN_MUSIC_ID = "death_screen_dirge"_s;
    // **Abweichung Nr. 351:** im laufenden Spiel rendert ein eigener Thread alle
    // Klangstellen vorab, und fuer Stellen mit Zufallsregistern haelt er einen
    // kleinen Vorrat frisch gewuerfelter Fassungen bereit (SidEffectPrerenderer).
    // Vorher lief die Synthese im Bild des Anschlags -- Text und Bild standen
    // im Mittel 77 ms, bei langen Stellen bis 760 ms. Im Editor und ohne
    // Fenster bleibt alles synchron: die Pruefmasse lesen den Zustand direkt
    // nach dem Anschlag.
    static constexpr Int VARIANT_POOL_SIZE = 3;
    inline static const String LAIR_MELODY_PREFIX = "dragon_lair_melody_"_s;
    // Bis zu welcher Laenge ein Neurendern allein wegen der **Rauschphase** lohnt.
    //
    // Gemessen, nicht gewaehlt: das Rendern kostet rund **55 ms je Sekunde
    // Signal** (`twna_l584` 0,020 s -> 2,0 ms; `twna_l590` 0,262 s -> 16,5 ms;
    // `twna_l586` 2,007 s -> 110 ms). Ein Bild bei 60 Hz hat 16,7 ms. Bis etwa
    // einer Viertelsekunde Signal passt ein Neurendern also in ein Bild, darueber
    // nicht mehr.
    //
    // **Gilt nicht fuer gewuerfelte Register** -- die werden immer neu gerollt,
    // egal wie lang der Klang ist (siehe `_varies_on_replay()`). Der teuerste
    // Fall dabei ist `twna_l592` mit 0,766 s, also rund 42 ms je Anschlag. In
    // einem zugbasierten Kampf, in dem ohnehin Text erscheint, faellt das nicht
    // auf; eine eingefrorene Tonhoehe schon.
    static constexpr double REPLAY_RENDER_MAX_SECONDS = 0.25;

    // Bildschirmfarbe waehrend eines Effekts. `register` ist 53280 (Rahmen) oder
    // 53281 (Hintergrund), `color_index` der C64-Farbindex 0-15, den der
    // Original-POKE schreibt.
    //
    // Ton und Blitz sind im Original EIN Ereignis (dieselbe BASIC-Zeile setzt SID
    // und Bildschirmfarbe). Deshalb liegt der Blitz hier am Klangcontroller und
    // nicht in einer eigenen Animation -- wer den Effekt startet, bekommt beides
    // oder nichts.
    Signal screen_flash_changed{this, "screen_flash_changed"_s};  // register, color_index
    // Der Effekt ist zu Ende; Aufrufer setzen die Bildschirmfarben auf ihren
    // eigenen Ruhezustand zurueck.
    Signal screen_flash_finished{this, "screen_flash_finished"_s};
    // Eine Klangstelle beginnt zu klingen -- jeder Anschlag einer Kette einzeln.
    // Der Dauerabgleich haelt die Folge gegen die des Originals.
    Signal effect_started{this, "effect_started"_s};  // effect_id

    Ref<OriginalAudioCatalog> catalog;
    Ref<OriginalSoundEffectCatalog> effect_catalog;
    Ref<SoundEffectEventCatalog> event_catalog;
    Ref<OriginalMusicState> music_state;
    Ref<OriginalSoundEffectState> effect_state;
    // Schleifendauer des zuletzt angeschlagenen Effekts, siehe
    // get_current_loop_seconds().
    double _current_loop_seconds = 0.0;
    String last_warning;
    // Einmal gerendert, dann behalten -- 26 Sekunden Synthese kosten Zeit.
    Ref<AudioStreamWAV> _death_screen_music_stream;
    Ref<AudioStreamPlayer> _music_player;
    Ref<AudioStreamPlayer> _effect_player;
    Ref<SidEffectRenderer> _renderer;
    // Gerenderte Streams je effect_id. Das Rendern einer Klangstelle kostet
    // spuerbar Zeit (bis zu 6 s Signal bei 44,1 kHz), und dieselben drei
    // Kampfunterroutinen werden pro Kampf dutzendfach gerufen.
    Dictionary _rendered;
    bool background_rendering = false;
    Ref<SidEffectPrerenderer> _prerenderer;
    Dictionary _variants;
    // Schluessel -> [effect_id, variables], damit ein fertiges Ergebnis seine
    // Nachbestellung kennt.
    Dictionary _render_args;
    Dictionary _lair_melodies;
    Int _lair_melody_task = -1;
    TypedArray<Dictionary> _flash_steps;
    // Vorbelegte BASIC-Variablen der laufenden Kette (siehe play_event_chain()).
    Dictionary _chain_variables;
    Int _flash_index = 0;
    double _flash_elapsed = 0.0;
    double _flash_duration = 0.0;
    bool _flash_active = false;
    // Noch nicht angeschlagene Glieder einer Klangfolge (siehe
    // play_event_chain()) und die Restzeit des gerade laufenden Gliedes.
    //
    // Die Warteschlange fuehrt KLANGSTELLEN, nicht Ereignisse: ein Ereignis kann
    // im Original mehrere Zeilen abarbeiten (siehe effect_fallthrough_chain()),
    // und dann muessen dessen Glieder vor den noch ausstehenden Ereignissen
    // drankommen. Eine Ereigniswarteschlange koennte das nicht ausdruecken.
    TypedArray<String> _chain_effects;
    double _chain_wait_seconds = 0.0;
    bool _chain_active = false;
    // Klangstelle -> Anschlagtakt der laufenden Kette (Nr. 400).
    Dictionary _chain_strike_seconds;

    OriginalAudioController();
    void _start(Ref<AudioStreamPlayer> player);
    static Ref<OriginalAudioController> find_shared();
    static bool play_shared_event(String event_id, Dictionary variables = Dictionary());
    void _ready() override;
    void _exit_tree() override;
    void start_background_rendering();
    void _request_render(String effect_id, Dictionary variables, Int kind);
    String _cache_key(String effect_id, Dictionary variables);
    void _drain_background_renders();
    bool _has_random_registers(Dictionary effect);
    bool play_music(String audio_id);
    bool play_death_screen_music();
    Ref<AudioStreamWAV> get_death_screen_music_stream();
    double get_death_screen_music_seconds();
    static bool play_shared_death_screen_music();
    static double shared_death_screen_music_seconds();
    static void stop_shared_music();
    bool play_lair_melody(String melody_id);
    static Ref<AudioStreamWAV> _render_lair_melody(String melody_id);
    void _render_lair_melodies_in_background();
    void _finish_lair_melody_task();
    static bool play_shared_lair_melody(String melody_id);
    void stop_music();
    bool is_music_playing(String audio_id = ""_s);
    bool play_effect(String audio_id);
    bool play_original_effect(String effect_id, Dictionary variables = Dictionary());
    bool play_event(String event_id, Dictionary variables = Dictionary());
    String _effect_id_for_event(String event_id);
    TypedArray<String> effect_fallthrough_chain(String effect_id);
    bool _play_effect_chain_head(TypedArray<String> effects, Dictionary variables = Dictionary());
    double _wait_before_next_link(String effect_id);
    bool play_event_chain(Array event_ids, Dictionary variables = Dictionary());
    static double shared_strike_seconds(String event_id);
    double get_event_chain_seconds(Array event_ids);
    double get_effect_chain_seconds(Array effect_ids);
    static bool play_shared_event_chain(Array event_ids, Dictionary variables = Dictionary());
    bool enqueue_event(String event_id);
    static bool enqueue_shared_event(String event_id);
    bool is_chaining();
    void reset_event_chain();
    bool _start_next_chain_effect();
    double get_current_effect_seconds();
    double get_current_loop_seconds();
    double get_remaining_turn_seconds();
    static double shared_remaining_turn_seconds();
    static double shared_current_loop_seconds();
    double _current_effect_duration();
    void advance_event_chain(double delta);
    bool play_event_variant(String event_id, Int index);
    Ref<SidEffectRenderResult> get_rendered_effect(String effect_id, Dictionary variables = Dictionary());
    Array _sequence_for(String effect_id);
    bool _varies_on_replay(Dictionary effect, Ref<SidEffectRenderResult> rendered);
    bool _sweeps_roll_dice(Dictionary effect);
    void clear_rendered_effects();
    bool is_flashing();
    void _begin_screen_flashes(Ref<SidEffectRenderResult> rendered);
    void _update_processing();
    void _process(double delta) override;
    void _emit_due_flashes();
};

}  // namespace ddd
