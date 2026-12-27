// Uebersetzt aus scripts/audio/sid_effect_prerenderer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Rendert Klangstellen in einem eigenen Thread vorab (Abweichung Nr. 351).
//
// Am Geraet gemeldet (2026-12-24): *"beim Kampf wird ein Geraeusch nach dem
// ersten Buchstaben abgespielt, und danach erst erscheint der Rest des
// Textes."* Die Synthese lief im Hauptthread, genau in dem Bild, in dem der
// Klang angeschlagen wurde -- im Mittel 77 ms je Klangstelle, die laengsten
// bis 760 ms. Solange stand alles; danach holte der Textaufbau die
// verlorene Zeit auf einmal nach. Im Original spielt der SID dagegen
// selbstaendig, waehrend BASIC weiterdruckt (`twna` Z. 133: Grafik, Klang,
// dann der Text).
//
// Der Thread hat einen EIGENEN SidEffectRenderer (dessen Rauschregister ist
// Zustand) und arbeitet eine Warteschlange ab. Ergebnisse landen in einem
// Eingangskorb, den der Hauptthread mit `drain()` leert -- der Hauptthread
// fasst kein halbfertiges Ergebnis an.
//
// Zwei Arten Auftrag:
//   CACHE   -- einmal rendern, dann behalten (der Regelfall);
//   VARIANT -- eine weitere, frisch gewuerfelte Fassung fuer den Vorrat einer
//              Klangstelle mit Zufallsregistern (Treffer, Parade, ...). Jeder
//              Anschlag nimmt eine Fassung und bestellt eine neue nach: die
//              Tonhoehe bleibt je Anschlag zufaellig, nur eben vorab gewuerfelt.
class SidEffectPrerenderer : public RefCounted {
    DDD_CLASS(SidEffectPrerenderer, RefCounted)
public:
    struct Kind {
        static constexpr Int CACHE = 0;
        static constexpr Int VARIANT = 1;
    };

    Ref<Thread> _thread;
    Ref<Mutex> _mutex;
    Ref<Semaphore> _semaphore;
    TypedArray<Dictionary> _queue;
    TypedArray<Dictionary> _inbox;
    bool _stop = false;
    // Wird nach jedem fertigen Auftrag IM HAUPTTHREAD gerufen (`call_deferred`),
    // damit der Besitzer den Eingangskorb leert, ohne dafuer zu takten.
    Callable finished_handler;

    SidEffectPrerenderer();
    bool is_running();
    void start();
    void stop();
    void request(String key, Array sequence, Dictionary variables, Int kind);
    TypedArray<Dictionary> drain();
    Int pending_count();
    void _run();
};

}  // namespace ddd
