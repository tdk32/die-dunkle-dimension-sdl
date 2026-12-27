// Uebersetzt aus scripts/audio/sid_effect_render_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Effektsynthese: der fertige Stream UND die Bildschirmblitze.
//
// Beides gehoert zusammen. Im Original ist ein Kampftreffer EIN Ereignis: die
// Zeile setzt in derselben Anweisungsfolge die SID-Register und POKE53280/53281
// (siehe docs/original_sound_effect_analysis.md Abschnitt 5). Wer den Ton in
// einen AudioStreamPlayer und den Blitz in eine getrennte Animation legt, hat
// zwei Ereignisse, die auseinanderlaufen koennen.
class SidEffectRenderResult : public RefCounted {
    DDD_CLASS(SidEffectRenderResult, RefCounted)
public:
    // Kennung aus dem Katalog, z.B. "twna_l590".
    String effect_id;
    // Fertig gerendertes Signal; null, wenn nichts Hoerbares entsteht.
    Ref<AudioStreamWAV> stream;
    // Gesamtdauer des Streams.
    double duration_seconds = 0.0;
    // Dauer allein der Frequenzschleifen (Summe der gemessenen Sweepdauern).
    //
    // Das ist NICHT dasselbe wie duration_seconds, und der Unterschied ist eine
    // echte Eigenschaft des Originals: die BASIC-Schleife rampt die Tonhoehe,
    // danach klingt der Ton auf der zuletzt gesetzten Frequenz weiter, bis die
    // Huellkurve unten ist. Bei twna Z. 150 dauert die Rampe 0,273 s, der Ton
    // aber 1,50 s (Decay 10). Wer die gemessene Sweepdauer fuer die Effektdauer
    // haelt, schneidet fuenf Sechstel des Klangs ab.
    double sweep_seconds = 0.0;
    // Bildschirmblitze in zeitlicher Reihenfolge. Je Eintrag:
    //   time_seconds : Sekunden ab Effektbeginn
    //   register     : 53280 (Rahmen) oder 53281 (Hintergrund)
    //   color_index  : C64-Farbindex 0-15, so wie der POKE ihn schreibt
    // Bewusst der Farbindex und keine Color: der POKE schreibt einen Index, und
    // die Palette liegt bereits an anderer Stelle im Projekt.
    TypedArray<Dictionary> flash_steps;
    // Wellenform/Huellkurve je klingender Stimme -- fuer Tests und Doku, nicht
    // fuer die Wiedergabe.
    TypedArray<Dictionary> voices;
    // Warum kein Stream entstanden ist (leerer Effekt, unbekannter Ausdruck, ...).
    PackedStringArray errors;
    // Nicht toedlich, aber wissenswert -- z.B. "Fortsetzungszeile, Registerstand
    // der Vorzeile unbekannt".
    PackedStringArray warnings;

    bool is_audible();
    bool has_errors();
};

}  // namespace ddd
